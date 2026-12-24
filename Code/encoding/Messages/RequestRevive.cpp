#include <Messages/RequestRevive.h>

void RequestRevive::SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept
{
    Serialization::WriteVarInt(aWriter, PlayerId);
    Serialization::WriteVarInt(aWriter, static_cast<uint32_t>(State));
}

void RequestRevive::DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept
{
    ClientMessage::DeserializeRaw(aReader);

    PlayerId = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
    State = static_cast<ReviveState>(Serialization::ReadVarInt(aReader) & 0xFF);
}
