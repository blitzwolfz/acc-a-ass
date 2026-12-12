#include "Panel.h"

#include "Mod.h"
#include "Renderer.h"

#include <imgui.h>
#include <shellapi.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fstream>
#include <string>
#include <vector>

namespace Kit::Panel
{
    namespace fs = std::filesystem;

    struct Background
    {
        std::string Name;
        ImU32 SkyTop = 0;
        ImU32 SkyBottom = 0;
        ImU32 GroundTop = 0;
        ImU32 GroundBottom = 0;
        fs::path Image;
        Renderer::Texture Texture;
        bool Failed = false;
    };

    static HWND s_Window = nullptr;
    static std::vector<Background> s_Backgrounds;
    static int s_Background = 0;
    static bool s_ShowPanel = true;
    static bool s_ShowFigures = true;
    static bool s_ShowCrosshair = true;
    static bool s_Aiming = false;
    static std::string s_WantedBackground;

    static fs::path ConfigPath()
    {
        return Mod::Folder() / L"UITestKit.cfg";
    }

    static void SaveConfig()
    {
        std::ofstream file(ConfigPath());
        file << "background=" << s_Backgrounds[s_Background].Name << "\n";
        file << "auto_reload=" << (Mod::g_AutoReload ? 1 : 0) << "\n";
        file << "figures=" << (s_ShowFigures ? 1 : 0) << "\n";
        file << "crosshair=" << (s_ShowCrosshair ? 1 : 0) << "\n";
        file << "panel=" << (s_ShowPanel ? 1 : 0) << "\n";
    }

    static void LoadConfig()
    {
        std::ifstream file(ConfigPath());
        std::string line;
        while (std::getline(file, line))
        {
            const size_t equals = line.find('=');
            if (equals == std::string::npos)
                continue;
            const std::string key = line.substr(0, equals);
            const std::string value = line.substr(equals + 1);
            if (key == "background")
                s_WantedBackground = value;
            else if (key == "auto_reload")
                Mod::g_AutoReload = value == "1";
            else if (key == "figures")
                s_ShowFigures = value == "1";
            else if (key == "crosshair")
                s_ShowCrosshair = value == "1";
            else if (key == "panel")
                s_ShowPanel = value == "1";
        }
    }

    static std::vector<fs::path> BackgroundFolders()
    {
        const fs::path kit = Mod::Folder();
        return { kit / L"backgrounds", kit.parent_path().parent_path().parent_path() / L"tools" / L"UITestKit" / L"backgrounds" };
    }

    static void ScanBackgrounds()
    {
        const std::string current = s_Backgrounds.empty() ? s_WantedBackground : s_Backgrounds[s_Background].Name;
        for (Background& background : s_Backgrounds)
            Renderer::FreeTexture(background.Texture);
        s_Backgrounds.clear();

        s_Backgrounds.push_back({ "Dusk", IM_COL32(38, 42, 70, 255), IM_COL32(214, 140, 90, 255), IM_COL32(92, 70, 48, 255), IM_COL32(40, 30, 22, 255) });
        s_Backgrounds.push_back({ "Noon (bright)", IM_COL32(110, 160, 220, 255), IM_COL32(215, 228, 240, 255), IM_COL32(214, 180, 130, 255),
            IM_COL32(170, 130, 85, 255) });
        s_Backgrounds.push_back({ "Snow (brightest)", IM_COL32(196, 212, 228, 255), IM_COL32(240, 244, 248, 255), IM_COL32(246, 248, 250, 255),
            IM_COL32(210, 218, 226, 255) });
        s_Backgrounds.push_back({ "Forest", IM_COL32(110, 140, 160, 255), IM_COL32(190, 200, 190, 255), IM_COL32(56, 80, 44, 255),
            IM_COL32(28, 40, 24, 255) });
        s_Backgrounds.push_back({ "Night", IM_COL32(8, 12, 24, 255), IM_COL32(30, 36, 60, 255), IM_COL32(20, 22, 26, 255), IM_COL32(8, 8, 10, 255) });

        for (const fs::path& folder : BackgroundFolders())
        {
            std::error_code error;
            for (const fs::directory_entry& entry : fs::directory_iterator(folder, error))
            {
                std::wstring extension = entry.path().extension().wstring();
                std::transform(extension.begin(), extension.end(), extension.begin(), ::towlower);
                if (extension != L".png" && extension != L".jpg" && extension != L".jpeg" && extension != L".bmp")
                    continue;
                Background background;
                background.Name = entry.path().filename().string();
                background.Image = entry.path();
                const bool known = std::any_of(s_Backgrounds.begin(), s_Backgrounds.end(), [&](const Background& b) { return b.Name == background.Name; });
                if (!known)
                    s_Backgrounds.push_back(background);
            }
        }

        s_Background = 0;
        for (int i = 0; i < static_cast<int>(s_Backgrounds.size()); ++i)
            if (s_Backgrounds[i].Name == current)
                s_Background = i;
    }

    void Initialize(HWND window)
    {
        s_Window = window;
        LoadConfig();
        ScanBackgrounds();
    }

    void Shutdown()
    {
        if (!s_Backgrounds.empty())
            SaveConfig();
    }

    static void SetClientSize(int width, int height)
    {
        if (IsZoomed(s_Window))
            ShowWindow(s_Window, SW_RESTORE);
        RECT rect = { 0, 0, width, height };
        AdjustWindowRectEx(&rect, static_cast<DWORD>(GetWindowLongPtrW(s_Window, GWL_STYLE)), FALSE,
            static_cast<DWORD>(GetWindowLongPtrW(s_Window, GWL_EXSTYLE)));
        SetWindowPos(s_Window, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top, SWP_NOMOVE | SWP_NOZORDER);
    }

    static void DrawBackground(ImDrawList* draw, ImVec2 size)
    {
        Background& background = s_Backgrounds[s_Background];
        if (!background.Image.empty())
        {
            if (!background.Texture.Resource && !background.Failed)
            {
                background.Texture = Renderer::LoadTexture(background.Image);
                background.Failed = !background.Texture.Resource;
            }
            if (background.Texture.Resource)
            {
                // Cover the window: crop the sides or the top and bottom.
                const float imageAspect = static_cast<float>(background.Texture.Width) / static_cast<float>(background.Texture.Height);
                const float screenAspect = size.x / std::max(size.y, 1.f);
                ImVec2 uv0 = { 0.f, 0.f };
                ImVec2 uv1 = { 1.f, 1.f };
                if (imageAspect > screenAspect)
                {
                    const float visible = screenAspect / imageAspect;
                    uv0.x = (1.f - visible) * 0.5f;
                    uv1.x = 1.f - uv0.x;
                }
                else
                {
                    const float visible = imageAspect / screenAspect;
                    uv0.y = (1.f - visible) * 0.5f;
                    uv1.y = 1.f - uv0.y;
                }
                draw->AddImage(background.Texture.Id, { 0.f, 0.f }, size, uv0, uv1);
                return;
            }
        }

        const float horizon = std::floor(size.y * 0.56f);
        draw->AddRectFilledMultiColor({ 0.f, 0.f }, { size.x, horizon }, background.SkyTop, background.SkyTop, background.SkyBottom,
            background.SkyBottom);
        draw->AddRectFilledMultiColor({ 0.f, horizon }, size, background.GroundTop, background.GroundTop, background.GroundBottom,
            background.GroundBottom);
    }

    static void DrawFigures(ImDrawList* draw, ImVec2 size)
    {
        for (const int ped : { 100, 101 })
        {
            float feetX = 0.f, feetY = 0.f, headX = 0.f, headY = 0.f;
            if (!Mod::ProjectPed(ped, feetX, feetY, headX, headY))
                continue;
            const ImVec2 feet = { feetX * size.x, feetY * size.y };
            const ImVec2 head = { headX * size.x, headY * size.y };
            const float height = feet.y - head.y;
            if (height < 2.f)
                continue;
            const float width = height * 0.26f;
            const ImU32 body = IM_COL32(24, 22, 26, 235);
            const ImU32 rim = IM_COL32(255, 255, 255, 50);
            if (Mod::IsDead(ped))
            {
                const ImVec2 min = { feet.x - height * 0.5f, feet.y - width * 0.6f };
                const ImVec2 max = { feet.x + height * 0.5f, feet.y };
                draw->AddRectFilled(min, max, IM_COL32(24, 22, 26, 160), width * 0.3f);
                continue;
            }
            const float headRadius = width * 0.42f;
            const ImVec2 bodyMin = { feet.x - width * 0.5f, head.y + headRadius * 2.1f };
            draw->AddRectFilled(bodyMin, { feet.x + width * 0.5f, feet.y }, body, width * 0.35f);
            draw->AddRect(bodyMin, { feet.x + width * 0.5f, feet.y }, rim, width * 0.35f);
            draw->AddCircleFilled({ head.x, head.y + headRadius }, headRadius, body);
            draw->AddCircle({ head.x, head.y + headRadius }, headRadius, rim);
        }
    }

    static void DrawCrosshair(ImDrawList* draw, ImVec2 size)
    {
        const ImVec2 center = { std::floor(size.x * 0.5f), std::floor(size.y * 0.5f) };
        draw->AddCircleFilled(center, 3.f, IM_COL32(0, 0, 0, 120));
        draw->AddCircleFilled(center, 2.f, IM_COL32(255, 255, 255, 230));
    }

    static void OpenPath(const fs::path& path)
    {
        ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }

    static void DrawPanel()
    {
        if (!s_ShowPanel)
            return;
        ImGuiIO& io = ImGui::GetIO();
        const float width = 330.f;
        ImGui::SetNextWindowPos({ io.DisplaySize.x - width - 16.f, 110.f }, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints({ width, 0.f }, { width, FLT_MAX });
        if (!ImGui::Begin("UI Test Kit", &s_ShowPanel, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::End();
            return;
        }
        const ImVec2 position = ImGui::GetWindowPos();
        const ImVec2 size = ImGui::GetWindowSize();
        const ImVec2 clamped = { std::clamp(position.x, 0.f, std::max(0.f, io.DisplaySize.x - size.x)),
            std::clamp(position.y, 0.f, std::max(0.f, io.DisplaySize.y - size.y)) };
        if (clamped.x != position.x || clamped.y != position.y)
            ImGui::SetWindowPos(clamped);
        ImGui::PushTextWrapPos(0.f);

        ImGui::TextDisabled("F1 hides this panel. Your keys and controller go to the mod.");

        ImGui::SeparatorText("Mod");
        ImGui::TextWrapped("%s", Mod::Status().c_str());
        ImGui::BeginDisabled(Mod::IsBusy());
        if (ImGui::Button("Reload (F5)"))
            Mod::Reload();
        ImGui::SameLine();
        if (Mod::IsLoaded())
        {
            if (ImGui::Button("Unload"))
                Mod::Unload();
        }
        else if (ImGui::Button("Load"))
        {
            Mod::Reload();
        }
        ImGui::EndDisabled();
        if (ImGui::Checkbox("Reload when a new build lands", &Mod::g_AutoReload))
            SaveConfig();
        if (ImGui::Button("Open log"))
            OpenPath(Mod::Folder() / L"EasyAimAssist.log");
        ImGui::SameLine();
        if (ImGui::Button("Open ini"))
            OpenPath(Mod::Folder() / L"EasyAimAssist.ini");
        ImGui::SameLine();
        if (ImGui::Button("Open folder"))
            OpenPath(Mod::Folder());

        ImGui::SeparatorText("Game");
        ImGui::Checkbox("Aiming", &s_Aiming);
        ImGui::SameLine();
        ImGui::TextDisabled("(or hold right mouse)");
        bool down100 = Mod::IsDead(100);
        if (ImGui::Checkbox("Running enemy down", &down100))
            Mod::SetDead(100, down100);
        bool down101 = Mod::IsDead(101);
        if (ImGui::Checkbox("Standing enemy down", &down101))
            Mod::SetDead(101, down101);
        if (ImGui::Button("Reset camera"))
            Mod::ResetCamera();

        ImGui::SeparatorText("Screen");
        ImGui::SetNextItemWidth(165.f);
        if (ImGui::BeginCombo("Background", s_Backgrounds[s_Background].Name.c_str()))
        {
            for (int i = 0; i < static_cast<int>(s_Backgrounds.size()); ++i)
            {
                if (ImGui::Selectable(s_Backgrounds[i].Name.c_str(), i == s_Background))
                {
                    s_Background = i;
                    SaveConfig();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("Rescan"))
            ScanBackgrounds();
        if (s_Backgrounds[s_Background].Failed)
            ImGui::TextColored({ 1.f, 0.5f, 0.4f, 1.f }, "Couldn't open that image.");
        ImGui::TextDisabled("Put game screenshots (.png .jpg) in tools\\UITestKit\\backgrounds to see the menu over the real game.");

        const struct
        {
            const char* Label;
            int Width;
            int Height;
        } sizes[] = { { "720p", 1280, 720 }, { "900p", 1600, 900 }, { "1080p", 1920, 1080 }, { "1440p", 2560, 1440 } };
        for (const auto& size : sizes)
        {
            if (ImGui::Button(size.Label))
                SetClientSize(size.Width, size.Height);
            ImGui::SameLine();
        }
        if (ImGui::Button("Max"))
            ShowWindow(s_Window, SW_MAXIMIZE);
        ImGui::Text("Window: %.0f x %.0f", io.DisplaySize.x, io.DisplaySize.y);

        if (ImGui::Checkbox("Figures", &s_ShowFigures))
            SaveConfig();
        ImGui::SameLine();
        if (ImGui::Checkbox("Crosshair", &s_ShowCrosshair))
            SaveConfig();
        ImGui::PopTextWrapPos();
        ImGui::End();

        if (!s_ShowPanel)
            SaveConfig();
    }

    void Draw()
    {
        ImGuiIO& io = ImGui::GetIO();
        ImDrawList* draw = ImGui::GetBackgroundDrawList();
        DrawBackground(draw, io.DisplaySize);
        if (s_ShowFigures)
            DrawFigures(draw, io.DisplaySize);
        if (s_ShowCrosshair)
            DrawCrosshair(draw, io.DisplaySize);
        DrawPanel();

        // Right mouse aims only when the press started over the scene, not the panel.
        static bool holding = false;
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && !io.WantCaptureMouse)
            holding = true;
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Right))
            holding = false;
        Mod::SetAiming(s_Aiming || holding);
    }

    bool HandleKey(WPARAM key)
    {
        if (key == VK_F1)
        {
            s_ShowPanel = !s_ShowPanel;
            SaveConfig();
            return true;
        }
        if (key == VK_F5)
        {
            Mod::Reload();
            return true;
        }
        return false;
    }
}
