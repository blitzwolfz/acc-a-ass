#include "Common.hpp"

#include "UI/Hud/Hud.h"

#include "Functions/AimAssist/AimAssist.h"
#include "Functions/AimAssist/HudState.h"
#include "UI/Widgets/EasyTrainer/EtStyle.h"

#include <IconsFontAwesome6.h>

namespace Et = Widgets::Et;

namespace UI::Hud
{
    namespace AimAssist = Features::Aim::AimAssist;
    namespace AimHud = Features::Aim::Hud;

    static constexpr int CircleSegments = 96;
    static constexpr float StatusTop = 0.06f; // fraction of the screen height

    static void DrawPill(ImDrawList* draw, ImVec2 centerTop, const char* text, ImU32 accent)
    {
        const Et::Palette& colors = Et::Colors();
        const float size = ImGui::GetFontSize() * 0.85f;
        const ImVec2 textSize = Et::TextSize(text, size);
        const ImVec2 pad = { size * 0.8f, size * 0.35f };
        const ImVec2 min = { centerTop.x - textSize.x * 0.5f - pad.x, centerTop.y };
        const ImVec2 max = { centerTop.x + textSize.x * 0.5f + pad.x, centerTop.y + textSize.y + pad.y * 2.f };
        const float rounding = (max.y - min.y) * 0.5f;
        draw->AddRectFilled(min, max, Et::ScaleAlpha(colors.background, 0.78f), rounding);
        draw->AddRect(min, max, Et::ScaleAlpha(accent, 0.7f), rounding, 1.f);
        Et::Text(draw, { min.x + pad.x, min.y + pad.y }, colors.text, text, size);
    }

    static void DrawTargetMarker(ImDrawList* draw, ImVec2 pos, ImU32 color, float size)
    {
        const float arm = size * 0.45f;
        const float thickness = std::max(1.5f, size * 0.08f);
        for (int corner = 0; corner < 4; ++corner)
        {
            const float sx = (corner & 1) ? 1.f : -1.f;
            const float sy = (corner & 2) ? 1.f : -1.f;
            const ImVec2 tip = { pos.x + sx * size, pos.y + sy * size };
            draw->AddLine(tip, { tip.x - sx * arm, tip.y }, color, thickness);
            draw->AddLine(tip, { tip.x, tip.y - sy * arm }, color, thickness);
        }
        draw->AddCircleFilled(pos, thickness, color);
    }

    static void StatusText(const AimHud::State& hud, char* text, std::size_t size)
    {
        const char* aimHold = hud.AimHoldOn ? "   " ICON_FA_HAND " Aim hold" : "";
        if (!hud.Enabled)
            std::snprintf(text, size, ICON_FA_CROSSHAIRS "  Aim assist off");
        else if (hud.Locked)
            std::snprintf(text, size, ICON_FA_LOCK "  Locked  %.0f m%s", hud.TargetDistance, aimHold);
        else if (hud.Engaged)
            std::snprintf(text, size, ICON_FA_CROSSHAIRS "  Looking for a target%s", aimHold);
        else
            std::snprintf(text, size, ICON_FA_HAND "  Aim hold on");
    }

    void Draw(bool menuOpen)
    {
        const AimHud::State hud = AimHud::Read();
        if (!hud.InGame)
            return;

        ImDrawList* draw = ImGui::GetBackgroundDrawList();
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const ImVec2 center = { screen.x * 0.5f, screen.y * 0.5f };
        const Et::Palette& colors = Et::Colors();
        const float font = ImGui::GetFontSize();

        // also shown with the menu open, so Lock Circle can be sized by eye
        if (hud.Enabled && AimAssist::g_ShowFov && (hud.Engaged || menuOpen) && hud.FovRadius > 0.f)
            draw->AddCircle(center, hud.FovRadius * screen.y, Et::ScaleAlpha(colors.accent, hud.Locked ? 0.25f : 0.55f), CircleSegments,
                std::max(1.f, font * 0.08f));

        if (hud.Enabled && AimAssist::g_DrawTarget && hud.Locked && hud.TargetOnScreen)
        {
            const ImVec2 pos = { hud.TargetX * screen.x, hud.TargetY * screen.y };
            DrawTargetMarker(draw, pos, colors.accent, font * 0.9f);
            char distance[32];
            std::snprintf(distance, sizeof(distance), "%.0f m", hud.TargetDistance);
            const ImVec2 size = Et::TextSize(distance, font * 0.75f);
            Et::Text(draw, { pos.x - size.x * 0.5f, pos.y + font * 1.1f }, Et::ScaleAlpha(colors.text, 0.85f), distance, font * 0.75f);
        }

        if (AimAssist::g_ShowStatus && (hud.Engaged || hud.AimHoldOn || !hud.Enabled) && (hud.Enabled || menuOpen))
        {
            char text[96];
            StatusText(hud, text, sizeof(text));
            DrawPill(draw, { center.x, screen.y * StatusTop }, text, hud.Locked ? colors.accent : colors.border);
        }
    }
}
