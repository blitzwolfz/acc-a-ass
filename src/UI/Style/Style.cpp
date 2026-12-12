#include "Common.hpp"

#include "UI/Style/Style.h"

#include "UI/Widgets/EasyTrainer/EtStyle.h"

namespace UI::Style
{
    static constexpr float BaseFontSize = 17.f; // at 1080p, Text Size 1.0
    static constexpr float MinFontSize = 11.f;
    static constexpr float MaxFontSize = 48.f;
    static constexpr float MaxMenuFontSize = 72.f;

    static int s_AppliedTheme = -1;

    void Apply()
    {
        // SetPalette starts a color transition, so only on a change
        if (g_Theme != s_AppliedTheme)
        {
            Widgets::Et::SetPalette(g_Theme);
            s_AppliedTheme = g_Theme;
        }
        Widgets::Et::SetOpacity(1.f);
        Widgets::Et::UpdatePalette();

        const float height = std::max(ImGui::GetIO().DisplaySize.y, 480.f);
        const float fontSize = std::clamp(std::round(BaseFontSize * height / 1080.f * g_TextScale), MinFontSize, MaxFontSize);
        ImGuiStyle& style = ImGui::GetStyle();
        if (style.FontSizeBase != fontSize)
        {
            style.FontSizeBase = fontSize;
            style._NextFrameFontSizeBase = fontSize;
        }
    }

    float MenuFontSize()
    {
        const float scale = std::clamp(g_MenuScale, MinMenuScale, MaxMenuScale);
        return std::clamp(std::round(ImGui::GetStyle().FontSizeBase * scale), MinFontSize, MaxMenuFontSize);
    }

    MenuFont::MenuFont()
    {
        ImGui::PushFont(nullptr, MenuFontSize());
    }

    MenuFont::~MenuFont()
    {
        ImGui::PopFont();
    }
}
