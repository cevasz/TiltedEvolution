#include <Structs/StashItem.h>
#include <TiltedCore/Serialization.hpp>

using TiltedPhoques::Serialization;

bool StashItem::operator==(const StashItem& acRhs) const noexcept
{
    return Id == acRhs.Id && Name == acRhs.Name && Owner == acRhs.Owner && Item == acRhs.Item;
}

void StashItem::Serialize(TiltedPhoques::Buffer::Writer& aWriter) const noexcept
{
    Serialization::WriteVarInt(aWriter, Id);
    Serialization::WriteString(aWriter, Name);
    Serialization::WriteString(aWriter, Owner);
    Item.Serialize(aWriter);
}

void StashItem::Deserialize(TiltedPhoques::Buffer::Reader& aReader) noexcept
{
    Id = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
    Name = Serialization::ReadString(aReader);
    Owner = Serialization::ReadString(aReader);
    Item.Deserialize(aReader);
}
