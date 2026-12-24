#include <Messages/RequestStash.h>

void RequestStash::SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept
{
    Serialization::WriteBool(aWriter, IsDeposit);
    Serialization::WriteVarInt(aWriter, ItemId);
    Serialization::WriteVarInt(aWriter, Token);
    Item.Serialize(aWriter);
    Serialization::WriteString(aWriter, Name);
}

void RequestStash::DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept
{
    ClientMessage::DeserializeRaw(aReader);

    IsDeposit = Serialization::ReadBool(aReader);
    ItemId = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
    Token = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
    Item.Deserialize(aReader);
    Name = Serialization::ReadString(aReader);
}
