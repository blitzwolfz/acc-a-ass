#pragma once

namespace Features::Aim::AimAssist
{
    inline constexpr int ActivationWhileAiming = 0;
    inline constexpr int ActivationWeaponOut = 1;

    inline constexpr int BoneHead = 0;
    inline constexpr int BoneNeck = 1;
    inline constexpr int BoneChest = 2;
    inline constexpr int BoneHips = 3;

    inline constexpr int PriorityCrosshair = 0;
    inline constexpr int PriorityDistance = 1;
    inline constexpr int PriorityBalanced = 2;

    inline bool Enabled = true;
    inline int g_Activation = ActivationWhileAiming;
    inline bool g_StickyLock = true;
    inline bool g_AutoSwitch = true;
    inline int g_AimBone = BoneChest;
    inline int g_Priority = PriorityBalanced;
    inline float g_AimSpeed = 10.f;     // 30 = instant snap
    inline float g_Fov = 15.f;          // degrees
    inline float g_MaxDistance = 120.f; // meters
    inline float g_Lead = 0.f;          // seconds
    inline bool g_MouseBreaksLock = false;

    inline bool g_TargetHumans = true;
    inline bool g_TargetAnimals = false;
    inline bool g_HostileOnly = true;
    inline bool g_LineOfSight = true;
    inline bool g_SkipDowned = true;

    inline bool g_ShowFov = true;
    inline bool g_DrawTarget = true;
    inline bool g_ShowStatus = true;

    inline std::vector<std::string> g_ActivationNames = { "While Aiming", "Weapon Out" };
    inline std::vector<std::string> g_ActivationTips = {
        "Only while you hold aim (right mouse button), or while Aim Hold is on.",
        "Whenever a weapon is in your hands and someone is inside the circle, even without aiming."
    };

    inline std::vector<std::string> g_AimBoneNames = { "Head", "Neck", "Chest", "Hips" };
    inline std::vector<std::string> g_AimBoneTips = {
        "Aim for the head.",
        "Aim for the neck.",
        "Aim for the middle of the body. The easiest spot to stay on.",
        "Aim low, at the hips."
    };

    inline std::vector<std::string> g_PriorityNames = { "Closest To Crosshair", "Closest To You", "Balanced" };
    inline std::vector<std::string> g_PriorityTips = {
        "The target nearest the middle of your screen.",
        "The target nearest to you.",
        "A mix of both: near the crosshair and near you."
    };

    void Tick();

    void RequestCycleTarget();
}
