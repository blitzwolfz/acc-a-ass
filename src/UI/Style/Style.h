#pragma once

namespace UI::Style
{
    inline int g_Theme = 0;
    inline float g_MenuOpacity = 0.92f;
    inline float g_TextScale = 1.f; // Text Size
    inline float g_MenuScale = 1.f; // Menu Size, on top of Text Size

    inline constexpr float MinMenuScale = 0.6f;
    inline constexpr float MaxMenuScale = 2.f;

    void Apply();

    // whole pixels, so a drag doesn't bake a font per frame
    float MenuFontSize();

    struct MenuFont
    {
        MenuFont();
        ~MenuFont();
        MenuFont(const MenuFont&) = delete;
        MenuFont& operator=(const MenuFont&) = delete;
    };
}
