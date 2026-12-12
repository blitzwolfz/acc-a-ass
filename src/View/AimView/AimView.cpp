#include "Common.hpp"

#include "View/AimView/AimView.h"

#include "Functions/AimAssist/AimAssist.h"
#include "Functions/AimAssist/GameAssists.h"
#include "UI/Option/Option.h"
#include "View/MainView/MainView.h"

using namespace Features::Aim;

namespace View::Aim
{
    UI::Navigation::SubMenu AimMenu = { "Aim", &AimView, &Main::MainMenu };
    UI::Navigation::SubMenu TargetsMenu = { "Targets", &TargetsView, &Main::MainMenu };
    UI::Navigation::SubMenu GameAssistsMenu = { "Game Assists", &GameAssistsView, &Main::MainMenu };

    void AimView()
    {
        UI::Options::Dropdown("Turn On", AimAssist::g_Activation, AimAssist::g_ActivationNames, AimAssist::g_ActivationTips,
            "When the assist is allowed to move your camera.");
        UI::Options::Toggle("Sticky Lock", AimAssist::g_StickyLock,
            "Stay on the locked target until it goes down, gets out of range or out of sight, instead of jumping to whoever is closest.");
        UI::Options::Toggle("Auto Switch", AimAssist::g_AutoSwitch,
            "When the locked target goes down, move to the next one by itself. Off: let go, and aim again to pick a new one.");
        UI::Options::Dropdown("Aim At", AimAssist::g_AimBone, AimAssist::g_AimBoneNames, AimAssist::g_AimBoneTips,
            "The body part the camera locks onto.");
        UI::Options::Dropdown("Pick Targets By", AimAssist::g_Priority, AimAssist::g_PriorityNames, AimAssist::g_PriorityTips,
            "Which target wins when several are inside the circle.");

        UI::Options::Break("Feel");
        UI::Options::Slider("Aim Speed", &AimAssist::g_AimSpeed, 1.f, 30.f, 1.f,
            "How fast the camera turns onto the target. Low is a gentle pull, 30 snaps straight on.",
            AimAssist::g_AimSpeed >= 30.f ? "Instant" : "%.0f");
        UI::Options::Slider("Lock Circle", &AimAssist::g_Fov, 2.f, 90.f, 1.f,
            "How far from the crosshair a target can be picked, in degrees. The circle on screen shows it while you aim or have the menu open.",
            "%.0f\xC2\xB0", UI::Options::SliderShape::Ring);
        UI::Options::Slider("Max Distance", &AimAssist::g_MaxDistance, 10.f, 400.f, 10.f,
            "Targets farther away than this are ignored.", "%.0f m", UI::Options::SliderShape::Track);
        UI::Options::Slider("Lead Moving Targets", &AimAssist::g_Lead, 0.f, 0.5f, 0.05f,
            "Aim ahead of running targets, by this many seconds of their movement. Off aims right at them.",
            AimAssist::g_Lead <= 0.f ? "Off" : "%.2f s");
        UI::Options::Toggle("Mouse Breaks Lock", AimAssist::g_MouseBreaksLock,
            "Moving the mouse yourself lets go of the target for a moment. Off: the lock holds even if the mouse gets bumped.",
            UI::Options::ToggleShape::Light);
    }

    void TargetsView()
    {
        UI::Options::Toggle("People", AimAssist::g_TargetHumans, "Lock onto people.");
        UI::Options::Toggle("Animals", AimAssist::g_TargetAnimals, "Lock onto animals, for hunting.");
        UI::Options::Toggle("Enemies Only", AimAssist::g_HostileOnly,
            "Only lock onto people and animals that are fighting you or hate you. Off: anyone in range, so careful in town.");
        UI::Options::Toggle("Line Of Sight", AimAssist::g_LineOfSight, "Only lock onto targets you can actually see, not ones behind walls.");
        UI::Options::Toggle("Skip Downed", AimAssist::g_SkipDowned, "Ignore targets that are hogtied or knocked down.");
    }

    void GameAssistsView()
    {
        int targetingMode = GameAssists::g_TargetingMode + 1;
        if (UI::Options::Dropdown("Game Lock-On", targetingMode, GameAssists::g_TargetingModeNames, GameAssists::g_TargetingModeTips,
                "Sets the game's own Targeting Mode setting for as long as the mod runs."))
            GameAssists::g_TargetingMode = targetingMode - 1;

        UI::Options::Toggle("Aim Hold (Experimental)", GameAssists::g_AimHold,
            "Lets the Aim Hold hotkey keep you aiming without holding the right mouse button. Set the key in Hotkeys.",
            UI::Options::ToggleShape::Light);
    }
}
