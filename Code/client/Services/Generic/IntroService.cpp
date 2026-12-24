#include <TiltedOnlinePCH.h>

#include <Services/IntroService.h>

#include <Services/InputService.h>
#include <Services/TransportService.h>

#include <Events/ConnectedEvent.h>
#include <Events/UpdateEvent.h>

#include <Forms/TESQuest.h>
#include <Camera/PlayerCamera.h>
#include <Components.h>
#include <Games/References.h>
#include <AI/AIProcess.h>
#include <Interface/ConsoleCommand.h>
#include <Interface/IMenu.h>
#include <Interface/UI.h>
#include <Misc/BSFixedString.h>
#include <NetImmerse/NiNode.h>
#include <PlayerCharacter.h>
#include <World.h>

#include <numbers>

namespace
{
// MQ101 "Unbound", its stages and aliases
constexpr uint32_t cIntroQuestId = 0x3372B;
constexpr uint16_t cStageStarted = 10;
constexpr uint16_t cStageOnCart = 12;
constexpr uint16_t cStageLeavingCart = 54;
// Fades to black and opens the character editor a second later
constexpr uint16_t cStageEditor = 75;
constexpr uint16_t cStageOutOfCave = 900;
constexpr uint32_t cAliasCart = 117;

// Someone further away than this isn't on their cart along with us
constexpr float cMaxCartDistance = 8192.f;
// The game unloads what is too far from its own position, even when the cart carries its body
constexpr float cMaxPassengerLag = 512.f;
// What "tcl" sets on a reference
constexpr uint32_t cCollisionsDisabled = 1 << 4;
// Friends that would stand closer than this are shown a step to the side
constexpr float cPersonalSpace = 75.f;
// How long climbing down from the cart takes
constexpr double cLeaveCartTime = 6.0;
constexpr double cJoinRetryTime = 10.0;
// For the bodies to settle on the cart, before measuring where they ended up
constexpr double cSwapDelay = 1.5;

// ExecutionHood, the sack that captives of the Dark Brotherhood wear over their heads
constexpr uint32_t cBagId = 0x5A9DF;

struct Line
{
    std::string_view ToOne;
    const char* pToBoth;
};

// shortcut: only the lines of the ride in Spanish and English, other languages keep the singular
constexpr Line cLines[]{
    {"Eh, tú. Al fin has despertado.", "Eh, vosotros dos. Al fin habéis despertado."},
    {"Intentabas cruzar la frontera, ¿no? Fuiste a caer en esa emboscada imperial, como nosotros y ese ladrón de ahí.",
     "Intentabais cruzar la frontera, ¿no? Fuisteis a caer en esa emboscada imperial, como nosotros y ese ladrón de ahí."},
    {"Eh, tú. Tú y yo no deberíamos estar aquí. Es a esos Capas de la Tormenta a los que quiere el Imperio.",
     "Eh, vosotros. Ninguno de los tres debería estar aquí. Es a esos Capas de la Tormenta a los que quiere el Imperio."},
    {"Hey, you. You're finally awake.", "Hey, you two. You're finally awake."},
    {"You were trying to cross the border, right? Walked right into that Imperial ambush, same as us, and that thief over there.",
     "You two were trying to cross the border, right? Walked right into that Imperial ambush, same as us, and that thief over there."},
    {"You there. You and me - we shouldn't be here. It's these Stormcloaks the Empire wants.",
     "You two there. The three of us - we shouldn't be here. It's these Stormcloaks the Empire wants."},
};
constexpr std::chrono::milliseconds cLineTime{8000};
constexpr std::chrono::milliseconds cLookTime{1800};

TESQuest* GetIntroQuest() noexcept
{
    return Cast<TESQuest>(TESForm::GetById(cIntroQuestId));
}

// The methods a menu's movie can call, by name. This is how the game itself binds them.
struct MenuMethodFinder : FxDelegateHandler::CallbackProcessor
{
    explicit MenuMethodFinder(const char* apName) noexcept
        : m_pName(apName)
    {
    }

    void Process(const void* apMethodName, FxDelegateHandler::CallbackFn* apMethod) override
    {
        // GString from powerof3's CommonLibSSE (RE/G/GString.h): a pointer tagged in its low bits, to a header and the text
        const uintptr_t cData = *static_cast<const uintptr_t*>(apMethodName) & ~uintptr_t{3};
        const char* pName = reinterpret_cast<const char*>(cData + 0xC);

        spdlog::info("Main menu method: {}", pName);
        if (std::strcmp(pName, m_pName) == 0)
            pFound = apMethod;
    }

    FxDelegateHandler::CallbackFn* pFound = nullptr;

private:
    const char* m_pName;
};

bool StartNewGame() noexcept
{
    IMenu* pMenu = UI::Get()->FindMenuByName(BSFixedString("Main Menu"));
    if (!pMenu)
        return false;

    MenuMethodFinder finder("StartNewGame");
    pMenu->Accept(&finder);
    if (!finder.pFound)
        return false;

    FxDelegateArgs args{};
    args.pHandler = pMenu;
    args.pMovieView = pMenu->uiMovie;
    finder.pFound(&args);
    return true;
}

struct NiTransform
{
    float Rotation[3][3]{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}};
    glm::vec3 Translation{};
    float Scale = 1.f;
};
static_assert(sizeof(NiTransform) == 0x34);

// Along the cart, from Ralof's seat to the middle between him and Lokir
constexpr glm::vec3 cFreeSeat{0.f, -48.f, 0.f};

// What the scripts of the intro call for its passengers
void SetVehicle(Actor* apActor, TESObjectREFR* apVehicle) noexcept
{
    using TSetVehicle = void(void*, uint32_t, Actor*, TESObjectREFR*);
    POINTER_SKYRIMSE(TSetVehicle, s_setVehicle, 54764);
    s_setVehicle.Get()(nullptr, 0, apActor, apVehicle);
}

// Has the cart carry the actor. Passengers all stand on its origin and their animation moves them to their seat, so the
// game ties them to it without an offset. Tied again with one they sit elsewhere, turned around on the other bench.
void SeatOnCart(Actor* apActor, TESObjectREFR* apCart, const glm::vec3& acOffset, const bool aIsTurned) noexcept
{
    NiNode* pBody = apActor->GetNiNode();
    NiNode* pCart = apCart->GetNiNode();
    if (!pBody || !pCart)
        return;

    apActor->ForcePosition(apCart->position);
    apActor->SetRotation(0.f, 0.f, apCart->rotation.z + (aIsTurned ? std::numbers::pi_v<float> : 0.f));
    SetVehicle(apActor, apCart);

    using TTie = void*(const BSPointerHandle<TESObjectREFR>*, NiNode*, const BSPointerHandle<TESObjectREFR>*, NiNode*, const NiTransform*, bool);
    POINTER_SKYRIMSE(TTie, s_tie, 20319);

    NiTransform seat;
    seat.Translation = acOffset;
    if (aIsTurned)
        seat.Rotation[0][0] = seat.Rotation[1][1] = -1.f;
    const auto cActorHandle = apActor->GetHandle();
    const auto cCartHandle = apCart->GetHandle();
    s_tie.Get()(&cActorHandle, pBody, &cCartHandle, pCart, &seat, true);
}

glm::vec3 GetPositionOnCart(TESObjectREFR* apCart, const NiPoint3& acWorldPosition) noexcept
{
    const NiNode* pCart = apCart->GetNiNode();
    const glm::vec3 cOffset = static_cast<const glm::vec3&>(acWorldPosition) - static_cast<const glm::vec3&>(pCart->worldPosition);

    // The inverse of a rotation is its transpose
    glm::vec3 result{};
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
            result[column] += pCart->worldRotation[row][column] * cOffset[row];
    return result;
}

glm::vec3 TurnAround(const glm::vec3& acPosition) noexcept
{
    return {-acPosition.x, -acPosition.y, 0.f};
}
} // namespace

IntroService::IntroService(World& aWorld, entt::dispatcher& aDispatcher, TransportService& aTransport) noexcept
    : m_world(aWorld)
    , m_transport(aTransport)
{
    m_updateConnection = aDispatcher.sink<UpdateEvent>().connect<&IntroService::OnUpdate>(this);
    m_connectedConnection = aDispatcher.sink<ConnectedEvent>().connect<&IntroService::OnConnected>(this);
}

void IntroService::StartJourney(const bool aWithFriend) noexcept
{
    // Both the player and an arriving friend can ask for this
    if (!m_transport.IsInLobby())
        return;

    m_withFriend = aWithFriend;
    m_joinPending = true;
    m_joinTimer = 0.0;
    m_hasBag = false;
    m_world.GetSessionService().Stop();

    // Joined again once there's a character in the world
    m_transport.Close();
    InputService::SetUIActive(false);
    m_startPending = true;
}

void IntroService::RunMainMenuUpdates() noexcept
{
    if (!m_startPending)
        return;

    m_startPending = false;
    if (!StartNewGame())
        spdlog::error("Couldn't start a new game from the main menu, the player has to");
}

void IntroService::OnUpdate(const UpdateEvent& acEvent) noexcept
{
    m_delta = acEvent.Delta;

    const TESQuest* pQuest = GetIntroQuest();
    const uint16_t cStage = pQuest ? pQuest->currentStage : 0;
    const bool cIsRunning = pQuest && !pQuest->IsStopped() && cStage >= cStageStarted && cStage < cStageOutOfCave;

    if (cIsRunning != m_running)
    {
        m_editorOpen = false;
        spdlog::info("The intro {}", cIsRunning ? "started" : "is over");
        m_running = cIsRunning;

        if (!m_running)
            RemoveBag();

        // Everything that wasn't synced so far is announced when joining
        if (!m_running && m_transport.IsOnline())
            m_transport.Rejoin();
    }

    if (!m_running)
        return;

    static const BSFixedString s_loadingMenu("Loading Menu");
    static const BSFixedString s_editorMenu("RaceSex Menu");

    m_joinTimer -= acEvent.Delta;
    if (m_joinPending && m_joinTimer <= 0.0 && cStage >= cStageOnCart && !UI::Get()->GetMenuOpen(s_loadingMenu))
    {
        if (!m_hasBag)
        {
            // Wear it before anyone gets to see this player
            m_hasBag = true;
            m_joinTimer = 1.0;
            RunConsoleCommand(fmt::format("player.additem {:x} 1", cBagId).c_str());
            RunConsoleCommand(fmt::format("player.equipitem {:x}", cBagId).c_str());
        }
        else
        {
            m_joinTimer = cJoinRetryTime;
            m_transport.Rejoin();
        }
    }

    // Others have seen a nameless prisoner so far, joining again shows them the new character
    const bool cEditorOpen = UI::Get()->GetMenuOpen(s_editorMenu);
    if (m_editorOpen && !cEditorOpen && m_transport.IsOnline())
        m_transport.Rejoin();
    m_editorOpen = cEditorOpen;

    // Before the editor opens: the world stands still behind it, and the bag would stay on
    if (cStage >= cStageEditor)
        RemoveBag();
}

void IntroService::RemoveBag() noexcept
{
    if (!m_hasBag)
        return;

    m_hasBag = false;
    RunConsoleCommand(fmt::format("player.removeitem {:x} 1", cBagId).c_str());
}

glm::vec3 IntroService::GetSideStep(const glm::vec3& acPosition, const float aHeading) const noexcept
{
    if (!m_running)
        return {};

    const float cDistance = glm::distance(acPosition, static_cast<const glm::vec3&>(PlayerCharacter::Get()->position));
    return glm::vec3{std::cos(aHeading), -std::sin(aHeading), 0.f} * std::max(0.f, cPersonalSpace - cDistance);
}

const char* IntroService::AddressBoth(const Actor* apSpeaker, const char* apSubtitle) noexcept
{
    if (!m_running || (!m_withFriend && m_passengerId == 0) || !apSpeaker || !apSubtitle)
        return apSubtitle;

    for (const Line& cLine : cLines)
    {
        if (cLine.ToOne != apSubtitle)
            continue;

        m_speakTime = std::chrono::steady_clock::now();
        m_speakerId = apSpeaker->formID;
        return cLine.pToBoth;
    }

    return apSubtitle;
}

void IntroService::ShareLook(Actor* apActor) const noexcept
{
    if (!m_running || m_speakerId == 0 || apActor->formID != m_speakerId || !apActor->currentProcess)
        return;

    // The game has them look at the player, which is left alone for every other turn
    const auto cElapsed = std::chrono::steady_clock::now() - m_speakTime;
    if (cElapsed > cLineTime || (cElapsed / cLookTime) % 2 == 0)
        return;

    if (auto* pPassenger = Cast<Actor>(TESForm::GetById(m_passengerId)))
        apActor->currentProcess->SetHeadTrackTarget(apActor, pPassenger->GetLookingAtLocation());
}

void IntroService::OnConnected(const ConnectedEvent&) noexcept
{
    m_joinPending = false;
}

bool IntroService::IsGuestOf(const Actor* apFriend) const noexcept
{
    auto view = m_world.view<FormIdComponent, PlayerComponent, RemoteComponent>();
    for (const auto entity : view)
    {
        if (view.get<FormIdComponent>(entity).Id == apFriend->formID)
            return m_transport.GetLocalPlayerId() > view.get<PlayerComponent>(entity).Id;
    }

    return false;
}

void IntroService::SeatFriend(Actor* apFriend, TESObjectREFR* apCart) const noexcept
{
    SeatOnCart(apFriend, apCart, m_isSwapped ? m_friendSeat : cFreeSeat, m_isSwapped);
}

void IntroService::SwapSeats(Actor* apFriend, TESObjectREFR* apCart) noexcept
{
    BSFixedString headName("NPC Head [Head]");
    const NiAVObject* pHead = apFriend->GetNiNode()->GetByName(headName);
    const NiNode* pCamera = PlayerCamera::Get()->cameraRoot.object;
    if (!pHead || !pCamera)
        return;

    const glm::vec3 cFriend = GetPositionOnCart(apCart, pHead->worldPosition);
    const glm::vec3 cPlayer = GetPositionOnCart(apCart, pCamera->worldPosition);
    spdlog::info("On the cart, friend: ({:.1f}, {:.1f}, {:.1f}), player: ({:.1f}, {:.1f}, {:.1f})", cFriend.x, cFriend.y, cFriend.z, cPlayer.x, cPlayer.y, cPlayer.z);

    // Each one turned around, and from there moved to where the other one was
    glm::vec3 playerSeat = cFriend - TurnAround(cPlayer);
    m_friendSeat = cPlayer - TurnAround(cFriend - cFreeSeat);
    playerSeat.z = m_friendSeat.z = 0.f;

    m_isSwapped = true;
    SeatOnCart(PlayerCharacter::Get(), apCart, playerSeat, true);
    SeatFriend(apFriend, apCart);
    spdlog::info("Swapped seats with the friend");
}

bool IntroService::HoldInCart(Actor* apActor, const glm::vec3& acSentPosition) noexcept
{
    // The intro leads both players along the same marks. A body there stands in the way of everyone and the scene gets stuck
    apActor->flags = m_running ? apActor->flags | cCollisionsDisabled : apActor->flags & ~cCollisionsDisabled;

    TESQuest* pQuest = m_running ? GetIntroQuest() : nullptr;
    const uint16_t cStage = pQuest ? pQuest->currentStage : 0;

    if (cStage < cStageOnCart || cStage >= cStageLeavingCart)
    {
        if (!IsHeldInCart(apActor->formID))
            return false;

        if (m_running && m_leaveTimer == 0.0)
        {
            // Everyone climbs down from their own seat. The scripts only play the animation by now, the cart lets go later
            TESObjectREFR* pCart = m_isSwapped ? pQuest->GetAliasedRef(cAliasCart) : nullptr;
            m_isSwapped = false;
            if (pCart && pCart->GetNiNode())
            {
                SeatOnCart(PlayerCharacter::Get(), pCart, {}, false);
                SeatFriend(apActor, pCart);
            }

            BSFixedString exitEvent("IdleCartPrisonerDExit");
            apActor->SendAnimationEvent(&exitEvent);
        }

        m_leaveTimer += m_delta;
        if (m_running && m_leaveTimer < cLeaveCartTime)
            return true;

        BSFixedString defaultEvent("IdleForceDefaultState");
        apActor->SendAnimationEvent(&defaultEvent);
        SetVehicle(apActor, nullptr);
        m_passengerId = 0;
        return false;
    }

    TESObjectREFR* pCart = pQuest->GetAliasedRef(cAliasCart);
    if (!pCart || !pCart->GetNiNode() || !apActor->GetNiNode())
        return false;

    if (!IsHeldInCart(apActor->formID))
    {
        // shortcut: the cart has one free seat, a third player sits where they really are. Offer Ulfric's bench if needed
        if (m_passengerId != 0 && TESForm::GetById(m_passengerId))
            return false;
        if (glm::distance(acSentPosition, static_cast<const glm::vec3&>(pCart->position)) > cMaxCartDistance)
            return false;

        m_passengerId = apActor->formID;
        m_isSeated = false;
        m_isSwapped = false;
        m_leaveTimer = 0.0;
    }

    // The animation graph takes a moment to load
    if (!m_isSeated)
    {
        // Ralof's own. The graph knows no "IdleCartPrisonerDIdle", even though there is an idle for it
        BSFixedString sitEvent("IdleCartPrisonerDSway");
        m_isSeated = apActor->SendAnimationEvent(&sitEvent);
        if (m_isSeated)
        {
            m_seatTimer = 0.0;
            SeatFriend(apActor, pCart);
            spdlog::info("Remote player {:X} takes the free seat on the cart", m_passengerId);
        }
    }
    else if (glm::distance(static_cast<const glm::vec3&>(apActor->position), static_cast<const glm::vec3&>(pCart->position)) > cMaxPassengerLag)
        SeatFriend(apActor, pCart);

    m_seatTimer += m_delta;
    if (m_isSeated && !m_isSwapped && m_seatTimer >= cSwapDelay && IsGuestOf(apActor))
        SwapSeats(apActor, pCart);

    return true;
}
