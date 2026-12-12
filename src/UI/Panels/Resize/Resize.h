#pragma once

#include <imgui.h>

namespace UI::Panels
{
    enum class ResizeDrag
    {
        None,
        Move,
        Width,
        Height,
        Corner
    };

    // true while on a handle or dragging: the list must ignore the mouse
    bool UpdateResize(ImVec2 min, ImVec2 max);

    void DrawResize(ImDrawList* draw, ImVec2 min, ImVec2 max);

    void CancelResize();
    ResizeDrag CurrentResizeDrag();
    ResizeDrag HoveredResizeHandle();
    float ResizeGripAlpha(); // 0..1
}
