#pragma once

#include "Message.h"

//! The player reached the gold they lost.
struct RequestGraveRecovery final : ClientMessage
{
    static constexpr ClientOpcode Opcode = kRequestGraveRecovery;

    RequestGraveRecovery()
        : ClientMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const RequestGraveRecovery& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode(); }
};
