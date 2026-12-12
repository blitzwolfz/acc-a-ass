#include "Common.hpp"

#include "Functions/AimAssist/GameAssists.h"

#include "Invoker/Natives.hpp"
#include "Utils/Logger/Logger.hpp"

namespace Features::Aim::GameAssists
{
    // The game resets its targeting mode (pause menu, missions).
    static constexpr int TargetingModeRefreshMs = 2000;

    static int s_TargetingModeApplied = -1;
    static int s_TargetingModeNextMs = 0;
    static bool s_AimHoldOn = false;
    static bool s_AimHoldApplied = false;

    static void ApplyTargetingMode(int now)
    {
        if (g_TargetingMode < 0)
        {
            s_TargetingModeApplied = -1;
            return;
        }
        if (g_TargetingMode == s_TargetingModeApplied && now < s_TargetingModeNextMs)
            return;
        if (g_TargetingMode != s_TargetingModeApplied)
            Log::Info("Game targeting mode set to {}", g_TargetingMode);
        PLAYER::SET_PLAYER_TARGETING_MODE(g_TargetingMode);
        s_TargetingModeApplied = g_TargetingMode;
        s_TargetingModeNextMs = now + TargetingModeRefreshMs;
    }

    // SET_PLAYER_SIMULATE_AIMING stays on until it's turned off.
    static void ApplyAimHold(bool inGame)
    {
        const Player player = PLAYER::PLAYER_ID();
        const bool want = g_AimHold && s_AimHoldOn && inGame;
        if (want)
        {
            PLAYER::SET_PLAYER_SIMULATE_AIMING(player, TRUE);
            s_AimHoldApplied = true;
        }
        else if (s_AimHoldApplied)
        {
            PLAYER::SET_PLAYER_SIMULATE_AIMING(player, FALSE);
            s_AimHoldApplied = false;
        }

        if (!inGame)
            s_AimHoldOn = false;
    }

    void Tick(bool inGame)
    {
        if (inGame)
            ApplyTargetingMode(MISC::GET_GAME_TIMER());
        ApplyAimHold(inGame);
    }

    void ToggleAimHold()
    {
        s_AimHoldOn = !s_AimHoldOn;
    }

    bool IsAimHoldOn()
    {
        return s_AimHoldOn;
    }

    bool IsAimHoldApplied()
    {
        return s_AimHoldApplied;
    }
}
