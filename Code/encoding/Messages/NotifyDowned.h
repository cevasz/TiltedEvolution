#pragma once

#include "Message.h"

//! A player went down, or got up again when there are no seconds left.
struct NotifyDowned final : ServerMessage
{
    static constexpr ServerOpcode Opcode = kNotifyDowned;

    NotifyDowned()
        : ServerMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const NotifyDowned& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && PlayerId == acRhs.PlayerId && Seconds == acRhs.Seconds; }

    uint32_t PlayerId{};
    uint32_t Seconds{};
};
