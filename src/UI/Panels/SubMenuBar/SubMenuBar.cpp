#include "Common.hpp"

#include "UI/Panels/SubMenuBar/SubMenuBar.h"

#include "UI/Navigation/SubMenu.h"
#include "UI/Style/Layout.h"
#include "UI/Widgets/Animation/Animation.h"
#include "UI/Widgets/EasyTrainer/EtStyle.h"

namespace Et = Widgets::Et;

namespace UI::Panels
{
    static constexpr float BarHeight = 28.f;
    static constexpr float CharsPerSecond = 70.f;
    static constexpr float AnimSpeed = 16.f;
    static constexpr float CursorBlinkRate = 4.f;

    static std::string s_Shown;
    static std::string s_Target;
    static float s_CharAccum = 0.f;

    static std::string BuildBreadcrumb(float maxWidth)
    {
        const auto& stack = Navigation::g_SubMenu.Stack;
        if (stack.size() <= 1)
            return {};

        std::string full;
        for (std::size_t i = 1; i < stack.size(); ++i)
        {
            if (i > 1)
                full += " / ";
            full += stack[i]->Title;
        }

        if (ImGui::CalcTextSize(full.c_str()).x <= maxWidth)
            return full;
        const std::string prefix = "... ";
        const float budget = maxWidth - ImGui::CalcTextSize(prefix.c_str()).x;
        std::size_t clip = 0;
        while (clip < full.size() && ImGui::CalcTextSize(full.c_str() + clip).x > budget)
            ++clip;
        return prefix + full.substr(clip);
    }

    // one UTF-8 character per step: erase back to the common prefix, then type
    static void StepTypewriter()
    {
        if (s_Target.compare(0, s_Shown.size(), s_Shown) == 0)
        {
            std::size_t next = s_Shown.size() + 1;
            while (next < s_Target.size() && (static_cast<unsigned char>(s_Target[next]) & 0xC0) == 0x80)
                ++next;
            s_Shown = s_Target.substr(0, next);
        }
        else
        {
            std::size_t size = s_Shown.size() - 1;
            while (size > 0 && (static_cast<unsigned char>(s_Shown[size]) & 0xC0) == 0x80)
                --size;
            s_Shown.resize(size);
        }
    }

    void UpdateSubMenuBar()
    {
        const float dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
        s_Target = BuildBreadcrumb(Style::Layout.Width - Style::Layout.Padding * 2.f);

        if (s_Shown == s_Target)
        {
            s_CharAccum = 0.f;
        }
        else
        {
            s_CharAccum += CharsPerSecond * dt;
            while (s_CharAccum >= 1.f && s_Shown != s_Target)
            {
                s_CharAccum -= 1.f;
                StepTypewriter();
            }
        }

        const bool active = !s_Shown.empty() || !s_Target.empty();
        const float wanted = active ? Et::S(BarHeight) : 0.f;
        float& height = Style::Layout.SubMenuBarHeight;
        height = Widgets::Anim::Approach(height, wanted, AnimSpeed, dt);
        if (std::fabs(height - wanted) < 0.5f)
            height = wanted;
    }

    void DrawSubMenuBar()
    {
        const float height = Style::Layout.SubMenuBarHeight;
        if (height < 1.f)
            return;

        const Et::Palette& colors = Et::Colors();
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 pos = ImGui::GetWindowPos();
        const float width = ImGui::GetWindowSize().x;
        const float y = pos.y + Style::Layout.HeaderHeight;
        const float alpha = std::clamp(height / Et::S(BarHeight), 0.f, 1.f);
        const float size = Et::FontSize() * 0.9f;
        const float textX = pos.x + Style::Layout.Padding;
        const float textY = y + (height - size) * 0.5f;

        draw->PushClipRect({ pos.x, y }, { pos.x + width, y + height }, true);
        if (!s_Shown.empty())
            Et::Text(draw, { textX, textY }, Et::ScaleAlpha(colors.text_soft, alpha), s_Shown.c_str(), size);

        const bool typing = s_Shown != s_Target;
        const bool blink = std::fmod(static_cast<float>(ImGui::GetTime()) * CursorBlinkRate, 2.f) < 1.f;
        if (typing || blink)
        {
            const float cursorX = textX + Et::TextSize(s_Shown.c_str(), size).x + Et::S(2.f);
            draw->AddRectFilled({ cursorX, textY }, { cursorX + Et::S(2.f), textY + size }, Et::ScaleAlpha(colors.accent, alpha));
        }
        draw->PopClipRect();

        draw->AddLine({ pos.x, y + height }, { pos.x + width, y + height }, Et::ScaleAlpha(colors.border, alpha), Style::Layout.BorderSize);
    }
}
