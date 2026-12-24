#pragma once

#include "Message.h"

//! Another party member did something from RequestInteraction. Everyone gets to see it, not only whom it is meant for.
struct NotifyInteraction final : ServerMessage
{
    static constexpr ServerOpcode Opcode = kNotifyInteraction;

    NotifyInteraction()
        : ServerMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const NotifyInteraction& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && PlayerId == acRhs.PlayerId && TargetId == acRhs.TargetId && Kind == acRhs.Kind && Value == acRhs.Value; }

    uint32_t PlayerId{};
    uint32_t TargetId{};
    uint32_t Kind{};
    uint32_t Value{};
};
