#pragma once

#include <Structs/GameId.h>
#include <Structs/StashItem.h>
#include <Structs/Vector3_NetQuantize.h>

#include <functional>
#include <optional>

using TiltedPhoques::String;
using TiltedPhoques::Vector;

/**
 * @brief What a group of friends keeps between sessions: the shared stash, and the gold they lost where they died.
 *
 * Kept free of the server's services, so it can be tested on its own.
 */
struct Campaign
{
    // The whole list has to fit in one packet
    static constexpr size_t kMaxItems = 300;
    static constexpr size_t kMaxNameLength = 64;
    static constexpr size_t kMaxEffects = 8;

    struct Grave
    {
        bool operator==(const Grave& acRhs) const noexcept
        {
            return Owner == acRhs.Owner && Gold == acRhs.Gold && CellId == acRhs.CellId && WorldSpaceId == acRhs.WorldSpaceId && Position == acRhs.Position;
        }

        String Owner{};
        int32_t Gold{};
        GameId CellId{};
        GameId WorldSpaceId{};
        Vector3_NetQuantize Position{};
    };

    struct Mod
    {
        String Filename{};
        bool IsLite{};
    };

    // Returns whether the stash took the item
    bool Deposit(const Inventory::Entry& acItem, const String& acName, const String& acOwner) noexcept;
    // Takes up to that many of an item out, nothing if someone else took it first
    std::optional<Inventory::Entry> Withdraw(uint32_t aId, int32_t aCount) noexcept;

    // Dying again before getting the gold back loses the earlier gold for good
    void Bury(const Grave& acGrave) noexcept;
    [[nodiscard]] const Grave* FindGrave(const String& acOwner) const noexcept;
    int32_t Recover(const String& acOwner) noexcept;

    // The ids of mods depend on who joined first, so files refer to mods by name
    using TFindMod = std::function<std::optional<Mod>(uint32_t aModId)>;
    using TGetModId = std::function<uint32_t(const Mod& acMod)>;
    [[nodiscard]] Vector<uint8_t> Save(const TFindMod& acFindMod) const noexcept;
    // Leaves everything as it was and returns false when the data is damaged
    bool Load(const uint8_t* apData, size_t aSize, const TGetModId& acGetModId) noexcept;

    Vector<StashItem> Items{};
    Vector<Grave> Graves{};
    uint32_t NextId{1};
};
