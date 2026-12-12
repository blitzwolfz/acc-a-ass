#pragma once

namespace UI
{
    inline bool g_OverlayEnabled = true; // [Overlay] Enable, read at startup only

    bool Initialize(HWND window);
    void Render();
    void Shutdown();

    inline bool g_MouseMode = false;      // [Hotkeys] MouseMode
    inline bool g_ShowControlGuide = true; // [Overlay] ControlGuide

    // safe from any thread
    bool IsOpen();
    bool ShouldBlockGameInput();
    bool IsMouseModeActive();
    bool IsCapturingKey();
    bool IsControllerConnected();
    int MouseCursorStyle();
}
