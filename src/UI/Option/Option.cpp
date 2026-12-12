#include "Common.hpp"

#include "UI/Option/Option.h"

#include "UI/Panels/Notification/Notification.h"
#include "UI/Panels/Tip/Tip.h"
#include "Utils/Settings/Settings.h"

namespace Et = Widgets::Et;

namespace UI::Options
{
    // call right after the row: IsItemSelected checks the last item
    static void TrySetTip(const std::string& tip)
    {
        if (!tip.empty() && Et::IsItemSelected())
            Panels::SetTip(tip.c_str());
    }

    static bool Changed(bool changed)
    {
        if (changed)
            Settings::MarkDirty();
        return changed;
    }

    bool Toggle(const std::string& text, bool& value, const std::string& tip, ToggleShape shape)
    {
        const bool result = Et::Toggle(text.c_str(), &value, shape);
        TrySetTip(tip);
        return Changed(result);
    }

    bool Slider(const std::string& text, float* value, float minimum, float maximum, float step, const std::string& tip,
        const char* format, SliderShape shape)
    {
        const bool result = Et::SliderFloat(text.c_str(), value, minimum, maximum, step, format, shape);
        TrySetTip(tip);
        return Changed(result);
    }

    bool Dropdown(const std::string& text, int& value, const std::vector<std::string>& items,
        const std::vector<std::string>& itemTips, const std::string& tip, bool preview)
    {
        std::vector<const char*> names;
        names.reserve(items.size());
        for (const std::string& item : items)
            names.push_back(item.c_str());

        std::vector<const char*> tips;
        if (itemTips.size() == items.size())
            for (const std::string& itemTip : itemTips)
                tips.push_back(itemTip.c_str());

        const bool result = Et::Dropdown(text.c_str(), &value, names.data(), static_cast<int>(names.size()), tips.empty() ? nullptr : tips.data(),
            preview ? Et::DropdownFlags_Preview : Et::DropdownFlags_None);

        const bool hasItemTip = value >= 0 && value < static_cast<int>(itemTips.size()) && !itemTips[value].empty();
        if (hasItemTip)
            TrySetTip(tip.empty() ? itemTips[value] : tip + "\n" + itemTips[value]);
        else
            TrySetTip(tip);
        return Changed(result);
    }

    bool Button(const std::string& text, const std::string& tip, std::function<void()> action)
    {
        const bool result = Et::Button(text.c_str());
        TrySetTip(tip);
        if (result && action)
            action();
        return result;
    }

    bool HoldButton(const std::string& text, const std::string& tip, std::function<void()> action)
    {
        const bool result = Et::HoldButton(text.c_str());
        TrySetTip(tip);
        if (result && action)
            action();
        return result;
    }

    bool KeyBind(const std::string& text, int& chord, const std::string& tip)
    {
        const bool result = Et::KeyBind(text.c_str(), &chord);
        TrySetTip(tip);
        return Changed(result);
    }

    void Info(const std::string& text, const std::string& value, const std::string& tip)
    {
        Et::ValueRow(text.c_str(), value.c_str());
        TrySetTip(tip);
    }

    void Break(const std::string& text)
    {
        Et::Break(text.c_str());
    }

    bool SubMenuButton(const std::string& text, const Navigation::SubMenu& submenu, const std::string& tip)
    {
        const bool result = Et::SubMenu(text.c_str());
        TrySetTip(tip);
        if (result)
            Navigation::OpenSubMenu(submenu);
        return result;
    }
}

namespace UI::Notification
{
    using UI::Panels::NotificationPosition;
    using UI::Panels::PushNotification;

    void TopLeft(const std::string& text, float duration) { PushNotification(text.c_str(), duration, NotificationPosition::TopLeft); }
    void TopCenter(const std::string& text, float duration) { PushNotification(text.c_str(), duration, NotificationPosition::TopCenter); }
    void TopRight(const std::string& text, float duration) { PushNotification(text.c_str(), duration, NotificationPosition::TopRight); }
    void BottomLeft(const std::string& text, float duration) { PushNotification(text.c_str(), duration, NotificationPosition::BottomLeft); }
    void BottomCenter(const std::string& text, float duration) { PushNotification(text.c_str(), duration, NotificationPosition::BottomCenter); }
    void BottomRight(const std::string& text, float duration) { PushNotification(text.c_str(), duration, NotificationPosition::BottomRight); }
    void Auto(const std::string& text, float duration) { PushNotification(text.c_str(), duration, NotificationPosition::Auto); }
}
