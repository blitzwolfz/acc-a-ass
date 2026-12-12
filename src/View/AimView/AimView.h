#pragma once

#include "UI/Navigation/SubMenu.h"

namespace View::Aim
{
    void AimView();
    extern UI::Navigation::SubMenu AimMenu;

    void TargetsView();
    extern UI::Navigation::SubMenu TargetsMenu;

    void GameAssistsView();
    extern UI::Navigation::SubMenu GameAssistsMenu;
}
