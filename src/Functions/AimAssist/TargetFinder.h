#pragma once

#include "Utils/Math/Math.hpp"

namespace Features::Aim::TargetFinder
{
    struct Scene
    {
        Player PlayerId = 0;
        Ped PlayerPed = 0;
        Ped Mount = 0;
        int PlayerGroup = -1;
        Math::Vec3 PlayerPos;
        Math::Vec3 CamPos;
        Math::Vec3 CamForward;
    };

    struct Target
    {
        Ped Handle = 0;
        Math::Vec3 AimPoint;
        float Angle = 0.f;    // degrees
        float Distance = 0.f;
        float Score = 0.f;    // lower is better
        bool Human = true;
    };

    Scene BuildScene();

    Math::Vec3 AimPoint(Ped ped, int bone, bool human);

    bool IsEligible(Ped ped, const Scene& scene, bool* humanOut = nullptr);

    bool HasLineOfSight(const Scene& scene, Ped ped);

    std::vector<Target> Find(const Scene& scene, std::size_t maxResults = 8);
}
