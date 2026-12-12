#include "Common.hpp"

#include "UI/Style/Layout.h"

#include "UI/Style/Style.h"
#include "UI/Widgets/Animation/Animation.h"
#include "UI/Widgets/EasyTrainer/EtStyle.h"

namespace Et = Widgets::Et;

namespace UI::Style
{
    LayoutConfig Layout;

    static constexpr float MenuWidth = 400.f;
    static constexpr float FooterHeight = 28.f;
    static constexpr float ListPadding = 6.f;     // Et::BeginList's window padding
    static constexpr float ListResizeSpeed = 18.f;
    static constexpr float Margin = 8.f;          // screen pixels, not scaled

    float ScreenMargin()
    {
        return Margin;
    }

    float RowPitch()
    {
        return Et::S(Et::Layout::OptionHeight + Et::Layout::Spacing);
    }

    float ListHeightForRows(int rows)
    {
        return rows * RowPitch() - Et::S(Et::Layout::Spacing) + Et::S(ListPadding) * 2.f;
    }

    int RowsForListHeight(float height)
    {
        return static_cast<int>(std::lround((height + Et::S(Et::Layout::Spacing) - Et::S(ListPadding) * 2.f) / RowPitch()));
    }

    void UpdatePlacement()
    {
        const ImVec2 screen = ImGui::GetIO().DisplaySize;

        Layout.Padding = Et::S(Et::Layout::Padding);
        Layout.Rounding = Et::S(Et::Layout::Rounding);
        Layout.HeaderHeight = Et::S(Et::Layout::HeaderHeight);
        Layout.FooterHeight = Et::S(FooterHeight);
        Layout.Width = std::min(Et::S(MenuWidth), screen.x - Margin * 2.f);

        Layout.X = g_MenuX >= 0.f ? std::round(g_MenuX * screen.x) : std::max(std::round(screen.x * 0.04f), Margin);
        Layout.Y = g_MenuY >= 0.f ? std::round(g_MenuY * screen.y) : std::max(std::round(screen.y * 0.12f), Margin);
        Layout.X = std::clamp(Layout.X, Margin, std::max(Margin, screen.x - Margin - Layout.Width));
    }

    void UpdateLayout(int rows)
    {
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const float chrome = Layout.HeaderHeight + Layout.SubMenuBarHeight + Layout.FooterHeight;

        const int visible = g_MenuRows > 0 ? std::clamp(g_MenuRows, MinMenuRows, MaxMenuRows) : std::clamp(rows, 1, MaxVisibleRows);
        const float fits = screen.y - Margin * 2.f - chrome;
        const float wanted = std::min(ListHeightForRows(visible), std::max(fits, RowPitch()));
        Layout.ListHeight = Widgets::Anim::Approach(Layout.ListHeight, wanted, ListResizeSpeed, std::min(ImGui::GetIO().DeltaTime, 0.1f));
        if (std::fabs(Layout.ListHeight - wanted) < 0.5f)
            Layout.ListHeight = wanted;

        Layout.Height = chrome + Layout.ListHeight;

        Layout.Y = std::clamp(Layout.Y, Margin, std::max(Margin, screen.y - Margin - Layout.Height));
    }

    void ResetMenuPlacement()
    {
        g_MenuX = -1.f;
        g_MenuY = -1.f;
        g_MenuRows = 0;
        g_MenuScale = 1.f;
    }
}
