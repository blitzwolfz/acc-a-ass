#include "Common.hpp"

#include "UI/Panels/Footer/Footer.h"

#include "UI/Panels/Resize/Resize.h"
#include "UI/Style/Layout.h"
#include "UI/Style/Style.h"
#include "UI/Widgets/EasyTrainer/EtMenu.h"
#include "UI/Widgets/EasyTrainer/EtStyle.h"

namespace Et = Widgets::Et;

namespace UI::Panels
{
    static constexpr float TextScale = 0.85f;
    static constexpr float GripRoom = 12.f;

    void DrawFooter()
    {
        const Et::Palette& colors = Et::Colors();
        const ImVec2 pos = ImGui::GetWindowPos();
        const ImVec2 size = ImGui::GetWindowSize();
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const float y = pos.y + size.y - Style::Layout.FooterHeight;

        draw->AddRectFilled({ pos.x, y }, { pos.x + size.x, pos.y + size.y }, Et::ScaleAlpha(colors.background_light, Style::g_MenuOpacity),
            Style::Layout.Rounding, ImDrawFlags_RoundBottom);
        draw->AddLine({ pos.x, y }, { pos.x + size.x, y }, colors.border, Style::Layout.BorderSize);

        const float textSize = Et::FontSize() * TextScale;
        const float textY = y + (Style::Layout.FooterHeight - textSize) * 0.5f;
        const float right = pos.x + size.x - Style::Layout.Padding - Et::S(GripRoom) * Panels::ResizeGripAlpha();

        const Panels::ResizeDrag drag = Panels::CurrentResizeDrag();
        if (drag != Panels::ResizeDrag::None && drag != Panels::ResizeDrag::Move)
        {
            char scale[32];
            std::snprintf(scale, sizeof(scale), "Menu Size %.0f%%", Style::g_MenuScale * 100.f);
            char rows[32];
            if (Style::g_MenuRows > 0)
                std::snprintf(rows, sizeof(rows), "%d Rows", Style::g_MenuRows);
            else
                std::snprintf(rows, sizeof(rows), "Fits The Page");
            Et::Text(draw, { pos.x + Style::Layout.Padding, textY }, colors.text_soft, scale, textSize);
            Et::Text(draw, { right - Et::TextSize(rows, textSize).x, textY }, colors.text_soft, rows, textSize);
            return;
        }

        Et::Text(draw, { pos.x + Style::Layout.Padding, textY }, colors.text_disabled, EASY_AIM_VERSION, textSize);

        // from the list that just ended; Breaks don't count
        const Et::ListInfo list = Et::LastListInfo();
        char navigation[32];
        std::snprintf(navigation, sizeof(navigation), "%d / %d", list.current, list.total);
        const float navigationWidth = Et::TextSize(navigation, textSize).x;
        Et::Text(draw, { right - navigationWidth, textY }, colors.text_disabled, navigation, textSize);
    }
}
