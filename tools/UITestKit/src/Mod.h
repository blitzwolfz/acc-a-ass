#pragma once

#include <filesystem>
#include <string>

namespace Kit::Mod
{
    inline bool g_AutoReload = true;

    bool Initialize();
    void Tick();

    void Reload();
    void Unload();
    bool IsLoaded();
    bool IsBusy();
    std::string Status();

    std::filesystem::path Folder();

    void SetAiming(bool aiming);
    void SetDead(int ped, bool dead);
    bool IsDead(int ped);
    bool ProjectPed(int ped, float& feetX, float& feetY, float& headX, float& headY); // 0..1 screen
    void ResetCamera();
}
