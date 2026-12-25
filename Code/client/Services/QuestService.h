#pragma once

#include <World.h>
#include <Events/EventDispatcher.h>
#include <Games/Events.h>

struct NotifyPartyInfo;
struct NotifyQuestUpdate;
struct NotifyStory;
struct DisconnectedEvent;
struct PartyLeftEvent;
struct UpdateEvent;

struct TESQuest;

/**
 * @brief Syncs quest starts, stops and stages across the party
 *
 * Every client runs the party's quests itself (scripts, scenes, dialogue), and only starts, stops and stages are
 * shared. Anything else a quest holds (aliases, script properties) only matches when the stage fragments produce it.
 *
 * Sending: TESQuestStartStopEvent and TESQuestStageEvent go out as RequestQuestUpdate, only in a party (outside one, an
 * update may prompt the overlay to suggest one). Failed starts, quests without stages and those in
 * kNonSyncableQuestIds are never sent, and the server drops None/Miscellaneous ones unless bEnableMiscQuestSync is set.
 *
 * Relaying: the server sends updates to the rest of the party as NotifyQuestUpdate. Members' scripts often reach the
 * same stage on their own, so it relays each once, from whoever reaches it first, until the quest next starts or stops.
 *
 * Applying: stages go through ScriptSetStage so their fragments run (and a stopped quest restarts), skipping those
 * already reached. Stops skip scripts. ScopedQuestOverride keeps the events this fires from being sent back.
 *
 * Scenes: setting a stage a playing scene waits on can end its phase early, skipping its lines and scripts and leaving
 * the quest stuck. So the leader, whose world the party follows, holds member stages that an upcoming phase checks and
 * queues later ones behind them. Members apply every stage right away.
 *
 * Catching up: all of that only reaches those who are there. So players tell each other every stage they've reached when
 * they meet, and whoever is behind may run the missing ones, in order and one at a time. Until they do, or get there by
 * themselves, updates to that story don't apply to them. Only stories told in a fixed order take part, see IsStoryQuest.
 */
class QuestService final : public BSTEventSink<TESQuestStartStopEvent>,
                           BSTEventSink<TESQuestStageEvent>,
                           BSTEventSink<TESQuestStageItemDoneEvent>,
                           BSTEventSink<TESSceneEvent>,
                           BSTEventSink<TESSceneActionEvent>,
                           BSTEventSink<TESScenePhaseEvent>,
                           BSTEventSink<TESTopicInfoEvent>
{
public:
    QuestService(World&, entt::dispatcher&);
    ~QuestService() = default;

    static bool IsNonSyncableQuest(TESQuest* apQuest);
    static void DebugDumpQuests();
    static bool StopQuest(uint32_t aformId);

    // Runs the stages of the last friend found to be further in the story
    void CatchUp() noexcept;
    [[nodiscard]] static bool IsCatchingUp() noexcept { return s_isCatchingUp; }

    struct HeldStages
    {
        // Member stages not applied yet, sorted
        Vector<uint16_t> Stages{};
        // A stage per log entry of the applied stages whose fragment hasn't run yet
        Vector<uint16_t> PendingItems{};
    };

private:
    void OnConnected(const ConnectedEvent&) noexcept;
    void OnUpdate(const UpdateEvent&) noexcept;
    void OnDisconnected(const DisconnectedEvent&) noexcept;
    void OnPartyLeft(const PartyLeftEvent&) noexcept;

    BSTEventResult OnEvent(const TESQuestStartStopEvent*, const EventDispatcher<TESQuestStartStopEvent>*) override;
    BSTEventResult OnEvent(const TESQuestStageEvent*, const EventDispatcher<TESQuestStageEvent>*) override;
    BSTEventResult OnEvent(const TESQuestStageItemDoneEvent*, const EventDispatcher<TESQuestStageItemDoneEvent>*) override;
    BSTEventResult OnEvent(const TESSceneEvent*, const EventDispatcher<TESSceneEvent>*) override;
    BSTEventResult OnEvent(const TESSceneActionEvent*, const EventDispatcher<TESSceneActionEvent>*) override;
    BSTEventResult OnEvent(const TESScenePhaseEvent*, const EventDispatcher<TESScenePhaseEvent>*) override;
    BSTEventResult OnEvent(const TESTopicInfoEvent*, const EventDispatcher<TESTopicInfoEvent>*) override;

    void OnQuestUpdate(const NotifyQuestUpdate&) noexcept;
    void OnPartyInfo(const NotifyPartyInfo&) noexcept;
    void OnStory(const NotifyStory&) noexcept;
    void RunCatchUp() noexcept;
    // Whether a friend has reached later stages of the story the quest belongs to
    [[nodiscard]] bool IsBehind(TESQuest* apQuest) const noexcept;
    void ForgetMissingStages() noexcept;
    void HoldStage(TESQuest* apQuest, uint16_t aStage) noexcept;
    // The quest's held stages, while it has stages to apply or fragments to wait for. Drops the stages that can't be
    // applied anymore.
    HeldStages* GetHeldStages(uint32_t aQuestFormId, TESQuest* apQuest) noexcept;
    void NotifyOverlayOfQuestUpdate(uint32_t aFormId) noexcept;

    World& m_world;
    // Keyed by quest form ID
    Map<uint32_t, HeldStages> m_heldStages{};

    struct StoryStage
    {
        uint32_t QuestFormId;
        uint16_t Stage;
    };
    // What a friend has reached and the player hasn't, in the order to run it
    Vector<StoryStage> m_missingStages{};
    size_t m_nextMissingStage = 0;
    std::chrono::steady_clock::time_point m_catchUpTime{};
    // Quest events also come from script threads
    static inline std::atomic<bool> s_isCatchingUp = false;
    Vector<uint32_t> m_knownMembers{};

    entt::scoped_connection m_joinedConnection;
    entt::scoped_connection m_updateConnection;
    entt::scoped_connection m_disconnectedConnection;
    entt::scoped_connection m_leftConnection;
    entt::scoped_connection m_questUpdateConnection;
    entt::scoped_connection m_partyInfoConnection;
    entt::scoped_connection m_storyConnection;
};
