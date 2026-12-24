#include <TiltedOnlinePCH.h>

#include <Events/PapyrusFunctionRegisterEvent.h>

#include <Services/PapyrusService.h>

namespace
{
// The game ignores case and keeps whichever spelling it came across first
String GetKey(const String& acNamespace, const String& acFunction) noexcept
{
    String key = acNamespace + "::" + acFunction;
    std::transform(key.begin(), key.end(), key.begin(), [](const unsigned char aChar) { return static_cast<char>(std::tolower(aChar)); });
    return key;
}
} // namespace

PapyrusService::PapyrusService(entt::dispatcher& aDispatcher) noexcept
{
    m_papyrusFunctionRegisterConnection = aDispatcher.sink<PapyrusFunctionRegisterEvent>().connect<&PapyrusService::HandlePapyrusFunctionEvent>(this);
}

const void* PapyrusService::Get(const String& acNamespace, const String& acFunction) const noexcept
{
    const auto itor = m_functions.find(GetKey(acNamespace, acFunction));
    if (itor != std::end(m_functions))
        return itor->second;

    spdlog::error("Papyrus function {}::{} not found", acNamespace.c_str(), acFunction.c_str());
    return nullptr;
}

void PapyrusService::HandlePapyrusFunctionEvent(const PapyrusFunctionRegisterEvent& acEvent) noexcept
{
    m_functions[GetKey(acEvent.Namespace, acEvent.Name)] = acEvent.Function;
}
