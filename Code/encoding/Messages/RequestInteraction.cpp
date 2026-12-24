#include <Messages/RequestInteraction.h>

void RequestInteraction::SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept
{
    Serialization::WriteVarInt(aWriter, TargetId);
    Serialization::WriteVarInt(aWriter, Kind);
    Serialization::WriteVarInt(aWriter, Value);
}

void RequestInteraction::DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept
{
    ClientMessage::DeserializeRaw(aReader);

    TargetId = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
    Kind = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
    Value = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
}
