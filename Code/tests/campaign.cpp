#include <TiltedCore/Stl.hpp>
#include <TiltedCore/Buffer.hpp>
#include <TiltedCore/Serialization.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <catch2/catch.hpp>

#include <Structs/Campaign.h>
#include <Messages/ClientMessageFactory.h>
#include <Messages/ServerMessageFactory.h>

using namespace TiltedPhoques;

namespace
{
Inventory::Entry MakeItem(const uint32_t aModId, const uint32_t aBaseId, const int32_t aCount)
{
    Inventory::Entry item{};
    item.BaseId = GameId(aModId, aBaseId);
    item.Count = aCount;
    return item;
}
} // namespace

TEST_CASE("Stash moves items without making or losing any", "[campaign]")
{
    Campaign campaign{};
    REQUIRE(campaign.Deposit(MakeItem(0, 0x12EB7, 3), "Iron Sword", "A"));
    REQUIRE(campaign.Deposit(MakeItem(0, 0x12EB7, 2), "Iron Sword", "A"));
    REQUIRE(campaign.Items.size() == 1);
    REQUIRE(campaign.Items[0].Item.Count == 5);

    REQUIRE(campaign.Deposit(MakeItem(0, 0x12EB7, 1), "Iron Sword", "B"));
    REQUIRE(campaign.Items.size() == 2);

    const uint32_t cId = campaign.Items[0].Id;
    REQUIRE(campaign.Withdraw(cId, 2)->Count == 2);
    // Asking for more than there is gives what's left, once
    REQUIRE(campaign.Withdraw(cId, 100)->Count == 3);
    REQUIRE_FALSE(campaign.Withdraw(cId, 1));
    REQUIRE(campaign.Items.size() == 1);
}

TEST_CASE("Stash refuses what it can't give back", "[campaign]")
{
    Campaign campaign{};
    REQUIRE_FALSE(campaign.Deposit(MakeItem(0, 0x12EB7, 0), "", "A"));
    REQUIRE_FALSE(campaign.Deposit(MakeItem(0, 0x12EB7, -4), "", "A"));
    REQUIRE_FALSE(campaign.Deposit(MakeItem(0, 0, 1), "", "A"));
    REQUIRE_FALSE(campaign.Deposit(MakeItem(UINT32_MAX, 0x800, 1), "Potion", "A"));

    auto questItem = MakeItem(0, 0x12EB7, 1);
    questItem.IsQuestItem = true;
    REQUIRE_FALSE(campaign.Deposit(questItem, "", "A"));

    REQUIRE(campaign.Deposit(MakeItem(0, 0xF, INT32_MAX), "Gold", "A"));
    REQUIRE_FALSE(campaign.Deposit(MakeItem(0, 0xF, 1), "Gold", "A"));
    REQUIRE_FALSE(campaign.Withdraw(campaign.Items[0].Id, -1));

    for (uint32_t i = 1; i < Campaign::kMaxItems; ++i)
        REQUIRE(campaign.Deposit(MakeItem(1, i, 1), "", "A"));
    REQUIRE_FALSE(campaign.Deposit(MakeItem(2, 1, 1), "", "A"));
}

TEST_CASE("Campaign survives a restart with other mod ids", "[campaign]")
{
    Campaign campaign{};
    REQUIRE(campaign.Deposit(MakeItem(0, 0x12EB7, 3), "Espada de hierro", "A"));

    auto enchanted = MakeItem(7, 0x801, 1);
    enchanted.ExtraEnchantId = GameId(UINT32_MAX, 0x900);
    enchanted.ExtraHealth = 1.5f;
    enchanted.EnchantData.IsWeapon = true;
    enchanted.EnchantData.Effects.push_back({10.f, 1, 5, 2.f, GameId(0, 0x4605A)});
    REQUIRE(campaign.Deposit(enchanted, "Perdición", "B"));

    Campaign::Grave grave{};
    grave.Owner = "B";
    grave.Gold = 250;
    grave.WorldSpaceId = GameId(0, 0x3C);
    grave.Position = glm::vec3(-1200.f, 340.f, 5.f);
    campaign.Bury(grave);

    const auto cFile = campaign.Save(
        [](const uint32_t aId) -> std::optional<Campaign::Mod>
        {
            if (aId == 0)
                return Campaign::Mod{"Skyrim.esm", false};
            if (aId == 7)
                return Campaign::Mod{"Weapons.esl", true};
            return std::nullopt;
        });

    // The mods load the other way around this time
    const auto cGetModId = [](const Campaign::Mod& acMod) -> uint32_t { return acMod.IsLite ? 0 : 3; };

    Campaign loaded{};
    REQUIRE(loaded.Load(cFile.data(), cFile.size(), cGetModId));
    REQUIRE(loaded.NextId == campaign.NextId);
    REQUIRE(loaded.Items.size() == 2);
    REQUIRE(loaded.Items[0].Item.BaseId == GameId(3, 0x12EB7));
    REQUIRE(loaded.Items[0].Item.Count == 3);
    REQUIRE(loaded.Items[0].Name == "Espada de hierro");
    REQUIRE(loaded.Items[1].Item.BaseId == GameId(0, 0x801));
    REQUIRE(loaded.Items[1].Item.ExtraEnchantId == GameId(UINT32_MAX, 0x900));
    REQUIRE(loaded.Items[1].Item.ExtraHealth == 1.5f);
    REQUIRE(loaded.Items[1].Item.EnchantData.Effects[0].EffectId == GameId(3, 0x4605A));
    REQUIRE(loaded.FindGrave("B")->WorldSpaceId == GameId(3, 0x3C));
    REQUIRE(loaded.Recover("B") == 250);
    REQUIRE(loaded.Recover("B") == 0);

    // A damaged file is noticed, and doesn't replace what's there
    for (size_t i = 0; i < cFile.size(); ++i)
    {
        auto damaged = cFile;
        damaged[i] ^= 0x10;
        REQUIRE_FALSE(loaded.Load(damaged.data(), damaged.size(), cGetModId));
    }
    REQUIRE_FALSE(loaded.Load(cFile.data(), cFile.size() / 2, cGetModId));
    REQUIRE(loaded.Items.size() == 2);
}

TEST_CASE("Dying again loses the earlier gold", "[campaign]")
{
    Campaign campaign{};
    Campaign::Grave grave{};
    grave.Owner = "A";
    grave.Gold = 100;
    campaign.Bury(grave);
    grave.Gold = 40;
    campaign.Bury(grave);
    REQUIRE(campaign.Graves.size() == 1);
    REQUIRE(campaign.Recover("A") == 40);
}

TEST_CASE("Coop messages", "[encoding]")
{
    Buffer buffer(4096);

    RequestStash request{};
    request.IsDeposit = true;
    request.Token = 9;
    request.Name = "Poción";
    request.Item = MakeItem(1, 2, 3);
    {
        Buffer::Writer writer(&buffer);
        request.Serialize(writer);
        Buffer::Reader reader(&buffer);
        const auto pMessage = CastUnique<RequestStash>(ClientMessageFactory{}.Extract(reader));
        REQUIRE(pMessage);
        REQUIRE(*pMessage == request);
    }

    NotifyStash notify{};
    notify.Items.resize(2);
    notify.Items[1].Id = 5;
    notify.Items[1].Owner = "A";
    {
        Buffer::Writer writer(&buffer);
        notify.Serialize(writer);
        Buffer::Reader reader(&buffer);
        const auto pMessage = CastUnique<NotifyStash>(ServerMessageFactory{}.Extract(reader));
        REQUIRE(pMessage);
        REQUIRE(*pMessage == notify);
    }
}

TEST_CASE("Looted items don't come back with the server's inventory", "[campaign]")
{
    Inventory corpse{};
    auto worn = MakeItem(0, 0x12E49, 1);
    worn.ExtraWorn = true;
    corpse.Entries = {MakeItem(0, 0xF, 30), worn, MakeItem(0, 0x64B33, 2)};

    corpse.Loot(MakeItem(0, 0xF, 30));
    // It isn't worn anymore by the time it's taken
    corpse.Loot(MakeItem(0, 0x12E49, 1));
    corpse.Loot(MakeItem(0, 0x64B33, 1));
    corpse.Loot(MakeItem(0, 0xABCDE, 1));

    REQUIRE(corpse.Entries.size() == 1);
    REQUIRE(corpse.Entries[0].BaseId == GameId(0, 0x64B33));
    REQUIRE(corpse.Entries[0].Count == 1);
}
