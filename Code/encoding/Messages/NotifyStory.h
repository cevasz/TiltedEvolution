#pragma once

#include "Message.h"
#include <Structs/QuestLog.h>

//! How far another party member has come in the story, see RequestStory.
struct NotifyStory final : ServerMessage
{
    static constexpr ServerOpcode Opcode = kNotifyStory;

    NotifyStory()
        : ServerMessage(Opcode)
    {
    }

    void SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept override;
    void DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept override;

    bool operator==(const NotifyStory& acRhs) const noexcept { return GetOpcode() == acRhs.GetOpcode() && PlayerId == acRhs.PlayerId && Stages == acRhs.Stages; }

    uint32_t PlayerId{};
    // One entry per stage
    QuestLog Stages{};
};
