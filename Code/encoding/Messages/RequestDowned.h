#pragma once

#include "Message.h"

//! The player went down and can be revived for a while, or got up again.
struct RequestDowned final : ClientMessage
{
    static constexpr ClientOpcode Opcode = kRequestDowned;

    RequestDowned()
        : ClientMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const RequestDowned& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && Seconds == acRhs.Seconds; }

    uint32_t Seconds{};
};
