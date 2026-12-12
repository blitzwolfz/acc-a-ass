#include "Common.hpp"

#include "Functions/AimAssist/TargetFinder.h"

#include "Functions/AimAssist/AimAssist.h"
#include "Invoker/Natives.hpp"
#include "Utils/Logger/Logger.hpp"

namespace Features::Aim::TargetFinder
{
    static constexpr int LosTraceFlags = 17; // world + objects

    static constexpr int RelationshipDislike = 4;
    static constexpr int RelationshipHate = 5;

    static constexpr int MaxPeds = 1024;

    struct BoneInfo
    {
        const char* Names[2];
        float HumanOffset; // meters above the origin when the bone is missing
    };

    static constexpr BoneInfo s_Bones[] = {
        { { "skel_head", nullptr }, 0.62f },
        { { "skel_neck0", "skel_neck1" }, 0.50f },
        { { "skel_spine3", "skel_spine2" }, 0.30f },
        { { "skel_pelvis", "skel_spine_root" }, 0.00f },
    };

    static bool s_LoggedMissingBone[std::size(s_Bones)] = {};

    Scene BuildScene()
    {
        Scene scene;
        scene.PlayerId = PLAYER::PLAYER_ID();
        scene.PlayerPed = PLAYER::PLAYER_PED_ID();
        scene.Mount = PED::IS_PED_ON_MOUNT(scene.PlayerPed) ? PED::GET_MOUNT(scene.PlayerPed) : 0;
        scene.PlayerGroup = PLAYER::GET_PLAYER_GROUP(scene.PlayerId);
        scene.PlayerPos = ENTITY::GET_ENTITY_COORDS(scene.PlayerPed, TRUE, TRUE);
        scene.CamPos = CAM::GET_GAMEPLAY_CAM_COORD();
        scene.CamForward = Math::RotationToDirection(CAM::GET_GAMEPLAY_CAM_ROT(2));
        return scene;
    }

    Math::Vec3 AimPoint(Ped ped, int bone, bool human)
    {
        const int index = std::clamp(bone, 0, static_cast<int>(std::size(s_Bones)) - 1);
        const BoneInfo& info = s_Bones[index];
        for (const char* name : info.Names)
        {
            if (!name)
                continue;
            const int boneIndex = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(ped, name);
            if (boneIndex != -1)
                return ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(ped, boneIndex);
        }

        if (human && !s_LoggedMissingBone[index])
        {
            s_LoggedMissingBone[index] = true;
            Log::Warn("Bone '{}' not found on a human ped; aiming at an offset from its origin instead", info.Names[0]);
        }
        const Math::Vec3 origin = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
        return origin + Math::Vec3(0.f, 0.f, human ? info.HumanOffset : 0.25f);
    }

    bool IsEligible(Ped ped, const Scene& scene, bool* humanOut)
    {
        if (ped == 0 || ped == scene.PlayerPed || ped == scene.Mount)
            return false;
        if (!ENTITY::DOES_ENTITY_EXIST(ped) || PED::IS_PED_A_PLAYER(ped))
            return false;
        if (PED::IS_PED_DEAD_OR_DYING(ped, TRUE) || ENTITY::IS_ENTITY_DEAD(ped))
            return false;

        const bool human = PED::IS_PED_HUMAN(ped) != 0;
        if (humanOut)
            *humanOut = human;
        if (human ? !AimAssist::g_TargetHumans : !AimAssist::g_TargetAnimals)
            return false;

        if (AimAssist::g_SkipDowned && (PED::IS_PED_HOGTIED(ped) || PED::IS_PED_INCAPACITATED(ped)))
            return false;

        // Your posse and anyone else in your group.
        if (scene.PlayerGroup >= 0 && PED::IS_PED_GROUP_MEMBER(ped, scene.PlayerGroup, FALSE))
            return false;

        if (AimAssist::g_HostileOnly)
        {
            const bool fightingUs = PED::IS_PED_IN_COMBAT(ped, scene.PlayerPed) != 0;
            const int relationship = PED::GET_RELATIONSHIP_BETWEEN_PEDS(ped, scene.PlayerPed);
            if (!fightingUs && relationship != RelationshipDislike && relationship != RelationshipHate)
                return false;
        }
        return true;
    }

    bool HasLineOfSight(const Scene& scene, Ped ped)
    {
        return ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(scene.PlayerPed, ped, LosTraceFlags) != 0;
    }

    static float Score(const Target& target)
    {
        switch (AimAssist::g_Priority)
        {
        case AimAssist::PriorityCrosshair: return target.Angle;
        case AimAssist::PriorityDistance: return target.Distance;
        default: return target.Angle / AimAssist::g_Fov + target.Distance / AimAssist::g_MaxDistance;
        }
    }

    std::vector<Target> Find(const Scene& scene, std::size_t maxResults)
    {
        static int s_Peds[MaxPeds];
        const int count = ScriptHook::WorldGetAllPeds(s_Peds, MaxPeds);

        std::vector<Target> pool;
        pool.reserve(32);
        for (int i = 0; i < count; ++i)
        {
            const Ped ped = s_Peds[i];
            if (ped == 0 || ped == scene.PlayerPed || ped == scene.Mount || !ENTITY::DOES_ENTITY_EXIST(ped))
                continue;

            // Cheap distance test first
            const Math::Vec3 origin = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
            const float distance = (origin - scene.PlayerPos).Length();
            if (distance > AimAssist::g_MaxDistance)
                continue;

            bool human = true;
            if (!IsEligible(ped, scene, &human))
                continue;

            Target target;
            target.Handle = ped;
            target.Human = human;
            target.Distance = distance;
            target.AimPoint = AimPoint(ped, AimAssist::g_AimBone, human);
            target.Angle = Math::AngleBetween((target.AimPoint - scene.CamPos).Normalized(), scene.CamForward);
            if (target.Angle > AimAssist::g_Fov)
                continue;

            target.Score = Score(target);
            pool.push_back(target);
        }

        std::sort(pool.begin(), pool.end(), [](const Target& a, const Target& b) { return a.Score < b.Score; });

        std::vector<Target> result;
        for (const Target& target : pool)
        {
            if (result.size() >= maxResults)
                break;
            if (AimAssist::g_LineOfSight && !HasLineOfSight(scene, target.Handle))
                continue;
            result.push_back(target);
        }
        return result;
    }
}
