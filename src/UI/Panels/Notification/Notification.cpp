#include "Common.hpp"

#include "UI/Panels/Notification/Notification.h"

#include "UI/Style/Layout.h"
#include "UI/Widgets/Animation/Animation.h"
#include "UI/Widgets/EasyTrainer/EtStyle.h"
#include "Utils/Logger/Logger.hpp"

namespace Et = Widgets::Et;

namespace UI::Panels
{
    static constexpr float CursorWidth = 2.f;
    static constexpr float BarLift = 3.f;
    static constexpr float CountGap = 4.f;
    static constexpr float BackgroundAlpha = 235.f / 255.f;
    static constexpr float ProgressTrackAlpha = 30.f / 255.f;

    struct Notification
    {
        unsigned int Id{};
        std::string Text{};
        Widgets::Anim::TypewriterState Writer{};
        NotificationPosition Position{};
        float Duration{};
        float Timer{};       // seconds since the text finished typing
        float Alpha{};
        float SlideOffset{}; // in card heights, 0 = in place
        std::uint64_t Count = 1;
    };

    struct Line
    {
        std::size_t Begin{};
        std::size_t End{};
    };

    static std::vector<Notification> s_Notifications;
    static unsigned int s_NextNotificationId = 1;
    static std::mutex s_NotificationMutex;

    void InitializeNotifications()
    {
        const std::scoped_lock lock(s_NotificationMutex);
        s_Notifications.clear();
        s_NextNotificationId = 1;
    }

    void PushNotification(const char* text, float duration, NotificationPosition position)
    {
        if (!text || text[0] == '\0')
            return;

        Log::Info("Notification: {}", text);

        const std::scoped_lock lock(s_NotificationMutex);
        for (auto& notification : s_Notifications)
        {
            if (notification.Text != text)
                continue;

            ++notification.Count;
            notification.Duration = std::max(notification.Duration, std::max(duration, 0.01f));
            notification.Timer = 0.f;
            return;
        }

        Notification notification;
        notification.Id = s_NextNotificationId++;
        notification.Text = text;
        notification.Writer.Set(notification.Text);
        notification.Position = position;
        notification.Duration = std::max(duration, 0.01f);
        notification.Timer = 0.f;
        notification.Alpha = 0.f;
        notification.SlideOffset = 1.f;

        s_Notifications.push_back(std::move(notification));
    }

    static NotificationPosition ResolveAutoPosition(NotificationPosition position)
    {
        if (position != NotificationPosition::Auto)
            return position;

        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const ImVec2 menuCenter =
        {
            Style::Layout.X + Style::Layout.Width * 0.5f,
            Style::Layout.Y + Style::Layout.Height * 0.5f
        };

        const bool menuOnRight = menuCenter.x >= screen.x * 0.5f;
        const bool menuOnBottom = menuCenter.y >= screen.y * 0.5f;

        if (menuOnBottom)
            return menuOnRight ? NotificationPosition::BottomLeft : NotificationPosition::BottomRight;

        return menuOnRight ? NotificationPosition::TopLeft : NotificationPosition::TopRight;
    }

    static bool IsBottomPosition(NotificationPosition position)
    {
        return position == NotificationPosition::BottomLeft ||
            position == NotificationPosition::BottomCenter ||
            position == NotificationPosition::BottomRight;
    }

    static int GetPositionSlot(NotificationPosition position)
    {
        switch (position)
        {
        case NotificationPosition::TopLeft:
            return 0;

        case NotificationPosition::TopCenter:
            return 1;

        case NotificationPosition::TopRight:
            return 2;

        case NotificationPosition::BottomLeft:
            return 3;

        case NotificationPosition::BottomCenter:
            return 4;

        case NotificationPosition::BottomRight:
            return 5;

        default:
            return 0;
        }
    }

    static ImVec2 ResolvePosition(NotificationPosition position, float width, float height, float offsetY, float slideOffset)
    {
        const float gapFromEdge = Et::S(g_NotificationStyle.GapFromEdge);
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const bool bottom = IsBottomPosition(position);

        ImVec2 result;

        switch (position)
        {
        case NotificationPosition::TopLeft:
        case NotificationPosition::BottomLeft:
            result.x = gapFromEdge;
            break;

        case NotificationPosition::TopCenter:
        case NotificationPosition::BottomCenter:
            result.x = (screen.x - width) * 0.5f;
            break;

        case NotificationPosition::TopRight:
        case NotificationPosition::BottomRight:
        default:
            result.x = screen.x - width - gapFromEdge;
            break;
        }

        if (bottom)
            result.y = screen.y - height - gapFromEdge - offsetY;
        else
            result.y = gapFromEdge + offsetY;

        result.y += slideOffset * (bottom ? height : -height);
        return result;
    }

    // wraps the full text, so a word being typed doesn't jump to the next line
    static std::vector<Line> WrapLines(ImFont* font, float size, const std::string& text, float wrapWidth)
    {
        std::vector<Line> lines;
        const char* begin = text.c_str();
        const char* end = begin + text.size();
        const char* s = begin;
        while (s < end)
        {
            const char* lineEnd = font->CalcWordWrapPosition(size, s, end, wrapWidth);
            lines.push_back({ static_cast<std::size_t>(s - begin), static_cast<std::size_t>(lineEnd - begin) });

            s = lineEnd;
            if (s < end && *s == '\n')
                ++s;
            else if (lineEnd == begin + lines.back().Begin)
                ++s; // never stall on a line that can't fit one character
            while (s < end && *s == ' ')
                ++s;
        }
        if (lines.empty())
            lines.push_back({});
        return lines;
    }

    static ImU32 WithAlphaByte(ImU32 color, float alpha)
    {
        return (color & ~IM_COL32_A_MASK) | (static_cast<ImU32>(std::clamp(alpha, 0.f, 255.f)) << IM_COL32_A_SHIFT);
    }

    void DrawNotifications()
    {
        const std::scoped_lock lock(s_NotificationMutex);
        if (s_Notifications.empty())
            return;

        const NotificationStyle& style = g_NotificationStyle;
        const Et::Palette& colors = Et::Colors();
        const float deltaTime = std::min(ImGui::GetIO().DeltaTime, 0.1f);

        const float width = Style::Layout.Width;
        const float paddingX = Et::S(style.PaddingX);
        const float paddingY = Et::S(style.PaddingY);
        const float rounding = Et::S(style.Rounding);
        const float barHeight = Et::S(style.ProgressBarHeight);
        const float wrapWidth = std::max(width - paddingX * 2.f, 1.f);
        ImFont* font = ImGui::GetFont();
        const float fontSize = Et::FontSize();

        float offsets[6]{};

        for (int i = 0; i < static_cast<int>(s_Notifications.size());)
        {
            Notification& notification = s_Notifications[i];

            notification.Writer.Update(deltaTime, style.TypewriterSpeed);

            if (notification.Writer.Done())
                notification.Timer += deltaTime;

            const float fadeTarget = notification.Timer < notification.Duration ? 1.f : 0.f;
            const float animationSpeed = 1.f - std::exp(-style.FadeSpeed * deltaTime);

            notification.Alpha += (fadeTarget - notification.Alpha) * animationSpeed;
            notification.SlideOffset += (0.f - notification.SlideOffset) * animationSpeed;

            if (notification.Alpha < 0.01f && fadeTarget == 0.f)
            {
                s_Notifications.erase(s_Notifications.begin() + i);
                continue;
            }

            const std::string& displayedText = notification.Writer.GetDisplayed();

            const std::vector<Line> lines = WrapLines(font, fontSize, notification.Text, wrapWidth);
            const float textHeight = static_cast<float>(lines.size()) * fontSize;
            const float countHeight = notification.Count > 1 ? fontSize + Et::S(CountGap) : 0.f;
            const float height = textHeight + countHeight + paddingY * 2.f + barHeight + Et::S(BarLift);

            const NotificationPosition resolvedPosition = ResolveAutoPosition(notification.Position);
            const int slot = GetPositionSlot(resolvedPosition);
            const float offsetY = offsets[slot];

            offsets[slot] += height + Et::S(style.GapBetween);

            const ImVec2 position = ResolvePosition(resolvedPosition, width, height, offsetY, notification.SlideOffset);

            char windowId[64];
            snprintf(windowId, sizeof(windowId), "##EasyAimNotification%u", notification.Id);

            ImGui::SetNextWindowPos(position);
            ImGui::SetNextWindowSize({ width, height });
            ImGui::SetNextWindowBgAlpha(0.f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, { 1.f, 1.f });

            ImGui::Begin(
                windowId,
                nullptr,
                ImGuiWindowFlags_NoDecoration |
                ImGuiWindowFlags_NoInputs |
                ImGuiWindowFlags_NoScrollbar |
                ImGuiWindowFlags_NoSavedSettings |
                ImGuiWindowFlags_NoFocusOnAppearing
            );
            ImGui::PopStyleVar(2);

            ImDrawList* draw = ImGui::GetWindowDrawList();
            const ImVec2 min = ImGui::GetWindowPos();
            const ImVec2 max = { min.x + width, min.y + height };

            const auto fade = [&](ImU32 color, float scale)
            {
                return Et::ScaleAlpha(color, scale * notification.Alpha);
            };
            const ImU32 backgroundColor = fade(colors.background, BackgroundAlpha);
            const ImU32 borderColor = WithAlphaByte(colors.accent, notification.Alpha * style.BorderAlpha);
            const ImU32 accentColor = fade(colors.accent, 1.f);

            draw->AddRectFilled(min, max, backgroundColor, rounding);
            draw->AddRect(min, max, borderColor, rounding, Style::Layout.BorderSize);

            const float typewriterProgress = notification.Text.empty()
                ? 1.f
                : static_cast<float>(displayedText.size()) / static_cast<float>(notification.Text.size());

            const ImU32 textColor = fade(colors.text, typewriterProgress);

            const char* text = notification.Text.c_str();
            ImVec2 cursor = { min.x + paddingX, min.y + paddingY };
            for (std::size_t line = 0; line < lines.size(); ++line)
            {
                const std::size_t shown = std::min(lines[line].End, displayedText.size());
                if (line > 0 && shown <= lines[line].Begin)
                    break;

                const ImVec2 linePos = { min.x + paddingX, min.y + paddingY + static_cast<float>(line) * fontSize };
                const char* lineBegin = text + lines[line].Begin;
                const char* lineEnd = text + std::max(shown, lines[line].Begin);
                draw->AddText(font, fontSize, linePos, textColor, lineBegin, lineEnd);
                cursor = { linePos.x + font->CalcTextSizeA(fontSize, FLT_MAX, 0.f, lineBegin, lineEnd).x, linePos.y };
            }

            if (notification.Writer.CursorVisible())
            {
                const float cursorX = cursor.x + Et::S(CursorWidth);
                draw->AddRectFilled({ cursorX, cursor.y }, { cursorX + Et::S(CursorWidth), cursor.y + fontSize }, fade(colors.accent, 1.f));
            }

            if (notification.Count > 1)
            {
                char countText[32];
                snprintf(countText, sizeof(countText), "x%llu", static_cast<unsigned long long>(notification.Count));
                const ImVec2 countSize = font->CalcTextSizeA(fontSize, FLT_MAX, 0.f, countText);
                const float badgePadding = Et::S(4.f);
                const ImVec2 countMin =
                {
                    max.x - paddingX - countSize.x - badgePadding * 2.f,
                    min.y + paddingY + textHeight + Et::S(CountGap)
                };
                const ImVec2 countMax = { max.x - paddingX, countMin.y + countSize.y };

                draw->AddRectFilled(countMin, countMax, accentColor, Et::S(4.f));
                draw->AddText(font, fontSize, { countMin.x + badgePadding, countMin.y }, fade(colors.text, 1.f), countText);
            }

            const float progress = 1.f - std::clamp(notification.Timer / notification.Duration, 0.f, 1.f);
            const float barLeft = min.x + std::max(rounding, paddingX);
            const float barRight = max.x - std::max(rounding, paddingX);
            const float barBottom = max.y - Et::S(BarLift);
            const float barTop = barBottom - barHeight;
            const float barRounding = barHeight * 0.5f;

            draw->AddRectFilled({ barLeft, barTop }, { barRight, barBottom }, fade(colors.accent, ProgressTrackAlpha), barRounding);
            if (progress > 0.f)
                draw->AddRectFilled({ barLeft, barTop }, { barLeft + (barRight - barLeft) * progress, barBottom }, accentColor, barRounding);

            ImGui::End();
            i++;
        }
    }
}
