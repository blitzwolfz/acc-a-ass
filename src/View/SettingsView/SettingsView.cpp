#include "Common.hpp"

#include "View/SettingsView/SettingsView.h"

#include "Functions/AimAssist/AimAssist.h"
#include "Functions/AimAssist/GameAssists.h"
#include "Functions/Hotkeys/Hotkeys.h"
#include "UI/Navigation/Bindings.h"
#include "UI/Option/Option.h"
#include "UI/Panels/Notification/Notification.h"
#include "UI/Render.h"
#include "UI/Style/Layout.h"
#include "UI/Style/Style.h"
#include "UI/Widgets/EasyTrainer/EtStyle.h"
#include "Utils/Settings/Settings.h"
#include "View/MainView/MainView.h"

#include <IconsFontAwesome6.h>

namespace View::Settings
{
    UI::Navigation::SubMenu HudMenu = { "HUD", &HudView, &Main::MainMenu };
    UI::Navigation::SubMenu HotkeysMenu = { "Hotkeys", &HotkeysView, &Main::MainMenu };
    UI::Navigation::SubMenu SettingsMenu = { "Settings", &SettingsView, &Main::MainMenu };
    UI::Navigation::SubMenu MenuLayoutMenu = { "Menu Layout", &MenuLayoutView, &SettingsMenu };
    UI::Navigation::SubMenu NotificationsMenu = { "Notifications", &NotificationsView, &SettingsMenu };

    void HudView()
    {
        UI::Options::Toggle("Lock Circle", Features::Aim::AimAssist::g_ShowFov,
            "Draw the circle targets are picked from while you aim. It fades while a target is locked.");
        UI::Options::Toggle("Target Marker", Features::Aim::AimAssist::g_DrawTarget, "Draw corner brackets and the distance on the locked target.");
        UI::Options::Toggle("Status Label", Features::Aim::AimAssist::g_ShowStatus,
            "A small label at the top of the screen: looking for a target, locked, or off.");
    }

    void HotkeysView()
    {
        UI::Options::KeyBind("Open Menu", UI::Navigation::Bindings::g_MenuKey,
            "Keyboard key that opens and closes this menu. Press Enter, then the new key. Del clears it, Esc keeps the old one.");
        UI::Options::Dropdown("Controller Open", UI::Navigation::Bindings::g_PadOpen, UI::Navigation::Bindings::g_PadOpenNames,
            UI::Navigation::Bindings::g_PadOpenTips, "Controller buttons that open and close this menu.");
        UI::Options::KeyBind("Use Mouse", UI::Navigation::Bindings::g_MouseKey,
            "Puts the cursor on the menu so you can click it. Press it again to turn the camera with the mouse.");
        UI::Options::KeyBind("Aim Assist On / Off", Features::Hotkeys::g_ToggleKey, "Turns aim assist on or off from anywhere in the game.");
        UI::Options::KeyBind("Next Target", Features::Hotkeys::g_CycleKey, "Moves the lock to the next target inside the circle.");
        if (Features::Aim::GameAssists::g_AimHold)
            UI::Options::KeyBind("Aim Hold On / Off", Features::Hotkeys::g_AimHoldKey, "Starts or stops aiming for you, so you don't have to hold the button.");

    }

    void SettingsView()
    {
        static std::vector<std::string> s_ThemeNames;
        if (s_ThemeNames.empty())
            for (int i = 0; i < Widgets::Et::PaletteCount(); ++i)
                s_ThemeNames.emplace_back(Widgets::Et::PaletteAt(i).name);
        UI::Style::g_Theme = std::clamp(UI::Style::g_Theme, 0, static_cast<int>(s_ThemeNames.size()) - 1);

        UI::Options::Dropdown("Theme", UI::Style::g_Theme, s_ThemeNames, {}, "Colors of the menu and HUD. In the list, the menu shows each theme as you move to it.",
            true);
        UI::Options::Slider("Text Size", &UI::Style::g_TextScale, 0.6f, 2.f, 0.1f,
            "Size of all the text: the HUD, the keys along the bottom and the menu. To change only the menu, use Menu Size in Menu Layout.", "%.1fx");

        float opacity = std::round(UI::Style::g_MenuOpacity * 100.f);
        if (UI::Options::Slider("Menu Opacity", &opacity, 30.f, 100.f, 5.f, "How solid the menu background is. Lower lets the game show through.",
                "%.0f%%", UI::Options::SliderShape::Ring))
            UI::Style::g_MenuOpacity = opacity / 100.f;
        UI::Options::Toggle("Control Guide", UI::g_ShowControlGuide,
            "The keys or buttons that drive the menu, along the bottom of the screen while it's open.");
        UI::Options::SubMenuButton("Menu Layout", MenuLayoutMenu, "How big the menu is, how many rows it shows and where it sits.");
        UI::Options::SubMenuButton("Notifications", NotificationsMenu, "How the notifications in the corner look and move.");

        UI::Options::Break();
        UI::Options::HoldButton("Reset Everything", "Hold to put every setting back to how the mod ships, hotkeys included.", [] {
            ::Settings::ResetToDefaults();
            UI::Notification::Auto("Everything is back to the defaults.");
        });
        UI::Options::Info("Settings File", "EasyAimAssist.ini", "Changes save by themselves a moment after you make them, and when the menu closes.");
    }

    void MenuLayoutView()
    {
        float size = std::round(UI::Style::g_MenuScale * 100.f);
        if (UI::Options::Slider("Menu Size", &size, UI::Style::MinMenuScale * 100.f, UI::Style::MaxMenuScale * 100.f, 5.f,
                "How big the menu is, text and all. With the mouse on the menu, drag its right edge or its corner.", "%.0f%%"))
            UI::Style::g_MenuScale = size / 100.f;

        bool fit = UI::Style::g_MenuRows == 0;
        if (UI::Options::Toggle("Fit Each Page", fit,
                "The menu is as tall as the page it shows. Off: it stays the same height on every page and longer pages scroll. "
                "Dragging the bottom edge turns this off; double-click the corner to turn it back on."))
            UI::Style::g_MenuRows = fit ? 0 : UI::Style::MaxVisibleRows;
        if (!fit)
        {
            float rows = static_cast<float>(UI::Style::g_MenuRows);
            if (UI::Options::Slider("Rows Shown", &rows, static_cast<float>(UI::Style::MinMenuRows), static_cast<float>(UI::Style::MaxMenuRows), 1.f,
                    "How many options show before the page scrolls. With the mouse on the menu, drag its bottom edge.", "%.0f"))
                UI::Style::g_MenuRows = static_cast<int>(rows);
        }

        UI::Options::Toggle("Lock In Place", UI::Style::g_LockMenu,
            "Stops the mouse from moving or resizing the menu, so it can't be dragged by accident.", UI::Options::ToggleShape::Light);
        UI::Options::Button("Reset Size And Spot", "Put the menu back in the top left, at 100%, fitting each page.", [] {
            UI::Style::ResetMenuPlacement();
            ::Settings::MarkDirty();
        });
    }

    void NotificationsView()
    {
        auto& style = UI::Panels::g_NotificationStyle;

        UI::Options::Button("Show Test Notification", "Show a sample notification with the current settings.", [] {
            UI::Notification::Auto("This is how notifications will look with the current settings.", 4.f);
        });

        UI::Options::Break("Layout");
        UI::Options::Slider("Padding X", &style.PaddingX, 0.f, 30.f, 1.f, "Adjust the space left and right of the text.", "%.0f px");
        UI::Options::Slider("Padding Y", &style.PaddingY, 0.f, 30.f, 1.f, "Adjust the space above and below the text.", "%.0f px");
        UI::Options::Slider("Rounding", &style.Rounding, 0.f, 20.f, 1.f, "Adjust how round the corners are.", "%.0f px",
            UI::Options::SliderShape::Ring);
        UI::Options::Slider("Gap From Edge", &style.GapFromEdge, 0.f, 40.f, 1.f, "Adjust the distance from the edge of the screen.", "%.0f px");
        UI::Options::Slider("Gap Between", &style.GapBetween, 0.f, 20.f, 1.f, "Adjust the gap between stacked notifications.", "%.0f px");
        UI::Options::Slider("Progress Bar Height", &style.ProgressBarHeight, 1.f, 8.f, 0.5f,
            "Adjust the height of the bar that counts down how long a notification stays.", "%.1f px");
        UI::Options::Slider("Border Alpha", &style.BorderAlpha, 0.f, 255.f, 1.f, "Adjust how visible the outline is.", "%.0f",
            UI::Options::SliderShape::Ring);

        UI::Options::Break("Animation");
        UI::Options::Slider("Fade Speed", &style.FadeSpeed, 1.f, 40.f, 0.5f, "Control how quickly notifications fade and slide in and out.", "%.1f");
        UI::Options::Slider("Typewriter Speed", &style.TypewriterSpeed, 5.f, 120.f, 1.f, "Control how many characters appear each second.", "%.0f");

        UI::Options::Break("Reset");
        UI::Options::Button("Reset This Page", "Put every notification setting on this page back to its default.", [] {
            UI::Panels::ResetNotificationStyle();
            ::Settings::MarkDirty();
        });
    }
}
