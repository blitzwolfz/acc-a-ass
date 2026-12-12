#pragma once

#include <imgui.h>

namespace UI::Panels
{
    enum class ControlGuideAnchor
    {
        TopLeft,
        TopCenter,
        TopRight,
        BottomLeft,
        BottomCenter,
        BottomRight
    };

    struct ControlHint
    {
        std::string Label;
        std::vector<ImGuiKey> Keys;
        std::vector<ImGuiKey> Buttons;
        bool Combo = false; // held together ("RB + A"), not alternatives
        bool MouseClick = false;
    };

    struct ControlGuideConfig
    {
        float Width = 1120.f; // at 16 px text
        float Margin = 16.f;
        float Scale = 0.9f;
        int MaxColumns = 8;
        ControlGuideAnchor Anchor = ControlGuideAnchor::BottomCenter;
    };

    // call every frame, even when hidden, so it can fade out
    void DrawControlGuide(const char* id, const std::vector<ControlHint>& hints, bool visible, const ControlGuideConfig& config = {});
}
