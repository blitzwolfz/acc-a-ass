#pragma once

#include "UI/Panels/Notification/NotificationStyle.h"

// PushNotification is safe from any thread; DrawNotifications runs on the render thread

namespace UI::Panels
{
    void InitializeNotifications();
    void PushNotification(const char* text, float duration = 3.f, NotificationPosition position = NotificationPosition::TopRight);
    void DrawNotifications();
}
