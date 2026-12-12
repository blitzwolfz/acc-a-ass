#pragma once

namespace UI::Panels
{
    enum class NotificationPosition
    {
        TopLeft,
        TopCenter,
        TopRight,
        BottomLeft,
        BottomCenter,
        BottomRight,
        Auto
    };

    // sizes are at 16 px text
    struct NotificationStyle
    {
        float PaddingX = 12.f;
        float PaddingY = 6.f;

        float Rounding = 8.f;
        float GapFromEdge = 12.f;
        float GapBetween = 6.f;

        float FadeSpeed = 12.f;
        float TypewriterSpeed = 40.f; // characters per second

        float ProgressBarHeight = 2.f;
        float BorderAlpha = 18.f; // 0..255
    };

    inline NotificationStyle g_NotificationStyle;

    void ResetNotificationStyle();
}
