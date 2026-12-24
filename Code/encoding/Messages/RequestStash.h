#pragma once

#include "Message.h"
#include <Structs/Inventory.h>

//! Opens the shared stash, or moves an item in or out of it.
struct RequestStash final : ClientMessage
{
    static constexpr ClientOpcode Opcode = kRequestStash;

    RequestStash()
        : ClientMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const RequestStash& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && IsDeposit == acRhs.IsDeposit && ItemId == acRhs.ItemId && Token == acRhs.Token && Item == acRhs.Item && Name == acRhs.Name; }

    bool IsDeposit{};
    uint32_t ItemId{};
    uint32_t Token{};
    Inventory::Entry Item{};
    String Name{};
};
