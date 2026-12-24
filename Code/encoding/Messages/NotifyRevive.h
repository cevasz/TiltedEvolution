#pragma once

#include "Message.h"
#include <Structs/ReviveState.h>

//! Another player is helping the receiver up, stopped doing so, or is done.
struct NotifyRevive final : ServerMessage
{
    static constexpr ServerOpcode Opcode = kNotifyRevive;

    NotifyRevive()
        : ServerMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const NotifyRevive& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && PlayerId == acRhs.PlayerId && State == acRhs.State; }

    uint32_t PlayerId{};
    ReviveState State{};
};
