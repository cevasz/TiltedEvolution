#pragma once

#include "Message.h"
#include <Structs/QuestLog.h>

//! How far the player has come in the story: every stage reached of its quests. The party gets to know.
struct RequestStory final : ClientMessage
{
    static constexpr ClientOpcode Opcode = kRequestStory;

    RequestStory()
        : ClientMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const RequestStory& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && Stages == acRhs.Stages; }

    // One entry per stage
    QuestLog Stages{};
};
