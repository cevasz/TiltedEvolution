#include <Messages/NotifyStashTransfer.h>

void NotifyStashTransfer::SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept
{
    Serialization::WriteVarInt(aWriter, Token);
    Serialization::WriteBool(aWriter, IsAccepted);
    Item.Serialize(aWriter);
}

void NotifyStashTransfer::DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept
{
    ServerMessage::DeserializeRaw(aReader);

    Token = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
    IsAccepted = Serialization::ReadBool(aReader);
    Item.Deserialize(aReader);
}
