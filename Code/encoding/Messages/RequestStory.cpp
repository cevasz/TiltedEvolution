#include <Messages/RequestStory.h>

void RequestStory::SerializeRaw(TiltedPhoques::Buffer::Writer& aWriter) const noexcept
{
    Stages.Serialize(aWriter);
}

void RequestStory::DeserializeRaw(TiltedPhoques::Buffer::Reader& aReader) noexcept
{
    ClientMessage::DeserializeRaw(aReader);

    Stages.Deserialize(aReader);
}
