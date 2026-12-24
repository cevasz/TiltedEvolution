#pragma once

struct OverlayService;

/**
 * @brief Handles input handling for the UI.
 */
struct InputService
{
    InputService(OverlayService& aOverlay) noexcept;
    ~InputService() noexcept;

    static LRESULT WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

    // Gives the keyboard and mouse to the UI, or back to the game. Use this instead of DInputHook::SetEnabled.
    static void SetCaptured(bool aCaptured) noexcept;

    // Opens or closes the UI, along with its cursor and input. Call it from the main thread.
    static void SetUIActive(bool aActive) noexcept;

    TP_NOCOPYMOVE(InputService);
};
