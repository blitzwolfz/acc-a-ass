#include "Mod.h"

#include <windows.h>

#include <chrono>
#include <cstdio>

namespace Kit::Mod
{
    namespace fs = std::filesystem;

    static constexpr double BuildSettleSeconds = 1.0;
    static constexpr double UnloadTimeoutSeconds = 10.0;

    enum class State
    {
        Unloaded,
        Loaded,
        Unloading,
        Missing
    };

    static HMODULE s_Fake = nullptr;
    static HMODULE s_Asi = nullptr;
    static State s_State = State::Unloaded;
    static bool s_LoadAfterUnload = false;
    static double s_UnloadStarted = 0.0;
    static fs::file_time_type s_LoadedBuild{};
    static fs::file_time_type s_SeenBuild{};
    static double s_SeenAt = 0.0;
    static std::string s_Message;

    using SetIntFn = void (*)(int);
    using SetDeadFn = void (*)(int, int);
    using IsDeadFn = int (*)(int);
    using ProjectFn = int (*)(int, float*, float*, float*, float*);
    using VoidFn = void (*)();
    static SetIntFn s_SetAiming = nullptr;
    static SetDeadFn s_SetDead = nullptr;
    static IsDeadFn s_IsDead = nullptr;
    static ProjectFn s_Project = nullptr;
    static VoidFn s_ResetCamera = nullptr;

    static double Now()
    {
        using namespace std::chrono;
        return duration<double>(steady_clock::now().time_since_epoch()).count();
    }

    fs::path Folder()
    {
        wchar_t path[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        return fs::path(path).parent_path();
    }

    static fs::path BuildPath()
    {
        return Folder().parent_path() / L"EasyAimAssist.asi";
    }

    static fs::path CopyPath()
    {
        return Folder() / L"EasyAimAssist.asi";
    }

    static std::string TimeOf(fs::file_time_type time)
    {
        const auto system = std::chrono::clock_cast<std::chrono::system_clock>(time);
        const std::time_t seconds = std::chrono::system_clock::to_time_t(system);
        std::tm local = {};
        localtime_s(&local, &seconds);
        char text[32];
        std::strftime(text, sizeof(text), "%H:%M:%S", &local);
        return text;
    }

    static void Load()
    {
        std::error_code error;
        const fs::path build = BuildPath();
        if (!fs::exists(build, error))
        {
            s_State = State::Missing;
            s_Message = "No build yet: build EasyAimAssist first (" + build.parent_path().filename().string() + ").";
            return;
        }

        const fs::file_time_type buildTime = fs::last_write_time(build, error);
        fs::copy_file(build, CopyPath(), fs::copy_options::overwrite_existing, error);
        if (error)
        {
            s_State = State::Unloaded;
            s_Message = "Couldn't copy the build: " + error.message();
            return;
        }
        fs::path pdb = build;
        pdb.replace_extension(L".pdb");
        if (fs::exists(pdb, error))
            fs::copy_file(pdb, Folder() / L"EasyAimAssist.pdb", fs::copy_options::overwrite_existing, error);

        s_Asi = LoadLibraryW(CopyPath().c_str());
        if (!s_Asi)
        {
            s_State = State::Unloaded;
            s_Message = "LoadLibrary failed (error " + std::to_string(GetLastError()) + ").";
            return;
        }
        s_State = State::Loaded;
        s_LoadedBuild = buildTime;
        s_SeenBuild = buildTime;
        s_Message = "Running the build from " + TimeOf(buildTime) + ".";
    }

    bool Initialize()
    {
        // By full path, so it's never a real Script Hook.
        s_Fake = LoadLibraryW((Folder() / L"ScriptHookRDR2.dll").c_str());
        if (!s_Fake)
            return false;
        if (const auto kitMode = reinterpret_cast<VoidFn>(GetProcAddress(s_Fake, "FakeKitMode")))
            kitMode();
        s_SetAiming = reinterpret_cast<SetIntFn>(GetProcAddress(s_Fake, "FakeSetAiming"));
        s_SetDead = reinterpret_cast<SetDeadFn>(GetProcAddress(s_Fake, "FakeSetDead"));
        s_IsDead = reinterpret_cast<IsDeadFn>(GetProcAddress(s_Fake, "FakeIsDead"));
        s_Project = reinterpret_cast<ProjectFn>(GetProcAddress(s_Fake, "FakeProjectPed"));
        s_ResetCamera = reinterpret_cast<VoidFn>(GetProcAddress(s_Fake, "FakeResetCamera"));
        Load();
        return true;
    }

    void Unload()
    {
        if (s_State != State::Loaded)
            return;
        FreeLibrary(s_Asi);
        s_Asi = nullptr;
        s_State = State::Unloading;
        s_UnloadStarted = Now();
        s_Message = "Unloading...";
    }

    void Reload()
    {
        if (s_State == State::Unloading)
            return;
        s_LoadAfterUnload = true;
        if (s_State == State::Loaded)
            Unload();
        else
        {
            s_LoadAfterUnload = false;
            Load();
        }
    }

    void Tick()
    {
        if (s_State == State::Unloading)
        {
            // The mod's render thread holds the module a while after FreeLibrary.
            if (!GetModuleHandleW(CopyPath().c_str()))
            {
                s_State = State::Unloaded;
                s_Message = "Unloaded.";
                if (s_LoadAfterUnload)
                {
                    s_LoadAfterUnload = false;
                    Load();
                }
            }
            else if (Now() - s_UnloadStarted > UnloadTimeoutSeconds)
            {
                s_Message = "The mod hasn't let go after 10 s: restart the kit.";
            }
            return;
        }

        // Reload once the build stops changing (the linker is done).
        static double nextCheck = 0.0;
        const double now = Now();
        if (now < nextCheck)
            return;
        nextCheck = now + 0.25;

        std::error_code error;
        const fs::file_time_type buildTime = fs::last_write_time(BuildPath(), error);
        if (error)
            return;
        if (buildTime != s_SeenBuild)
        {
            s_SeenBuild = buildTime;
            s_SeenAt = now;
            return;
        }
        const bool newer = s_State != State::Loaded || buildTime != s_LoadedBuild;
        if (g_AutoReload && newer && now - s_SeenAt >= BuildSettleSeconds)
            Reload();
    }

    bool IsLoaded()
    {
        return s_State == State::Loaded;
    }

    bool IsBusy()
    {
        return s_State == State::Unloading;
    }

    std::string Status()
    {
        return s_Message;
    }

    void SetAiming(bool aiming)
    {
        if (s_SetAiming)
            s_SetAiming(aiming ? 1 : 0);
    }

    void SetDead(int ped, bool dead)
    {
        if (s_SetDead)
            s_SetDead(ped, dead ? 1 : 0);
    }

    bool IsDead(int ped)
    {
        return s_IsDead && s_IsDead(ped) != 0;
    }

    bool ProjectPed(int ped, float& feetX, float& feetY, float& headX, float& headY)
    {
        return s_Project && s_Project(ped, &feetX, &feetY, &headX, &headY) != 0;
    }

    void ResetCamera()
    {
        if (s_ResetCamera)
            s_ResetCamera();
    }
}
