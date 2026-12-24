#include <Messages/RequestDowned.h>

void RequestDowned::SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept
{
    Serialization::WriteVarInt(aWriter, Seconds);
}

void RequestDowned::DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept
{
    ClientMessage::DeserializeRaw(aReader);

    Seconds = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
}
