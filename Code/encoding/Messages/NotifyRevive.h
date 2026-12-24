#pragma once

#include "Message.h"

//! Another player helped the receiver up.
struct NotifyRevive final : ServerMessage
{
    static constexpr ServerOpcode Opcode = kNotifyRevive;

    NotifyRevive()
        : ServerMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const NotifyRevive& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && PlayerId == acRhs.PlayerId; }

    uint32_t PlayerId{};
};
