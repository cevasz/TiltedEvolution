#pragma once

#include "Message.h"
#include <Structs/ReviveState.h>

//! Helps a downed player up. They get to see who is at it, so this is also sent when it starts and stops.
//! They answer with the same message when they take the hand.
struct RequestRevive final : ClientMessage
{
    static constexpr ClientOpcode Opcode = kRequestRevive;

    RequestRevive()
        : ClientMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const RequestRevive& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && PlayerId == acRhs.PlayerId && State == acRhs.State; }

    uint32_t PlayerId{};
    ReviveState State{};
};
