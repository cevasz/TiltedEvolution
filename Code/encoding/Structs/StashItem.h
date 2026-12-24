#pragma once

#include <Structs/Inventory.h>

using TiltedPhoques::Buffer;
using TiltedPhoques::String;

//! An item in the stash the players share.
struct StashItem
{
    bool operator==(const StashItem& acRhs) const noexcept;
    bool operator!=(const StashItem& acRhs) const noexcept { return !this->operator==(acRhs); }

    void Serialize(TiltedPhoques::Buffer::Writer& aWriter) const noexcept;
    void Deserialize(TiltedPhoques::Buffer::Reader& aReader) noexcept;

    uint32_t Id{};
    // As the player who left it saw it, so it can be shown even without the mod it comes from
    String Name{};
    String Owner{};
    Inventory::Entry Item{};
};
