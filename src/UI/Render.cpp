#include "Common.hpp"

#include "UI/Render.h"

#include "UI/Hud/Hud.h"
#include "UI/Initialization.h"
#include "UI/Navigation/Bindings.h"
#include "UI/Navigation/SubMenu.h"
#include "UI/Option/Option.h"
#include "UI/Panels/ControlGuide/ControlGuide.h"
#include "UI/Panels/Footer/Footer.h"
#include "UI/Panels/Header/Header.h"
#include "UI/Panels/Notification/Notification.h"
#include "UI/Panels/Resize/Resize.h"
#include "UI/Panels/SubMenuBar/SubMenuBar.h"
#include "UI/Panels/Tip/Tip.h"
#include "UI/Style/Layout.h"
#include "UI/Style/Style.h"
#include "UI/Widgets/EasyTrainer/EtMenu.h"
#include "UI/Widgets/EasyTrainer/EtStyle.h"
#include "Utils/Logger/Logger.hpp"
#include "Utils/Settings/Settings.h"
#include "View/MainView/MainView.h"

#include <imgui_internal.h>

namespace Et = Widgets::Et;

namespace UI
{
    static constexpr ULONGLONG BlockInputAfterCloseMs = 300;
    static constexpr float TransitionSlide = 6.f; // pixels

    static std::atomic_bool s_Open = false;
    static std::atomic_bool s_Capturing = false;
    static std::atomic_bool s_Controller = false;
    static std::atomic_int s_CursorStyle = 0;

    static constexpr int CursorArrow = 0;      // SET_MOUSE_CURSOR_STYLE sprites
    static constexpr int CursorOpenHand = 9;
    static constexpr int CursorGrabHand = 10;
    static std::atomic<ULONGLONG> s_BlockInputUntil = 0;

    static void SetOpen(bool open, const char* how)
    {
        if (open == s_Open)
            return;
        s_Open = open;
        Log::Info("Menu {} ({})", open ? "opened" : "closed", how);
        if (open)
        {
            if (Navigation::g_SubMenu.Stack.empty())
                Navigation::OpenSubMenu(View::Main::MainMenu);

            // the A in RB + A must not also press the selected option
            Et::SuppressActivateUntilRelease();
            Et::SetInputDevice(std::strcmp(how, "controller") == 0 ? Et::InputDevice::Gamepad : Et::InputDevice::Keyboard);
            Style::Layout.ListHeight = 0.f;
        }
        else
        {
            Et::CloseDropdown();
            Panels::CancelResize();
            s_BlockInputUntil = GetTickCount64() + BlockInputAfterCloseMs;
            Settings::Save();
        }
    }

    static void HandleMenuKeys()
    {
        // a waiting KeyBind owns every key (F8 may be the key being bound)
        const bool capturing = s_Open && Et::IsCapturing();
        const bool key = Navigation::Bindings::MenuKeyPressed();
        const bool pad = Navigation::Bindings::PadOpenPressed();
        const bool back = Navigation::Bindings::BackPressed();
        const bool mouse = Navigation::Bindings::MouseKeyPressed();
        if (capturing)
            return;

        if (key || pad)
            SetOpen(!s_Open, key ? "keyboard" : "controller");
        else if (s_Open && back && !Et::IsDropdownOpen())
        {
            if (Navigation::IsRoot())
                SetOpen(false, "Back");
            else
                Navigation::CloseSubMenu();
        }
        else if (s_Open && mouse)
        {
            g_MouseMode = !g_MouseMode;
            Et::SetInputDevice(g_MouseMode ? Et::InputDevice::Mouse : Et::InputDevice::Keyboard);
            Settings::MarkDirty();
            Log::Info("Mouse mode {}", g_MouseMode ? "on" : "off");
        }
    }

    static std::vector<ImGuiKey> ChordKeys(int chord)
    {
        std::vector<ImGuiKey> keys;
        if (chord & ImGuiMod_Ctrl)
            keys.push_back(ImGuiKey_LeftCtrl);
        if (chord & ImGuiMod_Shift)
            keys.push_back(ImGuiKey_LeftShift);
        if (chord & ImGuiMod_Alt)
            keys.push_back(ImGuiKey_LeftAlt);
        const ImGuiKey key = static_cast<ImGuiKey>(chord & ~ImGuiMod_Mask_);
        if (key != ImGuiKey_None)
            keys.push_back(key);
        return keys;
    }

    static std::vector<Panels::ControlHint> ControlHints()
    {
        using Panels::ControlHint;
        std::vector<ControlHint> hints;
        if (Et::IsCapturing())
        {
            hints.push_back({ "Press the new key" });
            hints.push_back({ "Clear", { ImGuiKey_Delete }, {} });
            hints.push_back({ "Keep the old one", { ImGuiKey_Escape }, { ImGuiKey_GamepadFaceRight } });
            return hints;
        }
        if (Et::IsDropdownOpen())
        {
            hints.push_back({ "Move", { ImGuiKey_UpArrow, ImGuiKey_DownArrow }, { ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadDpadDown } });
            hints.push_back({ "Pick", { ImGuiKey_Enter }, { ImGuiKey_GamepadFaceDown }, false, true });
            hints.push_back({ "Close The List", { ImGuiKey_Backspace }, { ImGuiKey_GamepadFaceRight } });
            return hints;
        }

        ImGuiKey padOpen[2];
        const int padOpenCount = Navigation::Bindings::PadOpenButtons(padOpen);

        hints.push_back({ "Move", { ImGuiKey_UpArrow, ImGuiKey_DownArrow }, { ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadDpadDown } });
        hints.push_back({ "Change", { ImGuiKey_LeftArrow, ImGuiKey_RightArrow }, { ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadDpadRight } });
        hints.push_back({ "Select", { ImGuiKey_Enter }, { ImGuiKey_GamepadFaceDown }, false, true });
        if (Navigation::IsRoot())
        {
            hints.push_back({ "Close", { ImGuiKey_Backspace }, { ImGuiKey_GamepadFaceRight } });
        }
        else
        {
            hints.push_back({ "Back", { ImGuiKey_Backspace }, { ImGuiKey_GamepadFaceRight } });
            hints.push_back({ "Close", ChordKeys(Navigation::Bindings::g_MenuKey), std::vector<ImGuiKey>(padOpen, padOpen + padOpenCount), true });
        }
        if (Navigation::Bindings::g_MouseKey)
            hints.push_back({ g_MouseMode ? "Mouse Off" : "Use Mouse", ChordKeys(Navigation::Bindings::g_MouseKey), {}, true });

        if (g_MouseMode && !Style::g_LockMenu && Et::LastInputDevice() == Et::InputDevice::Mouse)
        {
            hints.push_back({ "Drag the title to move" });
            hints.push_back({ "Drag the edges to resize" });
        }
        return hints;
    }

    static void RenderMenu()
    {
        const Navigation::SubMenu* menu = Navigation::GetCurrentSubMenu();
        if (!menu)
            return;

        Panels::UpdateSubMenuBar();
        Style::UpdateLayout(Et::LastListInfo().rows);
        const Style::LayoutConfig& layout = Style::Layout;
        const Et::Palette& colors = Et::Colors();
        const ImVec2 min = { layout.X, layout.Y };
        const ImVec2 max = { min.x + layout.Width, min.y + layout.Height };

        if (Panels::UpdateResize(min, max))
            Et::SetNextListMouseBlocked();

        ImGui::SetNextWindowPos(min);
        ImGui::SetNextWindowSize({ layout.Width, layout.Height });
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0.f, 0.f });
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, { 1.f, 1.f });
        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollWithMouse;
        if (ImGui::Begin("##EasyAimAssist", nullptr, flags))
        {
            ImDrawList* draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(min, max, Et::ScaleAlpha(colors.background, Style::g_MenuOpacity), layout.Rounding);

            Panels::DrawHeader();
            Panels::DrawSubMenuBar();

            const Navigation::SubMenuTransition transition = Navigation::GetSubMenuTransition();
            if (transition.Active)
            {
                const float remaining = 1.f - std::clamp(transition.Progress, 0.f, 1.f);
                const float eased = 1.f - remaining * remaining * remaining;
                Et::SetNextListFade(eased, std::round((1.f - eased) * Et::S(TransitionSlide)));
            }
            ImGui::SetCursorScreenPos({ min.x, min.y + layout.HeaderHeight + layout.SubMenuBarHeight });
            ImGui::SetNextWindowFocus();
            Et::BeginList(menu->GetId().c_str(), { layout.Width, layout.ListHeight }, Et::ListFlags_NoBackground);
            Navigation::DrawCurrentSubMenu();
            Et::EndList();

            Panels::DrawFooter();
            draw->AddRect(min, max, Et::ScaleAlpha(colors.border, 0.8f), layout.Rounding, layout.BorderSize);
            Panels::DrawResize(draw, min, max);
        }
        ImGui::End();
        ImGui::PopStyleVar(3);

        Panels::DrawTip();
        Et::DrawDropdown(min, max);
    }

    bool Initialize(HWND window)
    {
        if (!Initialization::Initialize(window))
            return false;

        std::string howToOpen;
        if (Navigation::Bindings::g_MenuKey)
            howToOpen = ImGui::GetKeyChordName(Navigation::Bindings::g_MenuKey);
        if (Navigation::Bindings::g_PadOpen > 0)
            howToOpen += (howToOpen.empty() ? "" : " or ") + Navigation::Bindings::g_PadOpenNames[Navigation::Bindings::g_PadOpen];
        Notification::Auto(EASY_AIM_NAME " " EASY_AIM_VERSION " is running. " +
            (howToOpen.empty() ? std::string("Set a menu key in EasyAimAssist.ini.") : howToOpen + " opens the menu."), 6.f);
        return true;
    }

    void Render()
    {
        Style::Apply();
        {
            Style::MenuFont menuFont;
            Style::UpdatePlacement();
        }
        HandleMenuKeys();

        const bool open = s_Open;
        ImGuiIO& io = ImGui::GetIO();
        s_Capturing = open && Et::IsCapturing();
        s_Controller = (io.BackendFlags & ImGuiBackendFlags_HasGamepad) != 0;

        // ImGui applies NoMouse from the next frame
        if (open && g_MouseMode)
            io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
        else
            io.ConfigFlags |= ImGuiConfigFlags_NoMouse;

        Hud::Draw(open);
        if (open)
        {
            Style::MenuFont menuFont;
            RenderMenu();
        }
        if (open && g_MouseMode && Panels::CurrentResizeDrag() != Panels::ResizeDrag::None)
            s_CursorStyle = CursorGrabHand;
        else if (open && g_MouseMode && Panels::HoveredResizeHandle() != Panels::ResizeDrag::None)
            s_CursorStyle = CursorOpenHand;
        else
            s_CursorStyle = CursorArrow;

        Panels::DrawControlGuide("Menu", open ? ControlHints() : std::vector<Panels::ControlHint>{}, open && g_ShowControlGuide);

        Settings::SaveIfDirty();
        {
            Style::MenuFont menuFont;
            Panels::DrawNotifications();
        }
    }

    void Shutdown()
    {
        Initialization::Shutdown();
    }

    bool IsOpen()
    {
        return s_Open;
    }

    bool ShouldBlockGameInput()
    {
        return s_Open || GetTickCount64() < s_BlockInputUntil;
    }

    bool IsMouseModeActive()
    {
        return s_Open && g_MouseMode;
    }

    bool IsCapturingKey()
    {
        return s_Capturing;
    }

    bool IsControllerConnected()
    {
        return s_Controller;
    }

    int MouseCursorStyle()
    {
        return s_CursorStyle;
    }
}
