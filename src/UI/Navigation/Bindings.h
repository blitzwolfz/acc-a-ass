#pragma once

#include <imgui.h>

namespace UI::Navigation::Bindings
{
    inline int g_MenuKey = ImGuiKey_F8; // ImGuiKeyChord, 0 = none
    inline int g_MouseKey = ImGuiKey_X; // ImGuiKeyChord, 0 = none
    inline int g_PadOpen = 1;

    inline std::vector<std::string> g_PadOpenNames = { "Off", "RB + A", "LB + RB", "RB + Y" };
    inline std::vector<std::string> g_PadOpenTips = {
        "No controller combo. Only the keyboard key opens the menu.",
        "Hold RB and press A.",
        "Press LB and RB together.",
        "Hold RB and press Y."
    };

    // render thread, once per frame each (key edges are tracked between calls)
    bool MenuKeyPressed();
    bool MouseKeyPressed();
    bool PadOpenPressed();
    bool BackPressed();

    int PadOpenButtons(ImGuiKey buttons[2]);
}
