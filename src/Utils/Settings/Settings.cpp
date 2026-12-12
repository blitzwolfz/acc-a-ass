#include "Common.hpp"

#include "Utils/Settings/Settings.h"

#include <fstream>

#include "Functions/AimAssist/AimAssist.h"
#include "Functions/AimAssist/GameAssists.h"
#include "Functions/Hotkeys/Hotkeys.h"
#include "UI/Navigation/Bindings.h"
#include "UI/Panels/Notification/NotificationStyle.h"
#include "UI/Render.h"
#include "UI/Style/Layout.h"
#include "UI/Style/Style.h"
#include "Utils/Logger/Logger.hpp"

namespace Settings
{
    static constexpr ULONGLONG SaveDelayMs = 1000;

    using Value = std::variant<bool, int, float>;

    static std::mutex s_Mutex;
    static std::filesystem::path s_File;
    static std::vector<Value> s_Defaults;
    static bool s_Dirty = false;
    static ULONGLONG s_DirtySince = 0;

    // Keys match 0.1.x so existing inis keep working: don't rename them.
    template <typename Visitor>
    static void Visit(Visitor&& visit)
    {
        using namespace Features;
        visit("AimAssist", "Enabled", Aim::AimAssist::Enabled);
        visit("AimAssist", "Activation", Aim::AimAssist::g_Activation);
        visit("AimAssist", "StickyLock", Aim::AimAssist::g_StickyLock);
        visit("AimAssist", "AutoSwitch", Aim::AimAssist::g_AutoSwitch);
        visit("AimAssist", "AimBone", Aim::AimAssist::g_AimBone);
        visit("AimAssist", "AimSpeed", Aim::AimAssist::g_AimSpeed);
        visit("AimAssist", "Fov", Aim::AimAssist::g_Fov);
        visit("AimAssist", "MaxDistance", Aim::AimAssist::g_MaxDistance);
        visit("AimAssist", "Priority", Aim::AimAssist::g_Priority);
        visit("AimAssist", "Lead", Aim::AimAssist::g_Lead);
        visit("AimAssist", "MouseBreaksLock", Aim::AimAssist::g_MouseBreaksLock);

        visit("Targets", "Humans", Aim::AimAssist::g_TargetHumans);
        visit("Targets", "Animals", Aim::AimAssist::g_TargetAnimals);
        visit("Targets", "HostileOnly", Aim::AimAssist::g_HostileOnly);
        visit("Targets", "LineOfSight", Aim::AimAssist::g_LineOfSight);
        visit("Targets", "SkipDowned", Aim::AimAssist::g_SkipDowned);

        visit("Game", "TargetingMode", Aim::GameAssists::g_TargetingMode);
        visit("Game", "AimToggle", Aim::GameAssists::g_AimHold);

        visit("Overlay", "Enable", UI::g_OverlayEnabled);
        visit("Overlay", "FovCircle", Aim::AimAssist::g_ShowFov);
        visit("Overlay", "TargetMarker", Aim::AimAssist::g_DrawTarget);
        visit("Overlay", "Status", Aim::AimAssist::g_ShowStatus);
        visit("Overlay", "Palette", UI::Style::g_Theme);
        visit("Overlay", "MenuOpacity", UI::Style::g_MenuOpacity);
        visit("Overlay", "UiScale", UI::Style::g_TextScale);
        visit("Overlay", "ControlGuide", UI::g_ShowControlGuide);

        visit("Menu", "X", UI::Style::g_MenuX);
        visit("Menu", "Y", UI::Style::g_MenuY);
        visit("Menu", "Size", UI::Style::g_MenuScale);
        visit("Menu", "Rows", UI::Style::g_MenuRows);
        visit("Menu", "Lock", UI::Style::g_LockMenu);

        visit("Hotkeys", "Menu", UI::Navigation::Bindings::g_MenuKey);
        visit("Hotkeys", "MenuController", UI::Navigation::Bindings::g_PadOpen);
        visit("Hotkeys", "MouseModeKey", UI::Navigation::Bindings::g_MouseKey);
        visit("Hotkeys", "MouseMode", UI::g_MouseMode);
        visit("Hotkeys", "Toggle", Hotkeys::g_ToggleKey);
        visit("Hotkeys", "CycleTarget", Hotkeys::g_CycleKey);
        visit("Hotkeys", "AimToggle", Hotkeys::g_AimHoldKey);

        UI::Panels::NotificationStyle& notifications = UI::Panels::g_NotificationStyle;
        visit("Notifications", "PaddingX", notifications.PaddingX);
        visit("Notifications", "PaddingY", notifications.PaddingY);
        visit("Notifications", "Rounding", notifications.Rounding);
        visit("Notifications", "GapFromEdge", notifications.GapFromEdge);
        visit("Notifications", "GapBetween", notifications.GapBetween);
        visit("Notifications", "ProgressBarHeight", notifications.ProgressBarHeight);
        visit("Notifications", "BorderAlpha", notifications.BorderAlpha);
        visit("Notifications", "FadeSpeed", notifications.FadeSpeed);
        visit("Notifications", "TypewriterSpeed", notifications.TypewriterSpeed);
    }

    static std::wstring Widen(const char* text)
    {
        return std::wstring(text, text + std::strlen(text));
    }

    static std::wstring ReadValue(const char* section, const char* key)
    {
        wchar_t buffer[64] = {};
        GetPrivateProfileStringW(Widen(section).c_str(), Widen(key).c_str(), L"", buffer, 64, s_File.c_str());
        return buffer;
    }

    struct Loader
    {
        void operator()(const char* section, const char* key, bool& value) const
        {
            const std::wstring text = ReadValue(section, key);
            if (!text.empty())
                value = text == L"1" || _wcsicmp(text.c_str(), L"true") == 0;
        }

        void operator()(const char* section, const char* key, int& value) const
        {
            const std::wstring text = ReadValue(section, key);
            if (!text.empty())
                value = static_cast<int>(std::wcstol(text.c_str(), nullptr, 10));
        }

        void operator()(const char* section, const char* key, float& value) const
        {
            const std::wstring text = ReadValue(section, key);
            if (!text.empty())
                value = std::wcstof(text.c_str(), nullptr);
        }
    };

    static void Sanitize()
    {
        using namespace Features::Aim;
        AimAssist::g_Activation = std::clamp(AimAssist::g_Activation, 0, static_cast<int>(AimAssist::g_ActivationNames.size()) - 1);
        AimAssist::g_AimBone = std::clamp(AimAssist::g_AimBone, 0, static_cast<int>(AimAssist::g_AimBoneNames.size()) - 1);
        AimAssist::g_Priority = std::clamp(AimAssist::g_Priority, 0, static_cast<int>(AimAssist::g_PriorityNames.size()) - 1);
        AimAssist::g_AimSpeed = std::clamp(AimAssist::g_AimSpeed, 1.f, 30.f);
        AimAssist::g_Fov = std::clamp(AimAssist::g_Fov, 2.f, 90.f);
        AimAssist::g_MaxDistance = std::clamp(AimAssist::g_MaxDistance, 10.f, 400.f);
        AimAssist::g_Lead = std::clamp(AimAssist::g_Lead, 0.f, 0.5f);
        GameAssists::g_TargetingMode = std::clamp(GameAssists::g_TargetingMode, -1, 3);
        UI::Navigation::Bindings::g_PadOpen = std::clamp(UI::Navigation::Bindings::g_PadOpen, 0,
            static_cast<int>(UI::Navigation::Bindings::g_PadOpenNames.size()) - 1);
        UI::Style::g_MenuOpacity = std::clamp(UI::Style::g_MenuOpacity, 0.3f, 1.f);
        UI::Style::g_TextScale = std::clamp(UI::Style::g_TextScale, 0.6f, 2.f);
        UI::Style::g_Theme = std::max(UI::Style::g_Theme, 0); // upper end clamped by the theme list
        UI::Style::g_MenuScale = std::clamp(UI::Style::g_MenuScale, UI::Style::MinMenuScale, UI::Style::MaxMenuScale);
        if (UI::Style::g_MenuRows != 0)
            UI::Style::g_MenuRows = std::clamp(UI::Style::g_MenuRows, UI::Style::MinMenuRows, UI::Style::MaxMenuRows);
        // Fraction of the screen, below 0 = the default spot.
        if (UI::Style::g_MenuX >= 0.f)
            UI::Style::g_MenuX = std::min(UI::Style::g_MenuX, 1.f);
        if (UI::Style::g_MenuY >= 0.f)
            UI::Style::g_MenuY = std::min(UI::Style::g_MenuY, 1.f);

        UI::Panels::NotificationStyle& notifications = UI::Panels::g_NotificationStyle;
        notifications.PaddingX = std::clamp(notifications.PaddingX, 0.f, 30.f);
        notifications.PaddingY = std::clamp(notifications.PaddingY, 0.f, 30.f);
        notifications.Rounding = std::clamp(notifications.Rounding, 0.f, 20.f);
        notifications.GapFromEdge = std::clamp(notifications.GapFromEdge, 0.f, 40.f);
        notifications.GapBetween = std::clamp(notifications.GapBetween, 0.f, 20.f);
        notifications.ProgressBarHeight = std::clamp(notifications.ProgressBarHeight, 1.f, 8.f);
        notifications.BorderAlpha = std::clamp(notifications.BorderAlpha, 0.f, 255.f);
        notifications.FadeSpeed = std::clamp(notifications.FadeSpeed, 1.f, 40.f);
        notifications.TypewriterSpeed = std::clamp(notifications.TypewriterSpeed, 5.f, 120.f);
    }

    // WritePrivateProfileString rewrites the whole file per key (about 30 ms, a hitch).
    static void WriteAll()
    {
        std::string text;
        std::string section;
        Visit([&](const char* name, const char* key, const auto& value) {
            if (section != name)
            {
                text += std::format("{}[{}]\r\n", text.empty() ? "" : "\r\n", name);
                section = name;
            }
            using Type = std::remove_cvref_t<decltype(value)>;
            if constexpr (std::is_same_v<Type, bool>)
                text += std::format("{}={}\r\n", key, value ? 1 : 0);
            else if constexpr (std::is_same_v<Type, int>)
                text += std::format("{}={}\r\n", key, value);
            else
                text += std::format("{}={:.3f}\r\n", key, value);
        });

        std::filesystem::path temp = s_File;
        temp += L".tmp";
        {
            std::ofstream out(temp, std::ios::binary | std::ios::trunc);
            out << text;
            if (!out)
                return;
        }
        if (!MoveFileExW(temp.c_str(), s_File.c_str(), MOVEFILE_REPLACE_EXISTING))
            Log::Warn("Could not save {}", s_File.string());
    }

    void Load(const std::filesystem::path& file)
    {
        std::lock_guard lock(s_Mutex);
        s_File = file;

        s_Defaults.clear();
        Visit([](const char*, const char*, auto& value) { s_Defaults.emplace_back(value); });

        if (std::filesystem::exists(file))
        {
            Visit(Loader{});
            Sanitize();
            Log::Info("Loaded settings from {}", PathToUtf8(file.filename()));
        }
        else
        {
            WriteAll();
            Log::Info("Wrote default settings to {}", PathToUtf8(file.filename()));
        }
    }

    void Save()
    {
        std::lock_guard lock(s_Mutex);
        s_Dirty = false;
        if (!s_File.empty())
            WriteAll();
    }

    void ResetToDefaults()
    {
        {
            std::lock_guard lock(s_Mutex);
            std::size_t index = 0;
            Visit([&index](const char*, const char*, auto& value) {
                using Type = std::remove_reference_t<decltype(value)>;
                if (index < s_Defaults.size())
                    value = std::get<Type>(s_Defaults[index]);
                ++index;
            });
        }
        Save();
    }

    void MarkDirty()
    {
        std::lock_guard lock(s_Mutex);
        s_Dirty = true;
        s_DirtySince = GetTickCount64();
    }

    void SaveIfDirty()
    {
        {
            std::lock_guard lock(s_Mutex);
            if (!s_Dirty || GetTickCount64() - s_DirtySince < SaveDelayMs)
                return;
        }
        Save();
    }
}
