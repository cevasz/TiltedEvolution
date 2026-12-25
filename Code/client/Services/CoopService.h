#pragma once

#include <Structs/GameId.h>
#include <Structs/Inventory.h>
#include <Structs/Vector3_NetQuantize.h>

struct World;
struct TransportService;
struct UpdateEvent;
struct DisconnectedEvent;
struct NotifyStash;
struct NotifyStashTransfer;
struct NotifyDowned;
struct NotifyRevive;
struct NotifyGrave;
struct NotifyInteraction;
struct Actor;

// The UI gives most of these their meaning, see models/interaction.ts
enum class InteractionKind : uint32_t
{
    kAskTrade,
    kAskGame,
    kAccept,
    kDecline,
    kMove,
    kDice,
    kGesture,
    // From the game itself, once a friend turns out to be further in the story
    kAskStory
};

/**
 * @brief What makes playing together different from playing alone: the shared stash, helping each other up, going back
 * for lost gold, and enemies that are a match for more than one player.
 */
struct CoopService
{
    CoopService(World& aWorld, entt::dispatcher& aDispatcher, TransportService& aTransport) noexcept;
    ~CoopService() noexcept = default;

    TP_NOCOPYMOVE(CoopService);

    // Shared stash
    void OpenStash() noexcept;
    void Deposit(uint32_t aIndex, int32_t aCount) noexcept;
    void Withdraw(uint32_t aId, int32_t aCount) noexcept;

    // Talking to each other
    void TalkTo(uint32_t aFormId) noexcept;
    void Interact(uint32_t aTargetId, InteractionKind aKind, uint32_t aValue) noexcept;
    void AskToCatchUp(uint32_t aPlayerId, const char* acpQuest) noexcept;

    // Tells the friends nearby that the player is down. Returns how long they have to help, 0 if nobody can.
    uint32_t GoDown() noexcept;
    void GetUp() noexcept;
    [[nodiscard]] bool WasRevived() const noexcept { return m_wasRevived; }
    // Nobody is left to help, or the player doesn't want to wait
    [[nodiscard]] bool IsHopeless() const noexcept { return m_isHopeless; }

    // Damage is scaled instead of health: health is saved with the game, and would stay that way without the friend.
    // Can be called from any thread.
    [[nodiscard]] float GetDamageToEnemies() const noexcept { return m_damageToEnemies; }
    [[nodiscard]] float GetDamageFromEnemies() const noexcept { return m_damageFromEnemies; }

protected:
    void OnUpdate(const UpdateEvent& acEvent) noexcept;
    void OnDisconnected(const DisconnectedEvent&) noexcept;
    void OnStash(const NotifyStash& acMessage) const noexcept;
    void OnStashTransfer(const NotifyStashTransfer& acMessage) noexcept;
    void OnDowned(const NotifyDowned& acMessage) noexcept;
    void OnRevive(const NotifyRevive& acMessage) noexcept;
    void OnGrave(const NotifyGrave& acMessage) noexcept;
    void OnInteraction(const NotifyInteraction& acMessage) noexcept;

private:
    struct Friend
    {
        uint32_t PlayerId;
        float Distance;
    };

    // The other players in the same place, not counting those who are down
    [[nodiscard]] Vector<Friend> GetStandingFriends() const noexcept;
    [[nodiscard]] Actor* GetPlayerActor(uint32_t aPlayerId) const noexcept;
    [[nodiscard]] float GetDistanceTo(uint32_t aPlayerId) const noexcept;

    void RunScaling() noexcept;
    void RunRevive(double aDelta) noexcept;
    void RunGrave() noexcept;
    void RunQuestion() noexcept;
    void RunGestures() noexcept;
    void RunDance() noexcept;
    void StopDancing() noexcept;
    void HelpUp(uint32_t aPlayerId) noexcept;
    void TakeHand(bool aIsReaching) noexcept;
    void ReachForEachOther(uint32_t aPlayerId, bool aIsReaching) const noexcept;
    void PlayGesture(Actor* apActor, uint32_t aGesture) noexcept;
    void KneelOrStand(uint32_t aPlayerId, bool aIsDown) noexcept;
    void SendOwnItems() noexcept;
    void ShowDowned(uint32_t aPlayerId, uint32_t aSeconds) const noexcept;
    void RunSave() noexcept;
    void ShowReviveProgress(double aProgress, bool aIsTogether) noexcept;

    World& m_world;
    TransportService& m_transport;

    std::atomic<float> m_damageToEnemies{1.f};
    std::atomic<float> m_damageFromEnemies{1.f};
    double m_scalingTimer = 0.0;
    bool m_isTogether = false;

    // What the stash window currently lists as the player's own
    Vector<Inventory::Entry> m_ownItems{};
    // Items on their way to the stash. They come back if the server never answers.
    Map<uint32_t, Inventory::Entry> m_deposits{};
    uint32_t m_nextToken = 1;
    // Something moved between the player and what the server keeps
    bool m_isSaveNeeded = false;

    bool m_isDown = false;
    bool m_wasRevived = false;
    bool m_isHopeless = false;
    Map<uint32_t, std::chrono::steady_clock::time_point> m_downedPlayers{};
    double m_holdTime = 0.0;
    std::pair<int, bool> m_shownProgress{};
    // Who sees that this player is helping them up, and whether they took the hand
    uint32_t m_helpedPlayer = 0;
    bool m_isHandTaken = false;
    // The other way around, while this player is down
    uint32_t m_helper = 0;
    bool m_isReaching = false;
    // Still holding the key from taking a hand, that isn't giving up
    bool m_isKeyUsed = false;

    // A friend asked something that can still be answered until then
    std::chrono::steady_clock::time_point m_questionEnd{};
    bool m_isAboutStory = false;
    // Actors in the middle of a gesture, most of those go on until they are stopped
    Map<uint32_t, std::chrono::steady_clock::time_point> m_gestures{};
    bool m_wasFirstPerson = false;
    // Only the player's own dance, the others tell when theirs is over
    bool m_isDancing = false;
    glm::vec3 m_dancePosition{};
    bool m_isEmoteKeyUp = false;
    // Animations for later, one can only follow the other after a moment
    struct PendingAnimation
    {
        uint32_t FormId;
        const char* pEvent;
        std::chrono::steady_clock::time_point Time;
    };
    Vector<PendingAnimation> m_pendingAnimations{};

    int32_t m_graveGold = 0;
    GameId m_graveCell{};
    GameId m_graveWorldSpace{};
    glm::vec3 m_gravePosition{};
    bool m_isRecovering = false;
    std::chrono::steady_clock::time_point m_graveOpenTime{};
    double m_graveTimer = 0.0;
    int32_t m_shownDistance = -2;
    int32_t m_shownAngle = 0;

    entt::scoped_connection m_updateConnection;
    entt::scoped_connection m_disconnectedConnection;
    entt::scoped_connection m_stashConnection;
    entt::scoped_connection m_stashTransferConnection;
    entt::scoped_connection m_downedConnection;
    entt::scoped_connection m_reviveConnection;
    entt::scoped_connection m_graveConnection;
    entt::scoped_connection m_interactionConnection;
};
