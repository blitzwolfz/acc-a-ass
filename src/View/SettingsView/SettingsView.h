#pragma once

#include "UI/Navigation/SubMenu.h"

namespace View::Settings
{
    void HudView();
    extern UI::Navigation::SubMenu HudMenu;

    void HotkeysView();
    extern UI::Navigation::SubMenu HotkeysMenu;

    void SettingsView();
    extern UI::Navigation::SubMenu SettingsMenu;

    void MenuLayoutView();
    extern UI::Navigation::SubMenu MenuLayoutMenu;

    void NotificationsView();
    extern UI::Navigation::SubMenu NotificationsMenu;
}
