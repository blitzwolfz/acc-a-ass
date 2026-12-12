#pragma once

namespace Features::Aim::GameAssists
{
    inline int g_TargetingMode = -1; // -1 = leave the game's setting, else eTargetingMode 0..3
    inline bool g_AimHold = false;

    // Index = g_TargetingMode + 1.
    inline std::vector<std::string> g_TargetingModeNames = { "Leave As Is", "Wide", "Normal", "Narrow", "Free Aim" };
    inline std::vector<std::string> g_TargetingModeTips = {
        "Don't touch the game's own targeting setting.",
        "The game's strongest lock-on: it snaps to targets in a wide area around the crosshair.",
        "The game's default lock-on.",
        "The game only locks on close to the crosshair.",
        "No lock-on from the game. Only this mod helps."
    };

    void Tick(bool inGame);

    void ToggleAimHold();
    bool IsAimHoldOn();
    bool IsAimHoldApplied();
}
