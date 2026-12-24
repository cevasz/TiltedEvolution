#include <TiltedOnlinePCH.h>

#include <Services/IntroService.h>

#include <Services/InputService.h>
#include <Services/PartyService.h>
#include <Services/TransportService.h>

#include <Events/ConnectedEvent.h>
#include <Events/UpdateEvent.h>

#include <Forms/TESQuest.h>
#include <Games/References.h>
#include <AI/AIProcess.h>
#include <Interface/ConsoleCommand.h>
#include <Interface/IMenu.h>
#include <Interface/UI.h>
#include <Misc/BSFixedString.h>
#include <NetImmerse/NiNode.h>
#include <PlayerCharacter.h>
#include <World.h>

namespace
{
// MQ101 "Unbound", its stages and aliases
constexpr uint32_t cIntroQuestId = 0x3372B;
constexpr uint16_t cStageStarted = 10;
constexpr uint16_t cStageOnCart = 12;
constexpr uint16_t cStageLeavingCart = 54;
constexpr uint16_t cStageOutOfCave = 900;
constexpr uint32_t cAliasRalof = 12;
constexpr uint32_t cAliasLokir = 14;
constexpr uint32_t cAliasCart = 117;

// Someone further away than this isn't on their cart along with us
constexpr float cMaxCartDistance = 8192.f;
// How long climbing down from the cart takes
constexpr double cLeaveCartTime = 6.0;
constexpr double cJoinRetryTime = 10.0;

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

std::optional<glm::vec3> GetBodyPosition(const Actor* apActor) noexcept
{
    static BSFixedString s_bodyNode("NPC COM [COM ]");

    NiNode* pRoot = const_cast<Actor*>(apActor)->GetNiNode();
    const NiAVObject* pBody = pRoot ? pRoot->GetByName(s_bodyNode) : nullptr;
    if (!pBody)
        return std::nullopt;

    return static_cast<const glm::vec3&>(pBody->worldPosition);
}

void ToggleCollision(const Actor* apActor) noexcept
{
    RunConsoleCommand(fmt::format("{:x}.tcl", apActor->formID).c_str());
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

    m_onJourney = true;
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
            RunConsoleCommand(fmt::format("player.additem {:x} 1 1", cBagId).c_str());
            RunConsoleCommand(fmt::format("player.equipitem {:x} 0 1", cBagId).c_str());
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
    if (m_editorOpen)
        RemoveBag();
}

void IntroService::RemoveBag() noexcept
{
    if (!m_hasBag)
        return;

    m_hasBag = false;
    RunConsoleCommand(fmt::format("player.removeitem {:x} 1 1", cBagId).c_str());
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

    // The server adds everyone else to the only party there is
    if (m_onJourney && m_transport.IsLocalServer())
        m_world.GetPartyService().CreateParty();
}

bool IntroService::HoldInCart(Actor* apActor, const glm::vec3& acSentPosition) noexcept
{
    TESQuest* pQuest = m_running ? GetIntroQuest() : nullptr;
    const uint16_t cStage = pQuest ? pQuest->currentStage : 0;

    if (cStage < cStageOnCart || cStage >= cStageLeavingCart)
    {
        if (!IsHeldInCart(apActor->formID))
            return false;

        if (m_running && m_leaveTimer == 0.0)
        {
            BSFixedString exitEvent("IdleCartPrisonerDExit");
            apActor->SendAnimationEvent(&exitEvent);
        }

        m_leaveTimer += m_delta;
        if (m_running && m_leaveTimer < cLeaveCartTime)
            return true;

        BSFixedString defaultEvent("IdleForceDefaultState");
        apActor->SendAnimationEvent(&defaultEvent);
        ToggleCollision(apActor);
        m_passengerId = 0;
        return false;
    }

    const auto* pRalof = Cast<Actor>(pQuest->GetAliasedRef(cAliasRalof));
    const auto* pLokir = Cast<Actor>(pQuest->GetAliasedRef(cAliasLokir));
    const TESObjectREFR* pCart = pQuest->GetAliasedRef(cAliasCart);
    if (!pRalof || !pLokir || !pCart || !apActor->GetNiNode())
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
        m_hasSeatOffset = false;
        m_leaveTimer = 0.0;

        // The cart is moved by physics, a body in it would push it off the road
        ToggleCollision(apActor);
        spdlog::info("Remote player {:X} takes the free seat on the cart", m_passengerId);
    }

    // The animation graph takes a moment to load
    if (!m_isSeated)
    {
        BSFixedString sitEvent("IdleCartPrisonerDIdle");
        m_isSeated = apActor->SendAnimationEvent(&sitEvent);
    }

    // Passengers all stand on the cart's origin and their animation moves them to their seat. This one sits like Ralof,
    // moved halfway to Lokir. Measured from the bodies, so it follows the slope of the road.
    const auto cRalofBody = GetBodyPosition(pRalof);
    const auto cLokirBody = GetBodyPosition(pLokir);
    if (cRalofBody && cLokirBody)
    {
        const glm::vec3 cOffset = (*cLokirBody - *cRalofBody) * 0.5f;
        if (!m_hasSeatOffset)
            spdlog::info("Free seat at {:.1f} {:.1f} {:.1f} from Ralof, cart angle {:.2f}", cOffset.x, cOffset.y, cOffset.z, pCart->rotation.z);

        // Smoothed, or it would sway along with both of them
        const auto cWeight = m_hasSeatOffset ? static_cast<float>(1.0 - std::exp(-m_delta / 0.5)) : 1.f;
        m_seatOffset = glm::mix(m_seatOffset, cOffset, cWeight);
        m_hasSeatOffset = true;
    }

    apActor->ForcePosition(static_cast<const glm::vec3&>(pRalof->position) + m_seatOffset);
    apActor->SetRotation(pRalof->rotation.x, pRalof->rotation.y, pRalof->rotation.z);

    return true;
}
