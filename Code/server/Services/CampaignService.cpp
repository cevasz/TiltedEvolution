#include <Services/CampaignService.h>

#include <Components.h>
#include <GameServer.h>
#include <World.h>

#include <Events/PlayerJoinEvent.h>

#include <Messages/NotifyGrave.h>
#include <Messages/NotifyStash.h>
#include <Messages/NotifyStashTransfer.h>
#include <Messages/RequestGraveRecovery.h>
#include <Messages/RequestStash.h>

#include <filesystem>
#include <fstream>

namespace
{
constexpr char kFileName[] = "campaign.dat";
constexpr char kTempFileName[] = "campaign.dat.tmp";
constexpr char kDamagedFileName[] = "campaign.dat.damaged";
} // namespace

CampaignService::CampaignService(World& aWorld, entt::dispatcher& aDispatcher) noexcept
    : m_world(aWorld)
{
    m_joinConnection = aDispatcher.sink<PlayerJoinEvent>().connect<&CampaignService::OnPlayerJoin>(this);
    m_stashConnection = aDispatcher.sink<PacketEvent<RequestStash>>().connect<&CampaignService::OnRequestStash>(this);
    m_graveConnection = aDispatcher.sink<PacketEvent<RequestGraveRecovery>>().connect<&CampaignService::OnRequestGraveRecovery>(this);

    Load();
}

void CampaignService::Load() noexcept
{
    std::ifstream file(kFileName, std::ios::binary);
    if (!file)
        return;

    const std::vector<char> cData((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    file.close();

    auto& mods = m_world.ctx().at<ModsComponent>();
    const bool cIsLoaded = m_campaign.Load(
        reinterpret_cast<const uint8_t*>(cData.data()), cData.size(), [&mods](const Campaign::Mod& acMod) { return acMod.IsLite ? mods.AddLite(acMod.Filename) : mods.AddStandard(acMod.Filename); });

    if (!cIsLoaded)
    {
        // Saving would overwrite it, and someone may still want to rescue it
        std::error_code ec;
        std::filesystem::rename(kFileName, kDamagedFileName, ec);
        spdlog::error("{} is damaged, starting with an empty stash. The old file is kept as {}", kFileName, kDamagedFileName);
        return;
    }

    spdlog::info("Loaded the shared stash: {} items", m_campaign.Items.size());
}

void CampaignService::Save() const noexcept
{
    const auto& cMods = m_world.ctx().at<ModsComponent>();
    const auto cData = m_campaign.Save(
        [&cMods](const uint32_t aId) -> std::optional<Campaign::Mod>
        {
            for (const auto& [filename, entry] : cMods.GetStandardMods())
            {
                if (entry.id == aId)
                    return Campaign::Mod{filename, false};
            }
            for (const auto& [filename, entry] : cMods.GetLiteMods())
            {
                if (entry.id == aId)
                    return Campaign::Mod{filename, true};
            }
            return std::nullopt;
        });

    // The old file is only replaced by a complete new one, in case the game or the power goes out halfway
    {
        std::ofstream file(kTempFileName, std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(cData.data()), static_cast<std::streamsize>(cData.size()));
        file.close();
        if (!file)
        {
            spdlog::error("Could not write {}, the shared stash isn't saved", kTempFileName);
            return;
        }
    }

    std::error_code ec;
    std::filesystem::rename(kTempFileName, kFileName, ec);
    if (ec)
        spdlog::error("Could not replace {}: {}", kFileName, ec.message());
}

void CampaignService::Bury(const Player* apPlayer, const int32_t aGold, const GameId& acCellId, const GameId& acWorldSpaceId, const Vector3_NetQuantize& acPosition) noexcept
{
    Campaign::Grave grave{};
    grave.Owner = apPlayer->GetUsername();
    grave.Gold = aGold;
    grave.CellId = acCellId;
    grave.WorldSpaceId = acWorldSpaceId;
    grave.Position = acPosition;

    m_campaign.Bury(grave);
    Save();
    SendGrave(apPlayer, 0);
}

void CampaignService::SendGrave(const Player* apPlayer, const int32_t aRecovered) const noexcept
{
    NotifyGrave notify{};
    notify.Recovered = aRecovered;

    if (const auto* cpGrave = m_campaign.FindGrave(apPlayer->GetUsername()))
    {
        notify.Gold = cpGrave->Gold;
        notify.CellId = cpGrave->CellId;
        notify.WorldSpaceId = cpGrave->WorldSpaceId;
        notify.Position = cpGrave->Position;
    }

    apPlayer->Send(notify);
}

void CampaignService::OnPlayerJoin(const PlayerJoinEvent& acEvent) noexcept
{
    if (m_campaign.FindGrave(acEvent.pPlayer->GetUsername()))
        SendGrave(acEvent.pPlayer, 0);
}

void CampaignService::OnRequestGraveRecovery(const PacketEvent<RequestGraveRecovery>& acMessage) noexcept
{
    const int32_t cGold = m_campaign.Recover(acMessage.pPlayer->GetUsername());
    if (cGold == 0)
        return;

    Save();
    SendGrave(acMessage.pPlayer, cGold);
}

void CampaignService::OnRequestStash(const PacketEvent<RequestStash>& acMessage) noexcept
{
    const auto& cRequest = acMessage.Packet;

    NotifyStash stash{};

    // Just looking
    if (!cRequest.IsDeposit && cRequest.ItemId == 0)
    {
        stash.Items = m_campaign.Items;
        acMessage.pPlayer->Send(stash);
        return;
    }

    NotifyStashTransfer transfer{};
    transfer.Token = cRequest.Token;

    if (cRequest.IsDeposit)
    {
        transfer.IsAccepted = m_campaign.Deposit(cRequest.Item, cRequest.Name, acMessage.pPlayer->GetUsername());
        // The player already gave it away, so it goes back
        if (!transfer.IsAccepted)
            transfer.Item = cRequest.Item;
    }
    else if (const auto cItem = m_campaign.Withdraw(cRequest.ItemId, cRequest.Item.Count))
    {
        transfer.IsAccepted = true;
        transfer.Item = *cItem;
    }

    if (transfer.IsAccepted)
        Save();

    acMessage.pPlayer->Send(transfer);

    stash.Items = m_campaign.Items;
    GameServer::Get()->SendToPlayers(stash);
}
