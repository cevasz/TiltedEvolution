#pragma once

#include "Message.h"
#include <Structs/GameId.h>
#include <Structs/Vector3_NetQuantize.h>

struct PlayerRespawnRequest final : ClientMessage
{
    static constexpr ClientOpcode Opcode = kPlayerRespawnRequest;

    PlayerRespawnRequest()
        : ClientMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const PlayerRespawnRequest& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && CellId == acRhs.CellId && WorldSpaceId == acRhs.WorldSpaceId && Position == acRhs.Position; }

    // Where the player died
    GameId CellId{};
    GameId WorldSpaceId{};
    Vector3_NetQuantize Position{};
};
