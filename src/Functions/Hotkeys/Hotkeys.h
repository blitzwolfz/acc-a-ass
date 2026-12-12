#pragma once

#include <imgui.h>

namespace Features::Hotkeys
{
    inline int g_ToggleKey = ImGuiKey_F9; // ImGuiKeyChord, 0 = none
    inline int g_CycleKey = ImGuiKey_None;
    inline int g_AimHoldKey = ImGuiKey_None;

    void Tick();
}
