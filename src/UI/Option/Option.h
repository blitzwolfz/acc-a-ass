#pragma once

#include "UI/Navigation/SubMenu.h"
#include "UI/Widgets/EasyTrainer/EtMenu.h"

namespace UI::Options
{
    using ToggleShape = Widgets::Et::ToggleShape;
    using SliderShape = Widgets::Et::SliderShape;

    bool Toggle(const std::string& text, bool& value, const std::string& tip = "", ToggleShape shape = ToggleShape::Orbit);
    bool Slider(const std::string& text, float* value, float minimum, float maximum, float step, const std::string& tip = "",
        const char* format = "%.0f", SliderShape shape = SliderShape::Chevron);

    // preview: the value follows the highlight while the list is open, Back restores it
    bool Dropdown(const std::string& text, int& value, const std::vector<std::string>& items,
        const std::vector<std::string>& itemTips = {}, const std::string& tip = "", bool preview = false);

    bool Button(const std::string& text, const std::string& tip = "", std::function<void()> action = nullptr);
    bool HoldButton(const std::string& text, const std::string& tip = "", std::function<void()> action = nullptr);
    bool KeyBind(const std::string& text, int& chord, const std::string& tip = "");
    void Info(const std::string& text, const std::string& value, const std::string& tip = "");
    void Break(const std::string& text = "");

    bool SubMenuButton(const std::string& text, const Navigation::SubMenu& submenu, const std::string& tip = "");
}

// safe from any thread
namespace UI::Notification
{
    void TopLeft(const std::string& text, float duration = 3.f);
    void TopCenter(const std::string& text, float duration = 3.f);
    void TopRight(const std::string& text, float duration = 3.f);
    void BottomLeft(const std::string& text, float duration = 3.f);
    void BottomCenter(const std::string& text, float duration = 3.f);
    void BottomRight(const std::string& text, float duration = 3.f);
    void Auto(const std::string& text, float duration = 3.f);
}
