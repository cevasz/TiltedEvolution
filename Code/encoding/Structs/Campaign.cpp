#include <Structs/Campaign.h>
#include <TiltedCore/Serialization.hpp>

#include <algorithm>
#include <cstring>

using TiltedPhoques::Buffer;
using TiltedPhoques::Serialization;

namespace
{
constexpr uint32_t kMagic = 0x43505453; // STPC
constexpr uint32_t kVersion = 1;
// Things made during the game, like the enchantments of players, don't come from a mod
constexpr uint32_t kNoMod = UINT32_MAX;
constexpr size_t kHeaderSize = 3 * sizeof(uint32_t);

// FNV-1a
uint32_t Checksum(const uint8_t* apData, const size_t aSize) noexcept
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < aSize; ++i)
        hash = (hash ^ apData[i]) * 16777619u;
    return hash;
}

template <class T> void ForEachGameId(T& aCampaign, const std::function<void(GameId&)>& acVisit) noexcept
{
    for (StashItem& item : aCampaign.Items)
    {
        acVisit(item.Item.BaseId);
        acVisit(item.Item.ExtraEnchantId);
        acVisit(item.Item.ExtraPoisonId);
        for (auto& effect : item.Item.EnchantData.Effects)
            acVisit(effect.EffectId);
    }

    for (Campaign::Grave& grave : aCampaign.Graves)
    {
        acVisit(grave.CellId);
        acVisit(grave.WorldSpaceId);
    }
}
} // namespace

bool Campaign::Deposit(const Inventory::Entry& acItem, const String& acName, const String& acOwner) noexcept
{
    if (acItem.Count <= 0 || !acItem.BaseId || acItem.BaseId.ModId == kNoMod || acItem.IsQuestItem || acItem.EnchantData.Effects.size() > kMaxEffects)
        return false;

    Inventory::Entry item = acItem;
    item.ExtraWorn = item.ExtraWornLeft = false;

    // Stacks only from the same player, so it stays clear who left what
    const auto cSame = std::find_if(
        Items.begin(), Items.end(),
        [&](const StashItem& acOther) { return acOther.Owner == acOwner && acOther.Item.CanBeMerged(item) && acOther.Item.EnchantData.Effects.empty() && item.EnchantData.Effects.empty(); });
    if (cSame != Items.end())
    {
        if (cSame->Item.Count > INT32_MAX - item.Count)
            return false;

        cSame->Item.Count += item.Count;
        return true;
    }

    if (Items.size() >= kMaxItems)
        return false;

    StashItem entry{};
    entry.Id = NextId++;
    entry.Name = acName.substr(0, kMaxNameLength);
    entry.Owner = acOwner.substr(0, kMaxNameLength);
    entry.Item = item;
    Items.push_back(std::move(entry));
    return true;
}

std::optional<Inventory::Entry> Campaign::Withdraw(const uint32_t aId, const int32_t aCount) noexcept
{
    const auto cItem = std::find_if(Items.begin(), Items.end(), [aId](const StashItem& acItem) { return acItem.Id == aId; });
    if (cItem == Items.end() || aCount <= 0)
        return std::nullopt;

    Inventory::Entry result = cItem->Item;
    result.Count = std::min(aCount, cItem->Item.Count);

    cItem->Item.Count -= result.Count;
    if (cItem->Item.Count <= 0)
        Items.erase(cItem);

    return result;
}

void Campaign::Bury(const Grave& acGrave) noexcept
{
    Recover(acGrave.Owner);
    if (acGrave.Gold > 0)
        Graves.push_back(acGrave);
}

const Campaign::Grave* Campaign::FindGrave(const String& acOwner) const noexcept
{
    const auto cGrave = std::find_if(Graves.begin(), Graves.end(), [&acOwner](const Grave& acGrave) { return acGrave.Owner == acOwner; });
    return cGrave == Graves.end() ? nullptr : &*cGrave;
}

int32_t Campaign::Recover(const String& acOwner) noexcept
{
    const auto cGrave = std::find_if(Graves.begin(), Graves.end(), [&acOwner](const Grave& acGrave) { return acGrave.Owner == acOwner; });
    if (cGrave == Graves.end())
        return 0;

    const int32_t cGold = cGrave->Gold;
    Graves.erase(cGrave);
    return cGold;
}

Vector<uint8_t> Campaign::Save(const TFindMod& acFindMod) const noexcept
{
    // Mod ids become positions in a list of names. Position 0 is for ids that don't belong to a mod
    Campaign copy = *this;
    Vector<Mod> mods{};
    Vector<uint32_t> modIds{};
    ForEachGameId(
        copy,
        [&](GameId& aId)
        {
            if (!aId)
            {
                aId.ModId = 0;
                return;
            }

            if (aId.ModId == kNoMod)
                return;

            const auto cKnown = std::find(modIds.begin(), modIds.end(), aId.ModId);
            if (cKnown != modIds.end())
            {
                aId.ModId = static_cast<uint32_t>(cKnown - modIds.begin()) + 1;
                return;
            }

            const auto cMod = acFindMod(aId.ModId);
            if (!cMod)
            {
                aId = GameId(0, 0);
                return;
            }

            modIds.push_back(aId.ModId);
            mods.push_back(*cMod);
            aId.ModId = static_cast<uint32_t>(modIds.size());
        });

    // An item takes a few hundred bytes at most, unless it was enchanted with a lot of effects
    size_t capacity = 4096 + mods.size() * 512 + copy.Graves.size() * 512;
    for (const StashItem& item : copy.Items)
        capacity += 1024 + item.Item.EnchantData.Effects.size() * 64;

    Buffer buffer(capacity);
    Buffer::Writer writer(&buffer);

    Serialization::WriteVarInt(writer, NextId);
    Serialization::WriteVarInt(writer, mods.size());
    for (const Mod& mod : mods)
    {
        Serialization::WriteString(writer, mod.Filename);
        Serialization::WriteBool(writer, mod.IsLite);
    }

    Serialization::WriteVarInt(writer, copy.Items.size());
    for (const StashItem& item : copy.Items)
        item.Serialize(writer);

    Serialization::WriteVarInt(writer, copy.Graves.size());
    for (const Grave& grave : copy.Graves)
    {
        Serialization::WriteString(writer, grave.Owner);
        Serialization::WriteVarInt(writer, grave.Gold);
        grave.CellId.Serialize(writer);
        grave.WorldSpaceId.Serialize(writer);
        grave.Position.Serialize(writer);
    }

    const uint32_t cHeader[] = {kMagic, kVersion, Checksum(buffer.GetData(), writer.Size())};
    Vector<uint8_t> result(kHeaderSize + writer.Size());
    std::memcpy(result.data(), cHeader, kHeaderSize);
    std::memcpy(result.data() + kHeaderSize, buffer.GetData(), writer.Size());
    return result;
}

bool Campaign::Load(const uint8_t* apData, const size_t aSize, const TGetModId& acGetModId) noexcept
{
    if (aSize <= kHeaderSize)
        return false;

    uint32_t header[3]{};
    std::memcpy(header, apData, kHeaderSize);
    if (header[0] != kMagic || header[1] != kVersion || header[2] != Checksum(apData + kHeaderSize, aSize - kHeaderSize))
        return false;

    Buffer buffer(apData + kHeaderSize, aSize - kHeaderSize);
    Buffer::Reader reader(&buffer);

    Campaign loaded{};
    loaded.NextId = Serialization::ReadVarInt(reader) & 0xFFFFFFFF;

    Vector<uint32_t> modIds(Serialization::ReadVarInt(reader) & 0xFFFF);
    for (uint32_t& id : modIds)
    {
        Mod mod{};
        mod.Filename = Serialization::ReadString(reader);
        mod.IsLite = Serialization::ReadBool(reader);
        id = acGetModId(mod);
    }

    loaded.Items.resize(Serialization::ReadVarInt(reader) & 0xFFFF);
    for (StashItem& item : loaded.Items)
        item.Deserialize(reader);

    loaded.Graves.resize(Serialization::ReadVarInt(reader) & 0xFFFF);
    for (Grave& grave : loaded.Graves)
    {
        grave.Owner = Serialization::ReadString(reader);
        grave.Gold = Serialization::ReadVarInt(reader) & 0xFFFFFFFF;
        grave.CellId.Deserialize(reader);
        grave.WorldSpaceId.Deserialize(reader);
        grave.Position.Deserialize(reader);
    }

    ForEachGameId(
        loaded,
        [&](GameId& aId)
        {
            if (aId.ModId != kNoMod)
                aId = aId.ModId > 0 && aId.ModId <= modIds.size() ? GameId(modIds[aId.ModId - 1], aId.BaseId) : GameId(0, 0);
        });

    *this = std::move(loaded);
    return true;
}
