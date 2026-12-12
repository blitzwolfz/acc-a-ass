#include "Common.hpp"

#include "View/MainView/MainView.h"

#include "Functions/AimAssist/AimAssist.h"
#include "UI/Option/Option.h"
#include "View/AimView/AimView.h"
#include "View/SettingsView/SettingsView.h"

using namespace Features::Aim;

namespace View::Main
{
    UI::Navigation::SubMenu MainMenu = { "Easy Aim Assist", &View };

    void View()
    {
        UI::Options::Toggle("Aim Assist", AimAssist::Enabled,
            "Master switch. While you aim, the camera locks onto the best enemy inside the circle and keeps following them.",
            UI::Options::ToggleShape::Switch);

        UI::Options::SubMenuButton("Aim", Aim::AimMenu, "When the lock turns on, how it picks a target, and how fast and where it aims.");
        UI::Options::SubMenuButton("Targets", Aim::TargetsMenu, "Who can be locked onto: people, animals, enemies only.");
        UI::Options::SubMenuButton("Game Assists", Aim::GameAssistsMenu, "The game's own lock-on setting, and a hotkey that keeps you aiming.");
        UI::Options::SubMenuButton("HUD", Settings::HudMenu, "What's drawn on screen: the lock circle, the target marker and the status label.");
        UI::Options::SubMenuButton("Hotkeys", Settings::HotkeysMenu, "Keys for the menu, turning aim assist on and off, and switching targets.");
        UI::Options::SubMenuButton("Settings", Settings::SettingsMenu, "Theme, text size, menu opacity, and putting everything back to default.");
    }
}
