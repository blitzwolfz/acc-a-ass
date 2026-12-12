#include "InputGlyph/InputGlyph.h"

#include "EasyTrainer/EtStyle.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

namespace Et = Widgets::Et;

namespace Widgets::InputGlyph
{
    static constexpr float GlyphSize = 24.f; // the box every glyph centers in
    static constexpr float KeyHeight = 22.f;
    static constexpr float KeyMinWidth = 24.f;
    static constexpr float KeyPadding = 6.f;
    static constexpr float LabelSize = 12.f;
    static constexpr float MouseWidth = 23.f;
    static constexpr float JoinWidth = 12.f;

    static ImVec2 Add(ImVec2 a, ImVec2 b) { return { a.x + b.x, a.y + b.y }; }
    static ImVec2 Sub(ImVec2 a, ImVec2 b) { return { a.x - b.x, a.y - b.y }; }
    static ImVec2 Mul(ImVec2 a, float s) { return { a.x * s, a.y * s }; }

    struct GlyphColors
    {
        ImU32 Fill;
        ImU32 Border;
        ImU32 Text;
    };

    static GlyphColors ColorsFor(bool pressed, float alpha)
    {
        const Et::Palette& colors = Et::Colors();
        if (pressed)
            return { Et::ScaleAlpha(colors.accent, alpha), Et::ScaleAlpha(colors.accent, alpha), Et::ScaleAlpha(colors.background, alpha) };
        return { Et::ScaleAlpha(colors.background_light, alpha), Et::ScaleAlpha(colors.border, alpha), Et::ScaleAlpha(colors.text, alpha) };
    }

    static std::string KeyName(ImGuiKey key)
    {
        switch (key)
        {
        case ImGuiKey_Backspace: return "BACK";
        case ImGuiKey_Tab: return "TAB";
        case ImGuiKey_Enter: return "ENTER";
        case ImGuiKey_KeypadEnter: return "ENTER";
        case ImGuiKey_Escape: return "ESC";
        case ImGuiKey_Space: return "SPACE";
        case ImGuiKey_PageUp: return "PG UP";
        case ImGuiKey_PageDown: return "PG DN";
        case ImGuiKey_Delete: return "DEL";
        case ImGuiKey_Insert: return "INS";
        case ImGuiKey_LeftShift: return "SHIFT";
        case ImGuiKey_RightShift: return "SHIFT";
        case ImGuiKey_LeftCtrl: return "CTRL";
        case ImGuiKey_RightCtrl: return "CTRL";
        case ImGuiKey_LeftAlt: return "ALT";
        case ImGuiKey_RightAlt: return "ALT";
        default: break;
        }

        std::string name = ImGui::GetKeyName(key);
        for (char& c : name)
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return name;
    }

    static bool IsArrowKey(ImGuiKey key)
    {
        return key == ImGuiKey_LeftArrow || key == ImGuiKey_RightArrow || key == ImGuiKey_UpArrow || key == ImGuiKey_DownArrow;
    }

    static ImVec2 Direction(ImGuiKey key)
    {
        switch (key)
        {
        case ImGuiKey_LeftArrow:
        case ImGuiKey_GamepadDpadLeft:
        case ImGuiKey_GamepadLStickLeft:
            return { -1.f, 0.f };
        case ImGuiKey_RightArrow:
        case ImGuiKey_GamepadDpadRight:
        case ImGuiKey_GamepadLStickRight:
            return { 1.f, 0.f };
        case ImGuiKey_UpArrow:
        case ImGuiKey_GamepadDpadUp:
        case ImGuiKey_GamepadLStickUp:
            return { 0.f, -1.f };
        case ImGuiKey_DownArrow:
        case ImGuiKey_GamepadDpadDown:
        case ImGuiKey_GamepadLStickDown:
            return { 0.f, 1.f };
        default:
            return { 0.f, 0.f };
        }
    }

    static void CenteredLabel(ImDrawList* draw, ImVec2 center, const char* label, float size, float maxWidth, ImU32 color)
    {
        ImVec2 extent = Et::TextSize(label, size);
        if (extent.x > maxWidth && extent.x > 0.f)
        {
            size *= maxWidth / extent.x;
            extent = Et::TextSize(label, size);
        }
        Et::Text(draw, { std::floor(center.x - extent.x * 0.5f), std::floor(center.y - extent.y * 0.5f) }, color, label, size);
    }

    float Height(float scale)
    {
        return GlyphSize * scale;
    }

    float MeasureKey(ImGuiKey key, float scale)
    {
        if (IsArrowKey(key))
            return KeyMinWidth * scale;
        return std::max(KeyMinWidth * scale, Et::TextSize(KeyName(key).c_str(), LabelSize * scale).x + KeyPadding * 2.f * scale);
    }

    float DrawKey(ImDrawList* draw, ImVec2 position, ImGuiKey key, float scale, float alpha)
    {
        const float width = MeasureKey(key, scale);
        const float height = KeyHeight * scale;
        const ImVec2 min = { position.x, position.y + (GlyphSize - KeyHeight) * 0.5f * scale };
        const ImVec2 max = { min.x + width, min.y + height };
        const GlyphColors colors = ColorsFor(ImGui::IsKeyDown(key), alpha);

        draw->AddRectFilled(min, max, colors.Fill, 4.f * scale);
        draw->AddRect(min, max, colors.Border, 4.f * scale, 1.5f * scale);

        const ImVec2 center = { min.x + width * 0.5f, min.y + height * 0.5f };
        if (IsArrowKey(key))
        {
            const ImVec2 direction = Direction(key);
            const ImVec2 tip = Add(center, Mul(direction, 6.f * scale));
            const ImVec2 tail = Sub(center, Mul(direction, 5.f * scale));
            const ImVec2 side = { -direction.y * 3.5f * scale, direction.x * 3.5f * scale };
            const ImVec2 back = Sub(center, Mul(direction, 1.f * scale));
            draw->AddLine(tail, back, colors.Text, 1.8f * scale);
            draw->AddTriangleFilled(tip, Add(back, side), Sub(back, side), colors.Text);
            return width;
        }

        CenteredLabel(draw, center, KeyName(key).c_str(), LabelSize * scale, width - 4.f * scale, colors.Text);
        return width;
    }

    float MeasureButton(ImGuiKey, float scale)
    {
        return GlyphSize * scale;
    }

    static bool IsFaceButton(ImGuiKey key)
    {
        return key == ImGuiKey_GamepadFaceUp || key == ImGuiKey_GamepadFaceDown || key == ImGuiKey_GamepadFaceLeft ||
            key == ImGuiKey_GamepadFaceRight;
    }

    static const char* ButtonLabel(ImGuiKey key)
    {
        switch (key)
        {
        case ImGuiKey_GamepadFaceDown: return "A";
        case ImGuiKey_GamepadFaceRight: return "B";
        case ImGuiKey_GamepadFaceLeft: return "X";
        case ImGuiKey_GamepadFaceUp: return "Y";
        case ImGuiKey_GamepadL1: return "LB";
        case ImGuiKey_GamepadR1: return "RB";
        case ImGuiKey_GamepadL2: return "LT";
        case ImGuiKey_GamepadR2: return "RT";
        case ImGuiKey_GamepadL3: return "LS";
        case ImGuiKey_GamepadR3: return "RS";
        case ImGuiKey_GamepadStart: return "M";
        case ImGuiKey_GamepadBack: return "V";
        default: return "?";
        }
    }

    float DrawButton(ImDrawList* draw, ImVec2 position, ImGuiKey key, float scale, float alpha)
    {
        const float size = GlyphSize * scale;
        const ImVec2 max = { position.x + size, position.y + size };
        const ImVec2 center = { position.x + size * 0.5f, position.y + size * 0.5f };
        const bool pressed = ImGui::IsKeyDown(key);
        const GlyphColors colors = ColorsFor(pressed, alpha);

        if (IsFaceButton(key))
        {
            ImU32 face = colors.Fill;
            if (!pressed)
            {
                if (key == ImGuiKey_GamepadFaceDown) face = IM_COL32(64, 158, 65, 255);
                if (key == ImGuiKey_GamepadFaceRight) face = IM_COL32(207, 62, 55, 255);
                if (key == ImGuiKey_GamepadFaceLeft) face = IM_COL32(45, 119, 190, 255);
                if (key == ImGuiKey_GamepadFaceUp) face = IM_COL32(220, 177, 45, 255);
                face = Et::ScaleAlpha(face, alpha);
            }
            draw->AddCircleFilled(center, size * 0.46f, face, 28);
            draw->AddCircle(center, size * 0.46f, colors.Border, 28, 1.5f * scale);
            CenteredLabel(draw, center, ButtonLabel(key), LabelSize * 1.1f * scale, size - 6.f * scale,
                pressed ? colors.Text : Et::ScaleAlpha(IM_COL32_WHITE, alpha));
            return size;
        }

        const ImVec2 direction = Direction(key);
        if (key == ImGuiKey_GamepadDpadUp)
            return DrawDpad(draw, position, Dpad_Up, scale, alpha);
        if (key == ImGuiKey_GamepadDpadDown)
            return DrawDpad(draw, position, Dpad_Down, scale, alpha);
        if (key == ImGuiKey_GamepadDpadLeft)
            return DrawDpad(draw, position, Dpad_Left, scale, alpha);
        if (key == ImGuiKey_GamepadDpadRight)
            return DrawDpad(draw, position, Dpad_Right, scale, alpha);

        if (direction.x != 0.f || direction.y != 0.f || key == ImGuiKey_GamepadL3 || key == ImGuiKey_GamepadR3)
        {
            draw->AddCircleFilled(center, size * 0.46f, colors.Fill, 28);
            draw->AddCircle(center, size * 0.46f, colors.Border, 28, 1.5f * scale);
            draw->AddCircle(center, size * 0.25f, colors.Text, 20, 1.5f * scale);
            if (direction.x != 0.f || direction.y != 0.f)
                draw->AddLine(center, Add(center, Mul(direction, 7.f * scale)), colors.Text, 2.f * scale);
            return size;
        }

        const bool trigger = key == ImGuiKey_GamepadL2 || key == ImGuiKey_GamepadR2;
        const float rounding = (trigger ? 3.f : 6.f) * scale;
        const ImVec2 capMin = { position.x, position.y + 2.f * scale };
        const ImVec2 capMax = { max.x, max.y - 2.f * scale };
        draw->AddRectFilled(capMin, capMax, colors.Fill, rounding);
        draw->AddRect(capMin, capMax, colors.Border, rounding, 1.5f * scale);
        CenteredLabel(draw, center, ButtonLabel(key), LabelSize * scale, size - 4.f * scale, colors.Text);
        return size;
    }

    int DpadDirection(ImGuiKey key)
    {
        switch (key)
        {
        case ImGuiKey_GamepadDpadUp: return Dpad_Up;
        case ImGuiKey_GamepadDpadDown: return Dpad_Down;
        case ImGuiKey_GamepadDpadLeft: return Dpad_Left;
        case ImGuiKey_GamepadDpadRight: return Dpad_Right;
        default: return 0;
        }
    }

    float DrawDpad(ImDrawList* draw, ImVec2 position, int directions, float scale, float alpha)
    {
        const Et::Palette& palette = Et::Colors();
        const float size = GlyphSize * scale;
        const ImVec2 center = { position.x + size * 0.5f, position.y + size * 0.5f };
        const float half = 3.5f * scale; // half an arm's width
        const float reach = 10.5f * scale;
        const float rounding = 1.5f * scale;

        struct Arm
        {
            int Flag;
            ImGuiKey Key;
            ImVec2 Min;
            ImVec2 Max;
        };
        const Arm arms[] = {
            { Dpad_Up, ImGuiKey_GamepadDpadUp, { center.x - half, center.y - reach }, { center.x + half, center.y - half } },
            { Dpad_Down, ImGuiKey_GamepadDpadDown, { center.x - half, center.y + half }, { center.x + half, center.y + reach } },
            { Dpad_Left, ImGuiKey_GamepadDpadLeft, { center.x - reach, center.y - half }, { center.x - half, center.y + half } },
            { Dpad_Right, ImGuiKey_GamepadDpadRight, { center.x + half, center.y - half }, { center.x + reach, center.y + half } },
        };

        const ImU32 dim = Et::ScaleAlpha(palette.text_disabled, 0.55f * alpha);
        draw->AddRectFilled({ center.x - half, center.y - half }, { center.x + half, center.y + half }, dim);
        for (const Arm& arm : arms)
        {
            ImU32 color = dim;
            if (directions & arm.Flag)
                color = Et::ScaleAlpha(ImGui::IsKeyDown(arm.Key) ? palette.accent : palette.text, alpha);
            draw->AddRectFilled(arm.Min, arm.Max, color, rounding);
        }
        return size;
    }

    float MeasureMouse(float scale)
    {
        return MouseWidth * scale;
    }

    float DrawMouse(ImDrawList* draw, ImVec2 position, MouseAction action, float scale, float alpha)
    {
        const Et::Palette& palette = Et::Colors();
        const ImVec2 min = { position.x + 3.f * scale, position.y };
        const ImVec2 max = { min.x + 17.f * scale, min.y + GlyphSize * scale };
        const float middleX = (min.x + max.x) * 0.5f;
        const float buttonBottom = min.y + 9.f * scale;
        const bool pressed = (action == MouseAction::Click && ImGui::IsMouseDown(ImGuiMouseButton_Left)) ||
            (action == MouseAction::Back && ImGui::IsMouseDown(ImGuiMouseButton_Right)) ||
            (action == MouseAction::Wheel && ImGui::GetIO().MouseWheel != 0.f);
        const ImU32 outline = Et::ScaleAlpha(pressed ? palette.accent : palette.text, alpha);
        const ImU32 highlight = Et::ScaleAlpha(palette.accent, (pressed ? 1.f : 0.45f) * alpha);

        draw->AddRectFilled(min, max, Et::ScaleAlpha(palette.background, 0.86f * alpha), 8.5f * scale);

        if (action == MouseAction::Click)
            draw->AddRectFilled({ min.x + 1.f * scale, min.y + 1.f * scale }, { middleX - 0.5f * scale, buttonBottom }, highlight, 7.5f * scale,
                ImDrawFlags_RoundTopLeft);
        else if (action == MouseAction::Back)
            draw->AddRectFilled({ middleX + 0.5f * scale, min.y + 1.f * scale }, { max.x - 1.f * scale, buttonBottom }, highlight, 7.5f * scale,
                ImDrawFlags_RoundTopRight);

        draw->AddRect(min, max, outline, 8.5f * scale, 1.5f * scale);
        draw->AddLine({ min.x, buttonBottom }, { max.x, buttonBottom }, outline, 1.f * scale);
        draw->AddLine({ middleX, min.y }, { middleX, buttonBottom }, outline, 1.f * scale);

        if (action == MouseAction::Wheel)
        {
            const ImVec2 wheel = { middleX, min.y + 5.f * scale };
            draw->AddRectFilled(Sub(wheel, { 2.f * scale, 3.f * scale }), Add(wheel, { 2.f * scale, 3.f * scale }), highlight, 2.f * scale);
            draw->AddTriangleFilled({ middleX, min.y + 12.f * scale }, { middleX - 2.5f * scale, min.y + 15.f * scale },
                { middleX + 2.5f * scale, min.y + 15.f * scale }, outline);
            draw->AddTriangleFilled({ middleX, min.y + 21.f * scale }, { middleX - 2.5f * scale, min.y + 18.f * scale },
                { middleX + 2.5f * scale, min.y + 18.f * scale }, outline);
        }
        return MouseWidth * scale;
    }

    float MeasureJoin(float scale)
    {
        return JoinWidth * scale;
    }

    float DrawJoin(ImDrawList* draw, ImVec2 position, float scale, float alpha)
    {
        const ImVec2 center = { position.x + JoinWidth * 0.5f * scale, position.y + GlyphSize * 0.5f * scale };
        CenteredLabel(draw, center, "+", LabelSize * scale, JoinWidth * scale, Et::ScaleAlpha(Et::Colors().text_disabled, alpha));
        return JoinWidth * scale;
    }
}
