#pragma once

#include "Message.h"

//! Something said, asked or played between two players who talk to each other. The UI gives the kinds their meaning.
struct RequestInteraction final : ClientMessage
{
    static constexpr ClientOpcode Opcode = kRequestInteraction;

    RequestInteraction()
        : ClientMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const RequestInteraction& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && TargetId == acRhs.TargetId && Kind == acRhs.Kind && Value == acRhs.Value; }

    uint32_t TargetId{};
    uint32_t Kind{};
    uint32_t Value{};
};
