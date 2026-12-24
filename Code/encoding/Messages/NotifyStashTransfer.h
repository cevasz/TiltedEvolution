#pragma once

#include "Message.h"
#include <Structs/Inventory.h>

//! Answers a RequestStash that moves an item. Item goes to the player, its count is 0 when nothing does.
struct NotifyStashTransfer final : ServerMessage
{
    static constexpr ServerOpcode Opcode = kNotifyStashTransfer;

    NotifyStashTransfer()
        : ServerMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const NotifyStashTransfer& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && Token == acRhs.Token && IsAccepted == acRhs.IsAccepted && Item == acRhs.Item; }

    uint32_t Token{};
    bool IsAccepted{};
    Inventory::Entry Item{};
};
