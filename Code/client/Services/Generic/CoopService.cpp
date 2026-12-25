#include <TiltedOnlinePCH.h>

#include <Services/CoopService.h>

#include "Dances.h"
#include "HandMoves.h"

#include <Services/InputService.h>
#include <Services/OverlayService.h>
#include <Services/PapyrusService.h>
#include <Services/QuestService.h>
#include <Services/TransportService.h>

#include <Events/DisconnectedEvent.h>
#include <Events/UpdateEvent.h>

#include <Messages/NotifyDowned.h>
#include <Messages/NotifyGrave.h>
#include <Messages/NotifyInteraction.h>
#include <Messages/NotifyRevive.h>
#include <Messages/NotifyStash.h>
#include <Messages/NotifyStashTransfer.h>
#include <Messages/RequestDowned.h>
#include <Messages/RequestGraveRecovery.h>
#include <Messages/RequestInteraction.h>
#include <Messages/RequestRevive.h>
#include <Messages/RequestStash.h>

#include <AI/Movement/PlayerControls.h>
#include <BSGraphics/BSGraphicsRenderer.h>
#include <Camera/PlayerCamera.h>
#include <Components.h>
#include <Forms/TESObjectCELL.h>
#include <Forms/TESWorldSpace.h>
#include <Interface/UI.h>
#include <Misc/BSFixedString.h>
#include <OverlayApp.hpp>
#include <PlayerCharacter.h>
#include <World.h>

#include <numbers>

namespace
{
constexpr uint32_t cGoldId = 0xF;
constexpr float cUnitsPerMeter = 70.f;
// Enemies in the same fight, about two loaded cells
constexpr float cFightDistance = 8000.f;
constexpr float cReviveDistance = 250.f;
constexpr double cReviveTime = 3.0;
// When the one who is down also holds the key
constexpr double cTogetherSpeed = 2.0;
// How much later than expected help can come before it counts as gone
constexpr double cHelpDelay = 1.5;
constexpr float cGraveDistance = 200.f;
// Long enough to be back on their feet, for who fell right where they come back
constexpr std::chrono::seconds cGraveDelay{6};
constexpr int cHelpKey = 'E';
constexpr int cYesKey = 'Y';
constexpr int cEmoteKey = 'B';
constexpr int cNoKey = 'N';
constexpr std::chrono::seconds cQuestionTime{20};
// Comes up while joining, with the menu still open
constexpr std::chrono::seconds cStoryQuestionTime{60};
constexpr std::chrono::seconds cGestureTime{6};

// In the order of the UI's list
constexpr const char* cGestures[]{
    "IdleWave", "IdleSilentBow", "IdleSalute", "IdleApplaud2", "IdleLaugh", "IdleDrink", "IdleComeThisWay", "IdleCiceroDance1",
    // From here on nobody picks them: trading, losing and winning a round, and helping someone up
    "IdleGive", "IdleSurrender", "IdleLaugh", "IdleWarmHandsCrouched"};
// After those come the moves of rock, paper, scissors, the dances, and the end of a dance
constexpr uint32_t cPickedGestures = 8;
constexpr uint32_t cHelpGesture = 11;
constexpr uint32_t cFirstDance = static_cast<uint32_t>(std::size(cGestures)) + HandMoves::cCount;
constexpr uint32_t cStopDancing = cFirstDance + Dances::cCount;
// Further than this is walking away
constexpr float cDanceDistance = 15.f;

// From powerof3's CommonLibSSE (RE/T/TESWeightForm.h)
struct WeightForm
{
    void* pVtable;
    float Weight;
};

bool IsKeyDown(const int aKey) noexcept
{
    return (GetAsyncKeyState(aKey) & 0x8000) && BSGraphics::GetMainWindow()->IsForeground() && !World::Get().GetOverlayService().GetActive();
}

void Execute(const char* acpEvent, const CefRefPtr<CefListValue>& acArguments) noexcept
{
    if (const auto pOverlay = World::Get().GetOverlayService().GetOverlayApp())
        pOverlay->ExecuteAsync(acpEvent, acArguments);
}

CefRefPtr<CefDictionaryValue> ToCef(const uint32_t aId, const char* acpName, TESForm* apForm, const Inventory::Entry& acItem) noexcept
{
    auto pItem = CefDictionaryValue::Create();
    pItem->SetInt("id", static_cast<int>(aId));
    pItem->SetString("name", acpName);
    pItem->SetInt("type", apForm ? static_cast<int>(apForm->formType) : 0);
    if (apForm)
    {
        // Potions have no value of their own, the game adds it up from their effects
        using Form = TESForm;
        PAPYRUS_FUNCTION(int32_t, Form, GetGoldValue);
        pItem->SetInt("value", s_pGetGoldValue(apForm));
    }
    if (const auto* pWeight = apForm ? reinterpret_cast<const WeightForm*>(Cast<TESWeightForm>(apForm)) : nullptr)
        pItem->SetDouble("weight", pWeight->Weight);
    pItem->SetInt("count", acItem.Count);
    pItem->SetBool("enchanted", acItem.ExtraEnchantId != GameId{});
    // Stored as a multiplier: 1.1 is Fine, 1.6 is Legendary
    pItem->SetInt("quality", acItem.ExtraHealth > 1.f ? static_cast<int>(std::lround((acItem.ExtraHealth - 1.f) * 10.f)) : 0);
    return pItem;
}
} // namespace

CoopService::CoopService(World& aWorld, entt::dispatcher& aDispatcher, TransportService& aTransport) noexcept
    : m_world(aWorld)
    , m_transport(aTransport)
{
    m_updateConnection = aDispatcher.sink<UpdateEvent>().connect<&CoopService::OnUpdate>(this);
    m_disconnectedConnection = aDispatcher.sink<DisconnectedEvent>().connect<&CoopService::OnDisconnected>(this);
    m_stashConnection = aDispatcher.sink<NotifyStash>().connect<&CoopService::OnStash>(this);
    m_stashTransferConnection = aDispatcher.sink<NotifyStashTransfer>().connect<&CoopService::OnStashTransfer>(this);
    m_downedConnection = aDispatcher.sink<NotifyDowned>().connect<&CoopService::OnDowned>(this);
    m_reviveConnection = aDispatcher.sink<NotifyRevive>().connect<&CoopService::OnRevive>(this);
    m_graveConnection = aDispatcher.sink<NotifyGrave>().connect<&CoopService::OnGrave>(this);
    m_interactionConnection = aDispatcher.sink<NotifyInteraction>().connect<&CoopService::OnInteraction>(this);
}

void CoopService::OnUpdate(const UpdateEvent& acEvent) noexcept
{
    RunSave();
    RunDance();

    if (!m_transport.IsConnected())
        return;

    m_scalingTimer += acEvent.Delta;
    if (m_scalingTimer >= 1.0)
    {
        m_scalingTimer = 0.0;
        RunScaling();

        // The UI explains its features from here on, not in the middle of the intro
        if (!m_isTogether && m_world.GetPartyService().IsInParty() && !m_world.GetIntroService().IsRunning())
        {
            m_isTogether = true;
            Execute("together", CefListValue::Create());
        }
    }

    RunRevive(acEvent.Delta);
    RunQuestion();
    RunGestures();

    m_graveTimer += acEvent.Delta;
    // Its marker moves along the compass, that has to look smooth
    if (m_graveTimer >= 0.05)
    {
        m_graveTimer = 0.0;
        RunGrave();
    }
}

void CoopService::OnDisconnected(const DisconnectedEvent&) noexcept
{
    // Rather an item twice than an item gone: the server may have taken it without being able to say so
    for (const auto& [token, item] : m_deposits)
        PlayerCharacter::Get()->AddOrRemoveItem(item);
    m_deposits.clear();
    m_ownItems.clear();
    m_isTogether = false;

    m_damageToEnemies = 1.f;
    m_damageFromEnemies = 1.f;

    m_downedPlayers.clear();
    m_isHopeless = true;
    m_helpedPlayer = 0;
    m_isHandTaken = false;
    m_helper = 0;
    m_isReaching = false;
    if (m_isKeyUsed)
        PlayerControls::GetInstance()->SetActivateEnabled(true);
    m_isKeyUsed = false;
    m_pendingAnimations.clear();
    m_questionEnd = {};
    ShowReviveProgress(0.0, false);

    m_graveGold = 0;
    m_isRecovering = false;
}

Vector<CoopService::Friend> CoopService::GetStandingFriends() const noexcept
{
    Vector<Friend> friends{};

    const PlayerCharacter* pPlayer = PlayerCharacter::Get();
    auto view = m_world.view<FormIdComponent, PlayerComponent, RemoteComponent>();
    for (const auto entity : view)
    {
        const uint32_t cPlayerId = view.get<PlayerComponent>(entity).Id;
        Actor* pActor = Cast<Actor>(TESForm::GetById(view.get<FormIdComponent>(entity).Id));
        if (!pActor || !pActor->GetNiNode() || m_downedPlayers.contains(cPlayerId))
            continue;

        const float cDistance = glm::distance(glm::vec3(pActor->position), glm::vec3(pPlayer->position));
        if (cDistance <= cFightDistance)
            friends.push_back({cPlayerId, cDistance});
    }

    return friends;
}

Actor* CoopService::GetPlayerActor(const uint32_t aPlayerId) const noexcept
{
    auto view = m_world.view<FormIdComponent, PlayerComponent, RemoteComponent>();
    for (const auto entity : view)
    {
        if (view.get<PlayerComponent>(entity).Id != aPlayerId)
            continue;

        Actor* pActor = Cast<Actor>(TESForm::GetById(view.get<FormIdComponent>(entity).Id));
        if (pActor && pActor->GetNiNode())
            return pActor;
    }

    return nullptr;
}

float CoopService::GetDistanceTo(const uint32_t aPlayerId) const noexcept
{
    const Actor* pActor = GetPlayerActor(aPlayerId);
    return pActor ? glm::distance(glm::vec3(pActor->position), glm::vec3(PlayerCharacter::Get()->position)) : std::numeric_limits<float>::max();
}

void CoopService::RunScaling() noexcept
{
    const auto& cSettings = m_world.GetServerSettings();
    const auto cFriends = static_cast<float>(GetStandingFriends().size());

    m_damageToEnemies = 1.f / (1.f + cFriends * static_cast<float>(cSettings.EnemyToughness) / 100.f);
    m_damageFromEnemies = 1.f + cFriends * static_cast<float>(cSettings.EnemyDamage) / 100.f;
}

void CoopService::RunSave() noexcept
{
    const auto& cOverlay = m_world.GetOverlayService();
    if (!m_isSaveNeeded || !m_deposits.empty() || cOverlay.GetActive() || !cOverlay.GetInGame())
        return;

    // The server keeps its side right away. Going back to an older save would double what was left in the stash, and lose
    // what was taken out of it.
    m_isSaveNeeded = false;
    GLOBAL_PAPYRUS_FUNCTION(void, Game, RequestAutosave);
    if (s_pRequestAutosave)
        s_pRequestAutosave();
}

void CoopService::OpenStash() noexcept
{
    if (!m_transport.IsConnected())
        return;

    SendOwnItems();
    m_transport.Send(RequestStash());
}

void CoopService::SendOwnItems() noexcept
{
    auto pItems = CefListValue::Create();
    m_ownItems.clear();

    const auto& cModSystem = m_world.GetModSystem();
    for (const auto& item : PlayerCharacter::Get()->GetInventory().Entries)
    {
        // Potions and the like made by the player only exist in their own game
        if (item.Count <= 0 || item.IsQuestItem || item.IsWorn() || item.BaseId.ModId == std::numeric_limits<uint32_t>::max())
            continue;

        TESForm* pForm = TESForm::GetById(cModSystem.GetGameId(item.BaseId));
        const char* pName = pForm ? pForm->GetName() : nullptr;
        if (!pName || !*pName)
            continue;

        pItems->SetDictionary(m_ownItems.size(), ToCef(static_cast<uint32_t>(m_ownItems.size()), pName, pForm, item));
        m_ownItems.push_back(item);
    }

    auto pArguments = CefListValue::Create();
    pArguments->SetList(0, pItems);
    Execute("ownItems", pArguments);
}

void CoopService::Deposit(const uint32_t aIndex, const int32_t aCount) noexcept
{
    if (!m_transport.IsConnected() || aIndex >= m_ownItems.size() || aCount <= 0)
        return;

    RequestStash request{};
    request.IsDeposit = true;
    request.Token = m_nextToken++;
    request.Item = m_ownItems[aIndex];
    request.Item.Count = std::min(aCount, request.Item.Count);

    if (const TESForm* pForm = TESForm::GetById(m_world.GetModSystem().GetGameId(request.Item.BaseId)))
        request.Name = pForm->GetName();

    // The list may be out of date, only what the player really gave up goes in
    request.Item.Count = PlayerCharacter::Get()->TakeItem(request.Item);
    if (request.Item.Count > 0)
    {
        m_deposits[request.Token] = request.Item;
        if (!m_transport.Send(request))
        {
            PlayerCharacter::Get()->AddOrRemoveItem(request.Item);
            m_deposits.erase(request.Token);
        }
    }

    SendOwnItems();
}

void CoopService::Withdraw(const uint32_t aId, const int32_t aCount) noexcept
{
    if (!m_transport.IsConnected() || aId == 0 || aCount <= 0)
        return;

    RequestStash request{};
    request.ItemId = aId;
    request.Item.Count = aCount;
    m_transport.Send(request);
}

void CoopService::OnStash(const NotifyStash& acMessage) const noexcept
{
    auto pItems = CefListValue::Create();
    for (size_t i = 0; i < acMessage.Items.size(); ++i)
    {
        const StashItem& cItem = acMessage.Items[i];

        // Prefer the name in the player's own language. Without the mod the item comes from, it has to stay there.
        TESForm* pForm = TESForm::GetById(m_world.GetModSystem().GetGameId(cItem.Item.BaseId));
        const char* pName = pForm ? pForm->GetName() : nullptr;

        auto pItem = ToCef(cItem.Id, pName && *pName ? pName : cItem.Name.c_str(), pForm, cItem.Item);
        pItem->SetString("owner", cItem.Owner.c_str());
        pItem->SetBool("missing", !pForm);
        pItems->SetDictionary(i, pItem);
    }

    auto pArguments = CefListValue::Create();
    pArguments->SetList(0, pItems);
    Execute("stash", pArguments);
}

void CoopService::OnStashTransfer(const NotifyStashTransfer& acMessage) noexcept
{
    m_deposits.erase(acMessage.Token);
    m_isSaveNeeded |= acMessage.IsAccepted;

    if (acMessage.Item.Count > 0)
        PlayerCharacter::Get()->AddOrRemoveItem(acMessage.Item);

    if (!acMessage.IsAccepted)
        Execute("stashRefused", CefListValue::Create());

    SendOwnItems();
}

uint32_t CoopService::GoDown() noexcept
{
    m_isDown = true;
    m_wasRevived = false;
    // They may still be holding the key from the last time
    if (m_isKeyUsed)
        PlayerControls::GetInstance()->SetActivateEnabled(true);
    m_isHopeless = false;
    m_holdTime = 0.0;
    m_helper = 0;
    m_isKeyUsed = true;

    const uint32_t cSeconds = m_world.GetServerSettings().ReviveSeconds;
    if (!m_transport.IsConnected() || !m_world.GetPartyService().IsInParty() || cSeconds == 0 || GetStandingFriends().empty())
        return 0;

    RequestDowned request{};
    request.Seconds = cSeconds;
    m_transport.Send(request);

    ShowDowned(m_transport.GetLocalPlayerId(), cSeconds);
    return cSeconds;
}

void CoopService::GetUp() noexcept
{
    TakeHand(false);
    m_isDown = false;
    m_holdTime = 0.0;
    m_helper = 0;
    // Still holding on, that shouldn't open the door they fell in front of
    m_isKeyUsed = true;
    PlayerControls::GetInstance()->SetActivateEnabled(false);
    ShowReviveProgress(0.0, false);
    ShowDowned(m_transport.GetLocalPlayerId(), 0);

    if (m_transport.IsConnected())
        m_transport.Send(RequestDowned());
}

void CoopService::OnDowned(const NotifyDowned& acMessage) noexcept
{
    if (acMessage.Seconds == 0)
        m_downedPlayers.erase(acMessage.PlayerId);
    else
        m_downedPlayers[acMessage.PlayerId] = std::chrono::steady_clock::now() + std::chrono::seconds(acMessage.Seconds);

    ShowDowned(acMessage.PlayerId, acMessage.Seconds);
    KneelOrStand(acMessage.PlayerId, acMessage.Seconds != 0);
}

void CoopService::OnRevive(const NotifyRevive& acMessage) noexcept
{
    if (!m_isDown || acMessage.State == ReviveState::kReaching)
    {
        if (acMessage.PlayerId == m_helpedPlayer)
        {
            m_isHandTaken = acMessage.State == ReviveState::kReaching;
            ReachForEachOther(m_helpedPlayer, m_isHandTaken);
        }
        return;
    }

    if (acMessage.State == ReviveState::kHelping)
    {
        TakeHand(false);
        m_helper = acMessage.PlayerId;
        m_holdTime = 0.0;
        m_isKeyUsed = true;
    }
    else if (acMessage.State == ReviveState::kStopped && acMessage.PlayerId == m_helper)
    {
        TakeHand(false);
        m_helper = 0;
        m_holdTime = 0.0;
    }

    m_wasRevived |= acMessage.State == ReviveState::kDone;

    if (Actor* pHelper = GetPlayerActor(acMessage.PlayerId))
    {
        if (acMessage.State == ReviveState::kHelping)
            PlayGesture(pHelper, cHelpGesture);
        else if (m_gestures.contains(pHelper->formID))
            m_gestures[pHelper->formID] = {};
    }

    auto pArguments = CefListValue::Create();
    pArguments->SetInt(0, static_cast<int>(acMessage.PlayerId));
    pArguments->SetInt(1, static_cast<int>(acMessage.State));
    Execute("helped", pArguments);
}

void CoopService::HelpUp(const uint32_t aPlayerId) noexcept
{
    if (aPlayerId == m_helpedPlayer)
        return;

    RequestRevive request{};
    request.PlayerId = aPlayerId ? aPlayerId : m_helpedPlayer;
    request.State = aPlayerId ? ReviveState::kHelping : ReviveState::kStopped;
    m_transport.Send(request);

    if (m_isHandTaken)
        ReachForEachOther(m_helpedPlayer, false);
    m_isHandTaken = false;
    m_helpedPlayer = aPlayerId;
}

void CoopService::TakeHand(const bool aIsReaching) noexcept
{
    if (aIsReaching == m_isReaching || m_helper == 0)
        return;

    m_isReaching = aIsReaching;
    RequestRevive request{};
    request.PlayerId = m_helper;
    request.State = aIsReaching ? ReviveState::kReaching : ReviveState::kStopped;
    m_transport.Send(request);
    ReachForEachOther(m_helper, aIsReaching);
}

void CoopService::ReachForEachOther(const uint32_t aPlayerId, const bool aIsReaching) const noexcept
{
    Actor* pOther = GetPlayerActor(aPlayerId);
    if (!pOther)
        return;

    Actor* pPlayer = PlayerCharacter::Get();
    if (aIsReaching)
    {
        HandMoves::ReachFor(pPlayer, pOther);
        HandMoves::ReachFor(pOther, pPlayer);
    }
    else
    {
        HandMoves::LetGo(pPlayer);
        HandMoves::LetGo(pOther);
    }
}

void CoopService::RunRevive(const double aDelta) noexcept
{
    const auto cNow = std::chrono::steady_clock::now();
    // In case the message that they got up never came, because they left
    for (auto it = m_downedPlayers.begin(); it != m_downedPlayers.end();)
    {
        if (cNow > it->second + 2s)
        {
            ShowDowned(it->first, 0);
            it = m_downedPlayers.erase(it);
        }
        else
            ++it;
    }

    if (m_isDown)
    {
        HelpUp(0);
        const bool cIsHolding = IsKeyDown(cHelpKey);
        if (m_helper != 0)
        {
            TakeHand(cIsHolding);
            m_holdTime += aDelta * (m_isReaching ? cTogetherSpeed : 1.0);
            ShowReviveProgress(m_holdTime / cReviveTime, m_isReaching);
            if (m_holdTime > cReviveTime + cHelpDelay * cTogetherSpeed)
            {
                TakeHand(false);
                m_helper = 0;
                m_holdTime = 0.0;
            }
            return;
        }
        if (m_isHopeless)
            return;

        m_isKeyUsed &= cIsHolding;
        m_holdTime = cIsHolding && !m_isKeyUsed ? m_holdTime + aDelta : 0.0;
        ShowReviveProgress(m_holdTime / cReviveTime, false);
        m_isHopeless = m_holdTime >= cReviveTime || GetStandingFriends().empty();
        return;
    }

    if (m_isKeyUsed)
    {
        // The game uses things when the key is let go, so that has to be over as well
        m_holdTime = IsKeyDown(cHelpKey) ? 0.0 : m_holdTime + aDelta;
        if (m_holdTime < 0.2)
            return;
        m_holdTime = 0.0;
        m_isKeyUsed = false;
        PlayerControls::GetInstance()->SetActivateEnabled(true);
    }

    if (m_downedPlayers.empty())
    {
        HelpUp(0);
        m_holdTime = 0.0;
        ShowReviveProgress(0.0, false);
        return;
    }

    uint32_t closest = 0;
    float closestDistance = cReviveDistance;
    for (const auto& [playerId, until] : m_downedPlayers)
    {
        const float cDistance = GetDistanceTo(playerId);
        if (cDistance <= closestDistance)
        {
            closest = playerId;
            closestDistance = cDistance;
        }
    }

    m_holdTime = closest != 0 && IsKeyDown(cHelpKey) ? m_holdTime + aDelta * (m_isHandTaken ? cTogetherSpeed : 1.0) : 0.0;
    HelpUp(m_holdTime > 0.0 ? closest : 0);
    ShowReviveProgress(m_holdTime / cReviveTime, m_isHandTaken);

    if (m_holdTime < cReviveTime)
        return;

    m_holdTime = 0.0;
    ShowReviveProgress(0.0, false);

    RequestRevive request{};
    request.PlayerId = closest;
    request.State = ReviveState::kDone;
    m_transport.Send(request);
    ReachForEachOther(closest, false);
    m_isHandTaken = false;
    m_helpedPlayer = 0;

    // They get up in a moment, holding the key for longer doesn't start over
    m_downedPlayers.erase(closest);
    // Neither does letting go of it start a conversation
    m_isKeyUsed = true;
    PlayerControls::GetInstance()->SetActivateEnabled(false);
    auto pArguments = CefListValue::Create();
    pArguments->SetInt(0, static_cast<int>(closest));
    Execute("helpedUp", pArguments);
}

void CoopService::TalkTo(const uint32_t aFormId) noexcept
{
    // The key also helps up those who are down
    if (m_isDown || !m_transport.IsConnected() || m_world.GetIntroService().IsRunning() || !m_world.GetPartyService().IsInParty())
        return;

    auto view = m_world.view<FormIdComponent, PlayerComponent, RemoteComponent>();
    for (const auto entity : view)
    {
        const uint32_t cPlayerId = view.get<PlayerComponent>(entity).Id;
        if (view.get<FormIdComponent>(entity).Id != aFormId || m_downedPlayers.contains(cPlayerId))
            continue;

        auto pArguments = CefListValue::Create();
        pArguments->SetInt(0, static_cast<int>(cPlayerId));
        Execute("talk", pArguments);
        InputService::SetUIActive(true);
        return;
    }
}

void CoopService::Interact(const uint32_t aTargetId, const InteractionKind aKind, const uint32_t aValue) noexcept
{
    if (aKind == InteractionKind::kAccept || aKind == InteractionKind::kDecline)
    {
        m_questionEnd = {};
        // Nobody else needs to know the answer
        if (aValue == static_cast<uint32_t>(InteractionKind::kAskStory))
        {
            if (aKind == InteractionKind::kAccept)
                m_world.ctx().at<QuestService>().CatchUp();
            return;
        }
    }
    else if (aKind == InteractionKind::kGesture)
        PlayGesture(PlayerCharacter::Get(), aValue);

    RequestInteraction request{};
    request.TargetId = aTargetId;
    request.Kind = static_cast<uint32_t>(aKind);
    request.Value = aValue;
    m_transport.Send(request);
}

void CoopService::AskToCatchUp(const uint32_t aPlayerId, const char* acpQuest) noexcept
{
    m_questionEnd = std::chrono::steady_clock::now() + cStoryQuestionTime;
    m_isAboutStory = true;

    auto pArguments = CefListValue::Create();
    pArguments->SetInt(0, static_cast<int>(aPlayerId));
    pArguments->SetInt(1, static_cast<int>(InteractionKind::kAskStory));
    pArguments->SetInt(2, 0);
    pArguments->SetString(3, acpQuest);
    Execute("interaction", pArguments);
}

void CoopService::OnInteraction(const NotifyInteraction& acMessage) noexcept
{
    const auto cKind = static_cast<InteractionKind>(acMessage.Kind);
    if (cKind == InteractionKind::kGesture)
    {
        if (Actor* pActor = GetPlayerActor(acMessage.PlayerId))
            PlayGesture(pActor, acMessage.Value);
        return;
    }

    if (acMessage.TargetId != m_transport.GetLocalPlayerId())
        return;

    if (cKind == InteractionKind::kAskTrade || cKind == InteractionKind::kAskGame)
    {
        m_questionEnd = std::chrono::steady_clock::now() + cQuestionTime;
        m_isAboutStory = false;
    }
    else if (cKind == InteractionKind::kDecline)
        m_questionEnd = {};

    auto pArguments = CefListValue::Create();
    pArguments->SetInt(0, static_cast<int>(acMessage.PlayerId));
    pArguments->SetInt(1, static_cast<int>(acMessage.Kind));
    pArguments->SetInt(2, static_cast<int>(acMessage.Value));
    Execute("interaction", pArguments);
}

void CoopService::RunQuestion() noexcept
{
    if (std::chrono::steady_clock::now() >= m_questionEnd)
        return;

    const bool cIsAccepted = IsKeyDown(cYesKey);
    if (!cIsAccepted && !IsKeyDown(cNoKey))
        return;

    m_questionEnd = {};
    auto pArguments = CefListValue::Create();
    pArguments->SetBool(0, cIsAccepted);
    Execute("answer", pArguments);

    // After the UI knows what to open, it would show the chat otherwise
    if (cIsAccepted && !m_isAboutStory)
        InputService::SetUIActive(true);
}

static bool CanDance(const Actor* apActor) noexcept
{
    return !apActor->IsInCombat() && !apActor->actorState.IsSittingOrSleeping() && !apActor->actorState.IsSwimming();
}

void CoopService::PlayGesture(Actor* apActor, const uint32_t aGesture) noexcept
{
    if (aGesture >= cStopDancing)
    {
        HandMoves::LetGo(apActor);
        return;
    }
    if (apActor->IsInCombat())
        return;
    if (aGesture >= cFirstDance)
    {
        if (!CanDance(apActor))
            return;
        if (apActor == PlayerCharacter::Get())
        {
            if (!m_isDancing && !m_gestures.contains(apActor->formID))
                m_wasFirstPerson = !PlayerCamera::Get()->IsThirdPerson();
            PlayerCamera::Get()->ForceThirdPerson();
            m_isDancing = true;
            m_dancePosition = {apActor->position.x, apActor->position.y, apActor->position.z};
        }
        // Everybody's clock says the same, so those who dance the same are in step
        const uint64_t cTick = m_transport.GetClock().GetCurrentTick();
        HandMoves::Dance(apActor, aGesture - cFirstDance, static_cast<float>(cTick % static_cast<uint64_t>(Dances::cLoop * 1000.f)) / 1000.f);
        return;
    }
    if (aGesture < cPickedGestures)
        HandMoves::LetGo(apActor);
    if (aGesture >= std::size(cGestures))
    {
        HandMoves::Play(apActor, aGesture - static_cast<uint32_t>(std::size(cGestures)));
        return;
    }
    // The player is looking at a menu or helping a friend, only the others see it
    if (aGesture >= cPickedGestures && apActor == PlayerCharacter::Get())
        return;

    // Players would only see their own gesture from the outside
    if (apActor == PlayerCharacter::Get())
    {
        if (!m_isDancing && !m_gestures.contains(apActor->formID))
            m_wasFirstPerson = !PlayerCamera::Get()->IsThirdPerson();
        PlayerCamera::Get()->ForceThirdPerson();
    }

    BSFixedString gestureEvent(cGestures[aGesture]);
    apActor->SendAnimationEvent(&gestureEvent);
    m_gestures[apActor->formID] = std::chrono::steady_clock::now() + cGestureTime;
}

// The game drops others like a corpse when they run out of health, and never lets them get up again
void CoopService::KneelOrStand(const uint32_t aPlayerId, const bool aIsDown) noexcept
{
    const Actor* pActor = GetPlayerActor(aPlayerId);
    if (!pActor)
        return;

    const uint32_t cFormId = pActor->formID;
    std::erase_if(m_pendingAnimations, [cFormId](const PendingAnimation& acPending) { return acPending.FormId == cFormId; });

    const auto cNow = std::chrono::steady_clock::now();
    if (aIsDown)
    {
        m_pendingAnimations.push_back({cFormId, "IdleForceDefaultState", cNow + 700ms});
        m_pendingAnimations.push_back({cFormId, "BleedOutStart", cNow + 1300ms});
    }
    else
    {
        m_pendingAnimations.push_back({cFormId, "BleedOutStop", cNow});
        // In case they weren't on their knees yet
        m_pendingAnimations.push_back({cFormId, "IdleForceDefaultState", cNow + 2500ms});
    }
}

void CoopService::RunDance() noexcept
{
    PlayerCharacter* pPlayer = PlayerCharacter::Get();
    if (m_isDancing)
    {
        const glm::vec3 cPosition{pPlayer->position.x, pPlayer->position.y, pPlayer->position.z};
        if (m_isDown || !CanDance(pPlayer) || pPlayer->actorState.IsMoving() || glm::distance(cPosition, m_dancePosition) > cDanceDistance)
            StopDancing();
    }

    // Closing the wheel with its own key would open it again
    const bool cIsEmoteKeyUp = m_isEmoteKeyUp;
    m_isEmoteKeyUp = !(GetAsyncKeyState(cEmoteKey) & 0x8000);
    if (!cIsEmoteKeyUp || !IsKeyDown(cEmoteKey))
        return;

    // The cursor is there in all menus where people type, or choose something
    static const BSFixedString s_cursorMenu("Cursor Menu");
    static const BSFixedString s_loadingMenu("Loading Menu");
    if (!m_world.GetOverlayService().GetInGame() || m_isDown || !CanDance(pPlayer) || m_world.GetIntroService().IsRunning() || UI::Get()->GetMenuOpen(s_cursorMenu) ||
        UI::Get()->GetMenuOpen(s_loadingMenu))
        return;

    Execute("emotes", CefListValue::Create());
    InputService::SetUIActive(true);
}

void CoopService::StopDancing() noexcept
{
    m_isDancing = false;
    HandMoves::LetGo(PlayerCharacter::Get());
    if (m_wasFirstPerson)
        PlayerCamera::Get()->ForceFirstPerson();

    RequestInteraction request{};
    request.Kind = static_cast<uint32_t>(InteractionKind::kGesture);
    request.Value = cStopDancing;
    m_transport.Send(request);
}

void CoopService::RunGestures() noexcept
{
    std::erase_if(
        m_pendingAnimations,
        [](const PendingAnimation& acPending)
        {
            if (std::chrono::steady_clock::now() < acPending.Time)
                return false;
            if (Actor* pActor = Cast<Actor>(TESForm::GetById(acPending.FormId)))
            {
                BSFixedString event(acPending.pEvent);
                pActor->SendAnimationEvent(&event);
            }
            return true;
        });

    for (auto it = m_gestures.begin(); it != m_gestures.end();)
    {
        if (std::chrono::steady_clock::now() < it->second)
        {
            ++it;
            continue;
        }

        if (Actor* pActor = Cast<Actor>(TESForm::GetById(it->first)))
        {
            BSFixedString stopEvent("IdleForceDefaultState");
            pActor->SendAnimationEvent(&stopEvent);
            if (pActor == PlayerCharacter::Get() && m_wasFirstPerson && !m_isDancing)
                PlayerCamera::Get()->ForceFirstPerson();
        }
        it = m_gestures.erase(it);
    }
}

void CoopService::ShowDowned(const uint32_t aPlayerId, const uint32_t aSeconds) const noexcept
{
    auto pArguments = CefListValue::Create();
    pArguments->SetInt(0, static_cast<int>(aPlayerId));
    pArguments->SetInt(1, static_cast<int>(aSeconds));
    Execute("downed", pArguments);
}

void CoopService::ShowReviveProgress(const double aProgress, const bool aIsTogether) noexcept
{
    // In small steps that the UI smooths out, instead of one each frame. Only zero is none at all.
    constexpr int cStep = 5;
    const int cPercent = aProgress > 0.0 ? std::clamp(static_cast<int>(aProgress * 100.0) / cStep * cStep, 1, 100) : 0;
    if (m_shownProgress == std::pair(cPercent, aIsTogether))
        return;
    m_shownProgress = {cPercent, aIsTogether};

    auto pArguments = CefListValue::Create();
    pArguments->SetInt(0, cPercent);
    pArguments->SetBool(1, aIsTogether);
    Execute("reviving", pArguments);
}

void CoopService::OnGrave(const NotifyGrave& acMessage) noexcept
{
    m_isRecovering = false;
    m_graveOpenTime = std::chrono::steady_clock::now() + cGraveDelay;
    m_graveGold = acMessage.Gold;
    m_graveCell = acMessage.CellId;
    m_graveWorldSpace = acMessage.WorldSpaceId;
    m_gravePosition = acMessage.Position;
    m_shownDistance = -2;

    if (acMessage.Recovered > 0)
    {
        Inventory::Entry gold{};
        if (m_world.GetModSystem().GetServerModId(cGoldId, gold.BaseId))
        {
            gold.Count = acMessage.Recovered;
            PlayerCharacter::Get()->AddOrRemoveItem(gold);
            m_isSaveNeeded = true;
        }
    }

    String place{};
    const auto& cModSystem = m_world.GetModSystem();
    if (const auto* pWorldSpace = Cast<TESWorldSpace>(TESForm::GetById(cModSystem.GetGameId(m_graveWorldSpace))); m_graveWorldSpace && pWorldSpace)
        place = pWorldSpace->GetName();
    else if (const auto* pCell = Cast<TESObjectCELL>(TESForm::GetById(cModSystem.GetGameId(m_graveCell))))
        place = pCell->GetName();

    auto pArguments = CefListValue::Create();
    pArguments->SetInt(0, m_graveGold);
    pArguments->SetString(1, place.c_str());
    pArguments->SetInt(2, acMessage.Recovered);
    Execute("grave", pArguments);
}

void CoopService::RunGrave() noexcept
{
    if (m_graveGold <= 0 || m_isDown)
        return;

    PlayerCharacter* pPlayer = PlayerCharacter::Get();
    const auto& cModSystem = m_world.GetModSystem();

    const TESWorldSpace* pWorldSpace = pPlayer->GetWorldSpace();
    const TESObjectCELL* pCell = pPlayer->GetParentCellEx();
    const bool cIsSamePlace = m_graveWorldSpace ? pWorldSpace && pWorldSpace->formID == cModSystem.GetGameId(m_graveWorldSpace)
                                                : !pWorldSpace && pCell && pCell->formID == cModSystem.GetGameId(m_graveCell);

    int32_t distance = -1;
    int32_t angle = 0;
    if (cIsSamePlace)
    {
        const glm::vec3 cOffset = m_gravePosition - glm::vec3(pPlayer->position);
        const float cLength = glm::length(cOffset);

        if (cLength <= cGraveDistance && !m_isRecovering && std::chrono::steady_clock::now() >= m_graveOpenTime)
            m_isRecovering = m_transport.Send(RequestGraveRecovery());

        distance = static_cast<int32_t>(cLength / cUnitsPerMeter);
        const float cDegrees = (std::atan2(cOffset.x, cOffset.y) - pPlayer->rotation.z) * 180.f / std::numbers::pi_v<float>;
        angle = static_cast<int32_t>(std::lround(cDegrees));
    }

    if (distance == m_shownDistance && angle == m_shownAngle)
        return;
    m_shownDistance = distance;
    m_shownAngle = angle;

    auto pArguments = CefListValue::Create();
    pArguments->SetInt(0, distance);
    pArguments->SetInt(1, angle);
    Execute("graveDirection", pArguments);
}
