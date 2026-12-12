#include "Common.hpp"

#include "UI/Panels/Header/Header.h"

#include "UI/Style/Layout.h"
#include "UI/Style/Style.h"
#include "UI/Widgets/EasyTrainer/EtStyle.h"

namespace Et = Widgets::Et;

namespace UI::Panels
{
    static constexpr const char* Title = EASY_AIM_NAME;
    static constexpr float TitleScale = 1.2f;

    void DrawHeader()
    {
        const Et::Palette& colors = Et::Colors();
        const ImVec2 pos = ImGui::GetWindowPos();
        const ImVec2 size = ImGui::GetWindowSize();
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const float height = Style::Layout.HeaderHeight;
        const float padding = Style::Layout.Padding;
        const ImVec2 headerMax = { pos.x + size.x, pos.y + height };

        draw->AddRectFilled(pos, headerMax, Et::ScaleAlpha(colors.background_light, Style::g_MenuOpacity), Style::Layout.Rounding,
            ImDrawFlags_RoundTop);

        const float titleSize = Et::FontSize() * TitleScale;
        const ImVec2 titleExtent = Et::TextSize(Title, titleSize);
        Et::Text(draw, { pos.x + padding, pos.y + (height - titleExtent.y) * 0.5f }, colors.text, Title, titleSize);

        draw->AddLine({ pos.x, headerMax.y }, headerMax, colors.border, Style::Layout.BorderSize);
    }
}
