#pragma once

#include <Events/PacketEvent.h>
#include <Structs/Campaign.h>

struct World;
struct PlayerJoinEvent;
struct RequestStash;
struct RequestGraveRecovery;

/**
 * @brief Keeps what the players share on disk: their stash, and the gold they lost where they died.
 */
struct CampaignService
{
    CampaignService(World& aWorld, entt::dispatcher& aDispatcher) noexcept;
    ~CampaignService() noexcept = default;

    TP_NOCOPYMOVE(CampaignService);

    void Bury(const Player* apPlayer, int32_t aGold, const GameId& acCellId, const GameId& acWorldSpaceId, const Vector3_NetQuantize& acPosition) noexcept;

protected:
    void OnPlayerJoin(const PlayerJoinEvent& acEvent) noexcept;
    void OnRequestStash(const PacketEvent<RequestStash>& acMessage) noexcept;
    void OnRequestGraveRecovery(const PacketEvent<RequestGraveRecovery>& acMessage) noexcept;

private:
    void Load() noexcept;
    void Save() const noexcept;
    void SendGrave(const Player* apPlayer, int32_t aRecovered) const noexcept;

    World& m_world;
    Campaign m_campaign{};

    entt::scoped_connection m_joinConnection;
    entt::scoped_connection m_stashConnection;
    entt::scoped_connection m_graveConnection;
};
