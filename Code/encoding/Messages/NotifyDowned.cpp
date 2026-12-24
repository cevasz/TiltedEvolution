#include <Messages/NotifyDowned.h>

void NotifyDowned::SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept
{
    Serialization::WriteVarInt(aWriter, PlayerId);
    Serialization::WriteVarInt(aWriter, Seconds);
}

void NotifyDowned::DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept
{
    ServerMessage::DeserializeRaw(aReader);

    PlayerId = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
    Seconds = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
}
