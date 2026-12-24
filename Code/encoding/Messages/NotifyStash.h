#pragma once

#include "Message.h"
#include <Structs/StashItem.h>

//! What the shared stash holds.
struct NotifyStash final : ServerMessage
{
    static constexpr ServerOpcode Opcode = kNotifyStash;

    NotifyStash()
        : ServerMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const NotifyStash& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && Items == acRhs.Items; }

    Vector<StashItem> Items{};
};
