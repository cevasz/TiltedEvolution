#pragma once

#include "Message.h"
#include <Structs/GameId.h>
#include <Structs/Vector3_NetQuantize.h>

//! Where the player lost their gold. Recovered is what they just got back.
struct NotifyGrave final : ServerMessage
{
    static constexpr ServerOpcode Opcode = kNotifyGrave;

    NotifyGrave()
        : ServerMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const NotifyGrave& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && Gold == acRhs.Gold && Recovered == acRhs.Recovered && CellId == acRhs.CellId && WorldSpaceId == acRhs.WorldSpaceId && Position == acRhs.Position; }

    int32_t Gold{};
    int32_t Recovered{};
    GameId CellId{};
    GameId WorldSpaceId{};
    Vector3_NetQuantize Position{};
};
