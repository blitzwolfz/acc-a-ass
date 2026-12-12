#include "Common.hpp"

#include "UI/Panels/ControlGuide/ControlGuide.h"

#include "UI/Style/Layout.h"
#include "UI/Style/Style.h"
#include "UI/Widgets/Animation/Animation.h"
#include "UI/Widgets/EasyTrainer/EtMenu.h"
#include "UI/Widgets/EasyTrainer/EtStyle.h"
#include "UI/Widgets/InputGlyph/InputGlyph.h"

namespace Et = Widgets::Et;
namespace Glyph = Widgets::InputGlyph;

namespace UI::Panels
{
    static constexpr float FadeSpeed = 12.f;
    static constexpr float MoveSpeed = 10.f;
    static constexpr float TextScale = 0.875f;
    static constexpr float GlyphGap = 3.f;
    static constexpr float LabelGap = 6.f;
    static constexpr float ChipPadding = 8.f;
    static constexpr float ChipGap = 6.f;
    static constexpr float RowGap = 6.f;
    static constexpr float Inset = 5.f;

    struct ControlGuideMotion
    {
        ImVec2 Position{};
        ImVec2 Size{};
        float Alpha = 0.f;
        bool Initialized = false;
    };

    static std::unordered_map<std::string, ControlGuideMotion> s_ControlGuideMotion;

    enum class PieceType
    {
        Key,
        Button,
        Dpad,
        Mouse,
        Join
    };

    struct Piece
    {
        PieceType Type;
        ImGuiKey Key = ImGuiKey_None;
        int Directions = 0; // Dpad only
    };

    static std::vector<Piece> PiecesFor(const ControlHint& hint, Et::InputDevice device)
    {
        std::vector<Piece> pieces;
        if (device == Et::InputDevice::Mouse && hint.MouseClick)
        {
            pieces.push_back({ PieceType::Mouse });
            return pieces;
        }

        const bool pad = device == Et::InputDevice::Gamepad;
        const std::vector<ImGuiKey>& keys = pad ? hint.Buttons : hint.Keys;

        // D-pad directions merge into one D-pad glyph (-1 = a key isn't a direction)
        if (pad && !hint.Combo && !keys.empty())
        {
            int directions = 0;
            for (const ImGuiKey key : keys)
                directions = Glyph::DpadDirection(key) ? directions | Glyph::DpadDirection(key) : -1;
            if (directions > 0)
            {
                pieces.push_back({ PieceType::Dpad, ImGuiKey_None, directions });
                return pieces;
            }
        }

        for (std::size_t i = 0; i < keys.size(); ++i)
        {
            if (i > 0 && hint.Combo)
                pieces.push_back({ PieceType::Join });
            pieces.push_back({ pad ? PieceType::Button : PieceType::Key, keys[i] });
        }
        return pieces;
    }

    static bool Shown(const ControlHint& hint, const std::vector<Piece>& pieces)
    {
        return !pieces.empty() || (hint.Keys.empty() && hint.Buttons.empty() && !hint.MouseClick);
    }

    static float Measure(const Piece& piece, float scale)
    {
        switch (piece.Type)
        {
        case PieceType::Key: return Glyph::MeasureKey(piece.Key, scale);
        case PieceType::Button: return Glyph::MeasureButton(piece.Key, scale);
        case PieceType::Dpad: return Glyph::MeasureButton(ImGuiKey_GamepadDpadUp, scale);
        case PieceType::Mouse: return Glyph::MeasureMouse(scale);
        case PieceType::Join: return Glyph::MeasureJoin(scale);
        }
        return 0.f;
    }

    static void Draw(ImDrawList* draw, ImVec2 position, const Piece& piece, float scale, float alpha)
    {
        switch (piece.Type)
        {
        case PieceType::Key: Glyph::DrawKey(draw, position, piece.Key, scale, alpha); break;
        case PieceType::Button: Glyph::DrawButton(draw, position, piece.Key, scale, alpha); break;
        case PieceType::Dpad: Glyph::DrawDpad(draw, position, piece.Directions, scale, alpha); break;
        case PieceType::Mouse: Glyph::DrawMouse(draw, position, Glyph::MouseAction::Click, scale, alpha); break;
        case PieceType::Join: Glyph::DrawJoin(draw, position, scale, alpha); break;
        }
    }

    void DrawControlGuide(const char* id, const std::vector<ControlHint>& hints, bool visible, const ControlGuideConfig& config)
    {
        ControlGuideMotion& motion = s_ControlGuideMotion[id];
        motion.Alpha = Widgets::Anim::Approach(motion.Alpha, visible && !hints.empty() ? 1.f : 0.f, FadeSpeed, ImGui::GetIO().DeltaTime);
        if (motion.Alpha < 0.01f || hints.empty())
            return;

        struct Chip
        {
            std::vector<Piece> Pieces;
            float GlyphsWidth = 0.f;
            float LabelWidth = 0.f;
            float Width = 0.f;
            int Row = 0;
            float X = 0.f;
        };

        const Et::Palette& colors = Et::Colors();
        const Et::InputDevice device = Et::LastInputDevice();
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const float scale = Et::S(1.f) * config.Scale;
        const float glyphScale = scale;
        const float glyphHeight = Glyph::Height(glyphScale);
        const float fontSize = Et::FontSize() * TextScale;
        const float rowHeight = std::max(fontSize + Et::S(8.f), glyphHeight + Et::S(6.f));
        const float margin = Et::S(config.Margin);
        const float limit = std::clamp(Et::S(config.Width), Et::S(140.f), screen.x - margin * 2.f);
        const int columns = std::clamp(config.MaxColumns, 1, 12);

        std::vector<Chip> chips;
        chips.reserve(hints.size());
        std::vector<float> rowWidths{ 0.f };
        int inRow = 0;
        for (const ControlHint& hint : hints)
        {
            Chip chip;
            chip.Pieces = PiecesFor(hint, device);
            if (!Shown(hint, chip.Pieces))
                continue;
            for (std::size_t i = 0; i < chip.Pieces.size(); ++i)
                chip.GlyphsWidth += Measure(chip.Pieces[i], glyphScale) + (i > 0 ? Et::S(GlyphGap) : 0.f);
            chip.LabelWidth = Et::TextSize(hint.Label.c_str(), fontSize).x;
            chip.Width = Et::S(ChipPadding) * 2.f + chip.GlyphsWidth + (chip.Pieces.empty() ? 0.f : Et::S(LabelGap)) + chip.LabelWidth;

            const float advance = (inRow > 0 ? Et::S(ChipGap) : 0.f) + chip.Width;
            if (inRow > 0 && (inRow >= columns || rowWidths.back() + advance > limit))
            {
                rowWidths.push_back(0.f);
                inRow = 0;
            }
            chip.Row = static_cast<int>(rowWidths.size()) - 1;
            chip.X = rowWidths.back() + (inRow > 0 ? Et::S(ChipGap) : 0.f);
            rowWidths.back() = chip.X + chip.Width;
            ++inRow;
            chips.push_back(std::move(chip));
        }
        if (chips.empty())
            return;

        const int rows = static_cast<int>(rowWidths.size());
        const float width = std::min(*std::max_element(rowWidths.begin(), rowWidths.end()), screen.x - margin * 2.f);
        const float height = rowHeight * static_cast<float>(rows) + Et::S(RowGap) * static_cast<float>(rows - 1);
        const float inset = Et::S(Inset);

        float x = (screen.x - width) * 0.5f;
        float y = screen.y - height - margin - inset;
        switch (config.Anchor)
        {
        case ControlGuideAnchor::TopLeft: x = margin + inset; y = margin + inset; break;
        case ControlGuideAnchor::TopCenter: y = margin + inset; break;
        case ControlGuideAnchor::TopRight: x = screen.x - width - margin - inset; y = margin + inset; break;
        case ControlGuideAnchor::BottomLeft: x = margin + inset; break;
        case ControlGuideAnchor::BottomRight: x = screen.x - width - margin - inset; break;
        case ControlGuideAnchor::BottomCenter:
        default: break;
        }

        const ImVec2 targetPosition = { x, y };
        const ImVec2 targetSize = { width, height };
        if (!motion.Initialized || motion.Alpha < 0.05f)
        {
            motion.Position = targetPosition;
            motion.Size = targetSize;
            motion.Initialized = true;
        }
        else
        {
            const float blend = 1.f - std::exp(-MoveSpeed * ImGui::GetIO().DeltaTime);
            motion.Position.x += (targetPosition.x - motion.Position.x) * blend;
            motion.Position.y += (targetPosition.y - motion.Position.y) * blend;
            motion.Size.x += (targetSize.x - motion.Size.x) * blend;
            motion.Size.y += (targetSize.y - motion.Size.y) * blend;
        }

        const float alpha = motion.Alpha;
        ImDrawList* draw = ImGui::GetBackgroundDrawList();
        const float rounding = Style::Layout.Rounding;
        const ImVec2 boxMin{ std::floor(motion.Position.x - inset), std::floor(motion.Position.y - inset) };
        const ImVec2 boxMax{ std::floor(motion.Position.x + motion.Size.x + inset), std::floor(motion.Position.y + motion.Size.y + inset) };
        draw->AddRectFilled(boxMin, boxMax, Et::ScaleAlpha(colors.background, 0.92f * Style::g_MenuOpacity * alpha), rounding);
        draw->AddRect(boxMin, boxMax, Et::ScaleAlpha(colors.border, alpha), rounding, Style::Layout.BorderSize);

        draw->PushClipRect(boxMin, boxMax, true);
        int index = 0;
        for (const ControlHint& hint : hints)
        {
            if (!Shown(hint, PiecesFor(hint, device)))
                continue;
            const Chip& chip = chips[index++];
            const float rowOffset = (motion.Size.x - rowWidths[chip.Row]) * 0.5f;
            const ImVec2 min{ std::floor(motion.Position.x + rowOffset + chip.X),
                std::floor(motion.Position.y + (rowHeight + Et::S(RowGap)) * static_cast<float>(chip.Row)) };
            const ImVec2 max{ min.x + chip.Width, min.y + rowHeight };

            const ImU32 divider = Et::ScaleAlpha(colors.border, 0.8f * alpha);
            if (chip.X > 0.f)
                draw->AddLine({ min.x - Et::S(ChipGap) * 0.5f, min.y + Et::S(4.f) }, { min.x - Et::S(ChipGap) * 0.5f, max.y - Et::S(4.f) }, divider);
            if (chip.Row > 0 && chip.X <= 0.f)
                draw->AddLine({ boxMin.x + inset, min.y - Et::S(RowGap) * 0.5f }, { boxMax.x - inset, min.y - Et::S(RowGap) * 0.5f }, divider);

            float cursor = min.x + Et::S(ChipPadding);
            const float glyphY = std::floor(min.y + (rowHeight - glyphHeight) * 0.5f);
            for (std::size_t i = 0; i < chip.Pieces.size(); ++i)
            {
                if (i > 0)
                    cursor += Et::S(GlyphGap);
                Draw(draw, { cursor, glyphY }, chip.Pieces[i], glyphScale, alpha);
                cursor += Measure(chip.Pieces[i], glyphScale);
            }
            if (!chip.Pieces.empty())
                cursor += Et::S(LabelGap);
            Et::Text(draw, { std::floor(cursor), std::floor(min.y + (rowHeight - fontSize) * 0.5f) }, Et::ScaleAlpha(colors.text_soft, alpha),
                hint.Label.c_str(), fontSize);
        }
        draw->PopClipRect();
    }
}
