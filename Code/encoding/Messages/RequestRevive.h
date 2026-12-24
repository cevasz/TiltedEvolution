#pragma once

#include "Message.h"

//! Helps a downed player up.
struct RequestRevive final : ClientMessage
{
    static constexpr ClientOpcode Opcode = kRequestRevive;

    RequestRevive()
        : ClientMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const RequestRevive& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && PlayerId == acRhs.PlayerId; }

    uint32_t PlayerId{};
};
