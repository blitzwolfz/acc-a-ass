#include "Common.hpp"

#include "UI/Panels/Resize/Resize.h"

#include "UI/Render.h"
#include "UI/Style/Layout.h"
#include "UI/Style/Style.h"
#include "UI/Widgets/Animation/Animation.h"
#include "UI/Widgets/EasyTrainer/EtMenu.h"
#include "UI/Widgets/EasyTrainer/EtStyle.h"
#include "Utils/Logger/Logger.hpp"
#include "Utils/Settings/Settings.h"

namespace Et = Widgets::Et;

namespace UI::Panels
{
    using Drag = ResizeDrag;

    static constexpr float EdgeInside = 4.f;
    static constexpr float EdgeOutside = 7.f;
    static constexpr float GripSize = 15.f;
    static constexpr float GripInset = 4.f;
    static constexpr float SnapDistance = 14.f; // screen pixels, not scaled
    static constexpr float FadeSpeed = 14.f;
    static constexpr float HoverSpeed = 16.f;

    struct ResizeState
    {
        Drag Hovered = Drag::None;
        Drag Active = Drag::None;
        bool HoveredFooter = false;

        ImVec2 MouseStart{};
        ImVec2 PosStart{};
        ImVec2 SizeStart{};
        float ScaleStart = 1.f;
        int RowsStart = 0;
        float XStart = -1.f;
        float YStart = -1.f;

        float GripAlpha = 0.f;
        float Light[5] = {}; // indexed by Drag
    };

    static ResizeState s_Resize;

    static bool Allowed()
    {
        return IsMouseModeActive() && !Style::g_LockMenu && !Et::IsDropdownOpen() && !Et::IsCapturing();
    }

    static Drag HitTest(ImVec2 mouse, ImVec2 min, ImVec2 max, bool& footer)
    {
        const float inside = Et::S(EdgeInside);
        const float outside = Et::S(EdgeOutside);
        const float grip = Et::S(GripSize);
        const float rounding = Style::Layout.Rounding;
        footer = false;

        if (mouse.x >= max.x - grip && mouse.x <= max.x + outside && mouse.y >= max.y - grip && mouse.y <= max.y + outside)
            return Drag::Corner;
        if (mouse.x >= max.x - inside && mouse.x <= max.x + outside && mouse.y >= min.y + rounding && mouse.y <= max.y)
            return Drag::Width;
        if (mouse.y >= max.y - inside && mouse.y <= max.y + outside && mouse.x >= min.x + rounding && mouse.x <= max.x)
            return Drag::Height;
        if (mouse.x < min.x || mouse.x > max.x)
            return Drag::None;

        const float top = min.y + Style::Layout.HeaderHeight + Style::Layout.SubMenuBarHeight;
        if (mouse.y >= min.y && mouse.y <= top)
            return Drag::Move;
        if (mouse.y >= max.y - Style::Layout.FooterHeight && mouse.y <= max.y)
        {
            footer = true;
            return Drag::Move;
        }
        return Drag::None;
    }

    static float Snap(float position, float size, float screen, float margin)
    {
        const float snap = SnapDistance;
        if (std::fabs(position - margin) < snap)
            return margin;
        if (std::fabs(position + size - (screen - margin)) < snap)
            return screen - margin - size;
        if (std::fabs(position + size * 0.5f - screen * 0.5f) < snap)
            return std::round(screen * 0.5f - size * 0.5f);
        return position;
    }

    static void ApplyMove(ImVec2 delta)
    {
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const float margin = Style::ScreenMargin();
        const float width = Style::Layout.Width;
        const float height = Style::Layout.Height;

        float x = Snap(s_Resize.PosStart.x + delta.x, width, screen.x, margin);
        float y = Snap(s_Resize.PosStart.y + delta.y, height, screen.y, margin);
        x = std::clamp(x, margin, std::max(margin, screen.x - margin - width));
        y = std::clamp(y, margin, std::max(margin, screen.y - margin - height));
        Style::g_MenuX = x / std::max(screen.x, 1.f);
        Style::g_MenuY = y / std::max(screen.y, 1.f);
    }

    static void ApplyWidth(ImVec2 delta)
    {
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const float startWidth = std::max(s_Resize.SizeStart.x, 1.f);
        const float room = screen.x - Style::ScreenMargin() - s_Resize.PosStart.x;
        const float width = std::min(startWidth + delta.x, room);
        const float scale = std::clamp(s_Resize.ScaleStart * width / startWidth, Style::MinMenuScale, Style::MaxMenuScale);
        Style::g_MenuScale = std::round(scale * 100.f) / 100.f;
    }

    // from this frame's layout, so a corner drag (which also scales) gets the right rows
    static void ApplyHeight(ImVec2 delta)
    {
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const float chrome = Style::Layout.HeaderHeight + Style::Layout.SubMenuBarHeight + Style::Layout.FooterHeight;
        const float bottom = s_Resize.PosStart.y + s_Resize.SizeStart.y + delta.y;
        const float list = bottom - Style::Layout.Y - chrome;
        const int fit = Style::RowsForListHeight(screen.y - Style::ScreenMargin() - Style::Layout.Y - chrome);
        const int rows = std::clamp(Style::RowsForListHeight(list), Style::MinMenuRows, std::max(Style::MinMenuRows, std::min(fit, Style::MaxMenuRows)));
        Style::g_MenuRows = rows;
    }

    static void Finish()
    {
        const Drag drag = s_Resize.Active;
        s_Resize.Active = Drag::None;
        if (drag == Drag::Move)
        {
            if (Style::g_MenuX != s_Resize.XStart || Style::g_MenuY != s_Resize.YStart)
            {
                Settings::MarkDirty();
                Log::Info("Menu moved to {:.0f}%, {:.0f}% of the screen", Style::g_MenuX * 100.f, Style::g_MenuY * 100.f);
            }
        }
        else if (drag != Drag::None)
        {
            if (Style::g_MenuScale != s_Resize.ScaleStart || Style::g_MenuRows != s_Resize.RowsStart)
            {
                Settings::MarkDirty();
                Log::Info("Menu resized: Menu Size {:.0f}%, {}", Style::g_MenuScale * 100.f,
                    Style::g_MenuRows > 0 ? std::format("{} rows", Style::g_MenuRows) : std::string("fits each page"));
            }
        }
    }

    bool UpdateResize(ImVec2 min, ImVec2 max)
    {
        if (!Allowed())
        {
            CancelResize();
            s_Resize.Hovered = Drag::None;
            return false;
        }

        const ImVec2 mouse = ImGui::GetIO().MousePos;
        if (s_Resize.Active != Drag::None)
        {
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
            {
                Finish();
                return true;
            }
            const ImVec2 delta = { mouse.x - s_Resize.MouseStart.x, mouse.y - s_Resize.MouseStart.y };
            switch (s_Resize.Active)
            {
            case Drag::Move: ApplyMove(delta); break;
            case Drag::Width: ApplyWidth(delta); break;
            case Drag::Height: ApplyHeight(delta); break;
            case Drag::Corner: ApplyWidth(delta); ApplyHeight(delta); break;
            default: break;
            }
            return true;
        }

        // a press that started on a row and slid onto a handle stays the row's
        const bool down = ImGui::IsMouseDown(ImGuiMouseButton_Left);
        const bool clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        bool footer = false;
        const Drag hit = HitTest(mouse, min, max, footer);
        s_Resize.Hovered = !down || clicked ? hit : Drag::None;
        s_Resize.HoveredFooter = footer;
        if (!clicked || hit == Drag::None)
            return s_Resize.Hovered != Drag::None;

        if (hit == Drag::Corner && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            if (Style::g_MenuRows != 0)
            {
                Style::g_MenuRows = 0;
                Settings::MarkDirty();
                Log::Info("Menu fits each page again");
            }
            return true;
        }

        s_Resize.Active = hit;
        s_Resize.MouseStart = mouse;
        s_Resize.PosStart = min;
        s_Resize.SizeStart = { max.x - min.x, max.y - min.y };
        s_Resize.ScaleStart = Style::g_MenuScale;
        s_Resize.RowsStart = Style::g_MenuRows;
        s_Resize.XStart = Style::g_MenuX;
        s_Resize.YStart = Style::g_MenuY;
        return true;
    }

    void DrawResize(ImDrawList* draw, ImVec2 min, ImVec2 max)
    {
        const float dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
        s_Resize.GripAlpha = Widgets::Anim::Approach(s_Resize.GripAlpha, Allowed() ? 1.f : 0.f, FadeSpeed, dt);
        const Drag lit = s_Resize.Active != Drag::None ? s_Resize.Active : s_Resize.Hovered;
        for (int i = 0; i < 5; ++i)
            s_Resize.Light[i] = Widgets::Anim::Approach(s_Resize.Light[i], static_cast<int>(lit) == i ? 1.f : 0.f, HoverSpeed, dt);
        if (s_Resize.GripAlpha < 0.01f)
            return;

        const Et::Palette& colors = Et::Colors();
        const float alpha = s_Resize.GripAlpha;
        const float rounding = Style::Layout.Rounding;
        const float border = Style::Layout.BorderSize;

        const float move = s_Resize.Light[static_cast<int>(Drag::Move)] * alpha;
        if (move > 0.01f)
        {
            if (s_Resize.HoveredFooter)
                draw->AddRectFilled({ min.x, max.y - Style::Layout.FooterHeight }, max, Et::Overlay(static_cast<int>(10.f * move)), rounding,
                    ImDrawFlags_RoundBottom);
            else
                draw->AddRectFilled(min, { max.x, min.y + Style::Layout.HeaderHeight + Style::Layout.SubMenuBarHeight },
                    Et::Overlay(static_cast<int>(10.f * move)), rounding, ImDrawFlags_RoundTop);
        }

        const float corner = s_Resize.Light[static_cast<int>(Drag::Corner)];
        const float right = std::max(s_Resize.Light[static_cast<int>(Drag::Width)], corner) * alpha;
        const float bottom = std::max(s_Resize.Light[static_cast<int>(Drag::Height)], corner) * alpha;
        const float thickness = std::max(border, Et::S(1.5f));
        if (right > 0.01f)
            draw->AddLine({ max.x - thickness * 0.5f, min.y + rounding }, { max.x - thickness * 0.5f, max.y - rounding },
                Et::ScaleAlpha(colors.accent, right), thickness);
        if (bottom > 0.01f)
            draw->AddLine({ min.x + rounding, max.y - thickness * 0.5f }, { max.x - rounding, max.y - thickness * 0.5f },
                Et::ScaleAlpha(colors.accent, bottom), thickness);

        const ImU32 grip = Et::LerpColor(Et::ScaleAlpha(colors.text_disabled, 0.7f * alpha), Et::ScaleAlpha(colors.accent, alpha), corner);
        const ImVec2 tip = { max.x - Et::S(GripInset), max.y - Et::S(GripInset) };
        const float line = Et::S(1.4f);
        for (int i = 0; i < 3; ++i)
        {
            const float length = Et::S(3.5f + 3.5f * i);
            draw->AddLine({ tip.x - length, tip.y }, { tip.x, tip.y - length }, grip, line);
        }
    }

    void CancelResize()
    {
        if (s_Resize.Active != Drag::None)
            Finish();
    }

    ResizeDrag CurrentResizeDrag()
    {
        return s_Resize.Active;
    }

    ResizeDrag HoveredResizeHandle()
    {
        return s_Resize.Hovered;
    }

    float ResizeGripAlpha()
    {
        return s_Resize.GripAlpha;
    }
}
