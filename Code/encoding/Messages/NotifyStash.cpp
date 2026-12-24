#include <Messages/NotifyStash.h>

void NotifyStash::SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept
{
    Serialization::WriteVarInt(aWriter, Items.size());
    for (const StashItem& item : Items)
        item.Serialize(aWriter);
}

void NotifyStash::DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept
{
    ServerMessage::DeserializeRaw(aReader);

    const auto cCount = Serialization::ReadVarInt(aReader) & 0xFFFF;
    Items.resize(cCount);
    for (StashItem& item : Items)
        item.Deserialize(aReader);
}
