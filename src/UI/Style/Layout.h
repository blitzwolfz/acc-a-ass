#pragma once

namespace UI::Style
{
    struct LayoutConfig
    {
        float X = 0.f;
        float Y = 0.f;
        float Width = 0.f;
        float Height = 0.f;

        float HeaderHeight = 0.f;
        float SubMenuBarHeight = 0.f;
        float ListHeight = 0.f;
        float FooterHeight = 0.f;

        float Padding = 0.f;
        float Rounding = 0.f;
        float BorderSize = 1.f;
    };

    inline constexpr int MaxVisibleRows = 11;
    inline constexpr int MinMenuRows = 3;
    inline constexpr int MaxMenuRows = 30;

    // [Menu] in the ini: fractions of the screen, below 0 = default spot
    inline float g_MenuX = -1.f;
    inline float g_MenuY = -1.f;
    inline int g_MenuRows = 0; // 0 = fit the page
    inline bool g_LockMenu = false;

    extern LayoutConfig Layout;

    // every frame, open or not, inside a MenuFont
    void UpdatePlacement();

    void UpdateLayout(int rows);

    float RowPitch();
    int RowsForListHeight(float height);
    float ListHeightForRows(int rows);

    float ScreenMargin();

    void ResetMenuPlacement();
}
