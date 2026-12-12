#include "Common.hpp"

#include "Functions/AimAssist/AimAssist.h"

#include "Functions/AimAssist/GameAssists.h"
#include "Functions/AimAssist/HudState.h"
#include "Functions/AimAssist/TargetFinder.h"
#include "Game/Controls.hpp"
#include "Invoker/Natives.hpp"

namespace Features::Aim::AimAssist
{
    static constexpr int LostSightGraceMs = 1000;
    static constexpr int MousePauseMs = 350;
    static constexpr float MouseBreakThreshold = 0.35f;
    static constexpr float DeadzoneDegrees = 0.05f;
    static constexpr float InstantAimSpeed = 30.f;
    static constexpr float KeepLockedRangeScale = 1.25f;

    static Ped s_Locked = 0;
    static bool s_WasEngaged = false;
    static bool s_WaitForReaim = false; // auto Switch off: no new pick until you aim again
    static int s_LastSeenMs = 0;
    static int s_MousePauseUntilMs = 0;
    static std::atomic_bool s_CycleRequested = false;

    static bool HasWeaponInHand(Ped ped)
    {
        Hash weapon = 0;
        if (!WEAPON::GET_CURRENT_PED_WEAPON(ped, &weapon, FALSE, 0, FALSE))
            return false;
        return weapon != 0 && weapon != Weapons::Unarmed;
    }

    static float FovRadius(float fovDegrees)
    {
        const float camFov = std::clamp(CAM::GET_FINAL_RENDERED_CAM_FOV(), 5.f, 130.f); // vertical, degrees
        const float half = std::tan(camFov * 0.5f * Math::DegToRad);
        return std::clamp(std::tan(std::min(fovDegrees, 89.f) * Math::DegToRad) / half * 0.5f, 0.f, 2.f);
    }

    static bool KeepLocked(Ped ped, const TargetFinder::Scene& scene, int now)
    {
        if (!TargetFinder::IsEligible(ped, scene))
            return false;

        const Math::Vec3 origin = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
        if ((origin - scene.PlayerPos).Length() > g_MaxDistance * KeepLockedRangeScale)
            return false;

        if (g_LineOfSight)
        {
            if (TargetFinder::HasLineOfSight(scene, ped))
                s_LastSeenMs = now;
            else if (now - s_LastSeenMs > LostSightGraceMs)
                return false;
        }
        return true;
    }

    static void Lock(Ped ped, int now)
    {
        s_Locked = ped;
        s_LastSeenMs = now;
    }

    static Ped NextTarget(const std::vector<TargetFinder::Target>& targets)
    {
        if (targets.empty())
            return 0;
        for (std::size_t i = 0; i < targets.size(); ++i)
            if (targets[i].Handle == s_Locked)
                return targets[(i + 1) % targets.size()].Handle;
        return targets.front().Handle;
    }

    static void TurnCameraToward(const Math::Vec3& point, const TargetFinder::Scene& scene, float dt)
    {
        const Math::Vec3 rotation = CAM::GET_GAMEPLAY_CAM_ROT(2);
        const Math::Vec3 direction = (point - scene.CamPos).Normalized();

        const float headingDelta = Math::WrapDegrees(Math::DirectionToHeading(direction) - rotation.z);
        const float pitchDelta = Math::DirectionToPitch(direction) - rotation.x;
        if (std::abs(headingDelta) < DeadzoneDegrees && std::abs(pitchDelta) < DeadzoneDegrees)
            return;

        const float t = g_AimSpeed >= InstantAimSpeed ? 1.f : Math::SmoothFactor(g_AimSpeed, dt);
        CAM::SET_GAMEPLAY_CAM_RELATIVE_HEADING(CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING() + headingDelta * t, 1.f);
        CAM::SET_GAMEPLAY_CAM_RELATIVE_PITCH(CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH() + pitchDelta * t, 1.f);
    }

    static bool MouseIsMoving()
    {
        const float x = PAD::GET_CONTROL_NORMAL(Controls::PlayerControl, Controls::LookLeftRight);
        const float y = PAD::GET_CONTROL_NORMAL(Controls::PlayerControl, Controls::LookUpDown);
        return std::abs(x) + std::abs(y) > MouseBreakThreshold;
    }

    static void Release()
    {
        s_Locked = 0;
        s_WasEngaged = false;
        s_WaitForReaim = false;
        s_CycleRequested = false;
    }

    void RequestCycleTarget()
    {
        s_CycleRequested = true;
    }

    void Tick()
    {
        const int now = MISC::GET_GAME_TIMER();
        const float dt = std::clamp(MISC::GET_FRAME_TIME(), 0.f, 0.1f);

        const Player player = PLAYER::PLAYER_ID();
        const Ped playerPed = PLAYER::PLAYER_PED_ID();
        const bool inGame = PLAYER::IS_PLAYER_PLAYING(player) && !PLAYER::IS_PLAYER_DEAD(player) &&
            PLAYER::IS_PLAYER_CONTROL_ON(player) && !HUD::IS_PAUSE_MENU_ACTIVE() &&
            !SCRIPT::IS_LOADING_SCREEN_VISIBLE() && !CAM::IS_SCREEN_FADED_OUT();

        GameAssists::Tick(inGame);

        Hud::State hud;
        hud.InGame = inGame;
        hud.Enabled = Enabled;
        hud.AimHoldOn = GameAssists::IsAimHoldApplied();

        if (!Enabled || !inGame)
        {
            Release();
            Hud::Publish(hud);
            return;
        }

        hud.FovRadius = FovRadius(g_Fov);

        const bool aiming = PLAYER::IS_PLAYER_FREE_AIMING(player) != 0;
        const bool engaged = aiming || (g_Activation == ActivationWeaponOut && HasWeaponInHand(playerPed));
        hud.Engaged = engaged;
        if (!engaged)
        {
            Release();
            Hud::Publish(hud);
            return;
        }

        const TargetFinder::Scene scene = TargetFinder::BuildScene();

        if (!s_WasEngaged)
        {
            s_WasEngaged = true;
            s_Locked = 0;
            s_WaitForReaim = false;
        }

        if (g_MouseBreaksLock && MouseIsMoving())
        {
            s_Locked = 0;
            s_MousePauseUntilMs = now + MousePauseMs;
        }
        const bool paused = now < s_MousePauseUntilMs;

        if (s_Locked && !KeepLocked(s_Locked, scene, now))
        {
            s_Locked = 0;
            if (!g_AutoSwitch)
                s_WaitForReaim = true;
        }

        const bool needPick = !paused && !s_WaitForReaim && (s_Locked == 0 || !g_StickyLock);
        const bool cycle = s_CycleRequested.exchange(false);
        if (needPick || cycle)
        {
            const std::vector<TargetFinder::Target> targets = TargetFinder::Find(scene);
            hud.Candidates = static_cast<int>(targets.size());
            if (cycle && !targets.empty())
                Lock(NextTarget(targets), now);
            else if (needPick && !targets.empty())
                Lock(targets.front().Handle, now);
            else if (needPick)
                s_Locked = 0;
        }

        if (s_Locked)
        {
            const bool human = PED::IS_PED_HUMAN(s_Locked) != 0;
            Math::Vec3 point = TargetFinder::AimPoint(s_Locked, g_AimBone, human);
            if (g_Lead > 0.f)
                point = point + Math::Vec3(ENTITY::GET_ENTITY_VELOCITY(s_Locked, 0)) * g_Lead;

            if (!paused)
                TurnCameraToward(point, scene, dt);

            hud.Locked = true;
            hud.TargetHuman = human;
            hud.TargetDistance = (point - scene.PlayerPos).Length();
            hud.TargetOnScreen = GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(point.x, point.y, point.z, &hud.TargetX, &hud.TargetY) != 0;
        }

        Hud::Publish(hud);
    }
}
