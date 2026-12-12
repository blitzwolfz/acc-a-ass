#include "Common.hpp"

#include "UI/Navigation/Bindings.h"

#include "Utils/Keys/Keys.hpp"

namespace UI::Navigation::Bindings
{
    static constexpr int PadOff = 0;
    static constexpr int PadShoulderA = 1;
    static constexpr int PadShoulders = 2;
    static constexpr int PadShoulderY = 3;

    // pad buttons come from ImGui, filled from XInput by Keys::FeedImGui
    static Keys::Edge s_MenuKey;
    static Keys::Edge s_MouseKey;

    static bool ComboPressed(ImGuiKey first, ImGuiKey second)
    {
        return (ImGui::IsKeyDown(first) && ImGui::IsKeyPressed(second, false)) ||
            (ImGui::IsKeyDown(second) && ImGui::IsKeyPressed(first, false));
    }

    int PadOpenButtons(ImGuiKey buttons[2])
    {
        switch (g_PadOpen)
        {
        case PadShoulderA: buttons[0] = ImGuiKey_GamepadR1; buttons[1] = ImGuiKey_GamepadFaceDown; return 2;
        case PadShoulders: buttons[0] = ImGuiKey_GamepadL1; buttons[1] = ImGuiKey_GamepadR1; return 2;
        case PadShoulderY: buttons[0] = ImGuiKey_GamepadR1; buttons[1] = ImGuiKey_GamepadFaceUp; return 2;
        case PadOff:
        default: return 0;
        }
    }

    bool PadOpenPressed()
    {
        ImGuiKey buttons[2];
        return PadOpenButtons(buttons) == 2 && ComboPressed(buttons[0], buttons[1]);
    }

    bool MenuKeyPressed()
    {
        return s_MenuKey.Pressed(g_MenuKey);
    }

    bool MouseKeyPressed()
    {
        return s_MouseKey.Pressed(g_MouseKey);
    }

    bool BackPressed()
    {
        return ImGui::IsKeyPressed(ImGuiKey_Backspace, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false);
    }
}
