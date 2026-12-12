#pragma once

#include <imgui.h>

// scale 1 = a 24 px tall glyph; Draw* functions return the width used.
namespace Widgets::InputGlyph
{
    enum class MouseAction
    {
        Click,
        Back,
        Wheel
    };

    float Height(float scale);

    float MeasureKey(ImGuiKey key, float scale);
    float DrawKey(ImDrawList* draw, ImVec2 position, ImGuiKey key, float scale, float alpha = 1.f);

    float MeasureButton(ImGuiKey button, float scale);
    float DrawButton(ImDrawList* draw, ImVec2 position, ImGuiKey button, float scale, float alpha = 1.f);

    enum DpadDirections
    {
        Dpad_Up = 1 << 0,
        Dpad_Down = 1 << 1,
        Dpad_Left = 1 << 2,
        Dpad_Right = 1 << 3
    };
    int DpadDirection(ImGuiKey button); // 0 = not a D-pad button
    float DrawDpad(ImDrawList* draw, ImVec2 position, int directions, float scale, float alpha = 1.f);

    float MeasureMouse(float scale);
    float DrawMouse(ImDrawList* draw, ImVec2 position, MouseAction action, float scale, float alpha = 1.f);

    // The "+" in a combo (RB + A).
    float MeasureJoin(float scale);
    float DrawJoin(ImDrawList* draw, ImVec2 position, float scale, float alpha = 1.f);
}
