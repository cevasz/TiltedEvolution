
#include <BSGraphics/BSGraphicsRenderer.h>
#include <DInputHook.hpp>

#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>

struct BSWin32KeyboardDevice
{
    uint8_t pad0[0x70];
    IDirectInputDevice8A* pDirectInput;
};
static_assert(offsetof(BSWin32KeyboardDevice, pDirectInput) == 0x70);

struct BSWin32MouseDevice
{
    uint8_t pad0[0x78];
    IDirectInputDevice8A* pDirectInput;
};
static_assert(offsetof(BSWin32MouseDevice, pDirectInput) == 0x78);

struct BSInputDeviceManager
{
    // Not through DInputHook: it doesn't know the devices that another overlay wraps, as the one of Epic does
    void ReleaseDevices() const noexcept
    {
        if (pKeyboard && pKeyboard->pDirectInput)
            pKeyboard->pDirectInput->Unacquire();
        if (pMouse && pMouse->pDirectInput)
            pMouse->pDirectInput->Unacquire();
    }

    uint8_t pad0[0x60];
    BSWin32KeyboardDevice* pKeyboard;
    BSWin32MouseDevice* pMouse;
};
static_assert(offsetof(BSInputDeviceManager, pKeyboard) == 0x60);

void (*BSInputDeviceManager_PollInputDevices)(BSInputDeviceManager*, float) = nullptr;

void Hook_BSInputDeviceManager_PollInputDevices(BSInputDeviceManager* inputDeviceMgr, float afDelta)
{
    static bool s_wasForeground = true;
    const bool cIsForeground = BSGraphics::GetMainWindow()->IsForeground();

    // DirectInput goes on collecting what is typed in other windows, and the game would act on it when it's back.
    // Letting go of the devices drops that, on the way back too in case they were acquired meanwhile. The game acquires them again.
    if (s_wasForeground != cIsForeground && !TiltedPhoques::DInputHook::Get().IsEnabled())
        inputDeviceMgr->ReleaseDevices();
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
