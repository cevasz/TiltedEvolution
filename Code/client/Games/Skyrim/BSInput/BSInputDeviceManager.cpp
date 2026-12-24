
#include <BSGraphics/BSGraphicsRenderer.h>
#include <DInputHook.hpp>

struct BSInputDeviceManager;

void (*BSInputDeviceManager_PollInputDevices)(BSInputDeviceManager*, float) = nullptr;

void Hook_BSInputDeviceManager_PollInputDevices(BSInputDeviceManager* inputDeviceMgr, float afDelta)
{
    static bool s_wasForeground = true;
    const bool cIsForeground = BSGraphics::GetMainWindow()->IsForeground();

    // DirectInput goes on collecting what is typed in other windows, and the game would act on it when it's back.
    // Letting go of the devices drops that, on the way back too in case they were acquired meanwhile. The game acquires them again.
    if (s_wasForeground != cIsForeground && !TiltedPhoques::DInputHook::Get().IsEnabled())
        TiltedPhoques::DInputHook::Get().Unacquire();
    s_wasForeground = cIsForeground;

    if (!cIsForeground)
        return;

    BSInputDeviceManager_PollInputDevices(inputDeviceMgr, afDelta);
}

static TiltedPhoques::Initializer s_initInputDeviceManager(
    []()
    {
        const VersionDbPtr<void> pollInputDevices(68617);

        BSInputDeviceManager_PollInputDevices = static_cast<decltype(BSInputDeviceManager_PollInputDevices)>(pollInputDevices.GetPtr());

        TP_HOOK_IMMEDIATE(&BSInputDeviceManager_PollInputDevices, &Hook_BSInputDeviceManager_PollInputDevices);
    });
