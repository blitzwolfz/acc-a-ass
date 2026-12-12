#pragma once

#include <windows.h>

namespace Kit::Panel
{
    void Initialize(HWND window);
    void Shutdown();

    void Draw();
    bool HandleKey(WPARAM key);
}
