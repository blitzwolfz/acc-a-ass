#include "Common.hpp"

#include "UI/Panels/Tip/Tip.h"

#include "UI/Style/Layout.h"
#include "UI/Style/Style.h"
#include "UI/Widgets/Animation/Animation.h"
#include "UI/Widgets/EasyTrainer/EtStyle.h"

namespace Et = Widgets::Et;

namespace UI::Panels
{
    static constexpr float TypewriterSpeed = 140.f; // characters per second
    static constexpr float FadeSpeed = 14.f;
    static constexpr float FadeOutDelay = 0.15f;
    static constexpr float GapFromMenu = 6.f;
    static constexpr float PaddingX = 12.f;
    static constexpr float PaddingY = 9.f;

    static std::string s_Tip;
    static std::string s_Requested;
    static float s_TypedFor = 0.f;
    static float s_SinceRequest = 0.f;
    static float s_Alpha = 0.f;

    void SetTip(const char* tip)
    {
        if (tip && tip[0] != '\0')
            s_Requested = tip;
    }

    void DrawTip()
    {
        const float dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
        if (!s_Requested.empty())
        {
            if (s_Requested != s_Tip)
            {
                s_Tip = s_Requested;
                s_TypedFor = 0.f;
            }
            s_SinceRequest = 0.f;
        }
        else
        {
            s_SinceRequest += dt;
        }
        s_Requested.clear();

        const bool show = s_SinceRequest < FadeOutDelay && !s_Tip.empty();
        s_Alpha = Widgets::Anim::Approach(s_Alpha, show ? 1.f : 0.f, FadeSpeed, dt);
        if (s_Alpha < 0.01f)
        {
            if (!show)
                s_Tip.clear();
            return;
        }
        s_TypedFor += dt;

        const Et::Palette& colors = Et::Colors();
        const float padX = Et::S(PaddingX);
        const float padY = Et::S(PaddingY);
        const float width = Style::Layout.Width;
        const float wrap = width - padX * 2.f;
        const float fontSize = Et::FontSize() * 0.92f;
        ImFont* font = ImGui::GetFont();

        const ImVec2 full = font->CalcTextSizeA(fontSize, FLT_MAX, wrap, s_Tip.c_str());
        const float height = full.y + padY * 2.f;
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const float below = Style::Layout.Y + Style::Layout.Height + Et::S(GapFromMenu);
        const ImVec2 p0 = { Style::Layout.X, below + height <= screen.y ? below : Style::Layout.Y - height - Et::S(GapFromMenu) };
        const ImVec2 p1 = { p0.x + width, p0.y + height };

        ImDrawList* draw = ImGui::GetForegroundDrawList();
        const float rounding = Style::Layout.Rounding;
        draw->AddRectFilled(p0, p1, Et::ScaleAlpha(colors.background, Style::g_MenuOpacity * s_Alpha), rounding);
        draw->AddRect(p0, p1, Et::ScaleAlpha(colors.border, s_Alpha), rounding, Style::Layout.BorderSize);

        const int length = Widgets::Anim::TypewriterLength(s_Tip.c_str(), s_TypedFor, TypewriterSpeed);
        draw->AddText(font, fontSize, { p0.x + padX, p0.y + padY }, Et::ScaleAlpha(colors.text_soft, s_Alpha), s_Tip.c_str(),
            s_Tip.c_str() + length, wrap);
    }
}
