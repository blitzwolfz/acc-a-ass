#include "Common.hpp"

#include "Functions/Hotkeys/Hotkeys.h"

#include "Functions/AimAssist/AimAssist.h"
#include "Functions/AimAssist/GameAssists.h"
#include "UI/Option/Option.h"
#include "UI/Render.h"
#include "Utils/Keys/Keys.hpp"
#include "Utils/Settings/Settings.h"

namespace Features::Hotkeys
{
    static Keys::Edge s_ToggleKey;
    static Keys::Edge s_CycleKey;
    static Keys::Edge s_AimHoldKey;

    void Tick()
    {
        // Polled even with the menu open, so a key held as it closes doesn't fire.
        const bool toggle = s_ToggleKey.Pressed(g_ToggleKey);
        const bool cycle = s_CycleKey.Pressed(g_CycleKey);
        const bool aimHold = s_AimHoldKey.Pressed(g_AimHoldKey);
        if (UI::IsOpen())
            return;

        if (toggle)
        {
            Aim::AimAssist::Enabled = !Aim::AimAssist::Enabled;
            Settings::Save();
            UI::Notification::Auto(Aim::AimAssist::Enabled ? "Aim Assist On" : "Aim Assist Off");
        }
        if (cycle)
            Aim::AimAssist::RequestCycleTarget();
        if (aimHold && Aim::GameAssists::g_AimHold)
        {
            Aim::GameAssists::ToggleAimHold();
            UI::Notification::Auto(Aim::GameAssists::IsAimHoldOn() ? "Aim Hold On" : "Aim Hold Off");
        }
    }
}
