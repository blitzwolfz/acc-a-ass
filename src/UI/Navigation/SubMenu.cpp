#include "Common.hpp"

#include "UI/Navigation/SubMenu.h"

#include "UI/Widgets/EasyTrainer/EtMenu.h"

namespace UI::Navigation
{
    SubMenuState g_SubMenu;

    static constexpr float s_TransitionSeconds = 0.14f;
    static std::chrono::steady_clock::time_point s_TransitionStartedAt{};
    static int s_TransitionDirection = 0;

    static void StartTransition(int direction)
    {
        s_TransitionDirection = direction;
        s_TransitionStartedAt = std::chrono::steady_clock::now();
    }

    void OpenSubMenu(const SubMenu& submenu)
    {
        const bool hadMenu = !g_SubMenu.Stack.empty();
        g_SubMenu.Stack.push_back(&submenu);

        // row 0 is selectable: views never start with a Break
        Widgets::Et::SetNextListSelection(0);
        if (hadMenu)
            StartTransition(1);
    }

    void CloseSubMenu()
    {
        if (g_SubMenu.Stack.size() <= 1)
            return;

        g_SubMenu.Stack.pop_back();
        StartTransition(-1);
    }

    void DrawCurrentSubMenu()
    {
        if (const SubMenu* menu = GetCurrentSubMenu(); menu && menu->View)
            menu->View();
    }

    SubMenuTransition GetSubMenuTransition()
    {
        SubMenuTransition transition{};
        if (s_TransitionDirection == 0)
            return transition;

        const float elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - s_TransitionStartedAt).count();
        if (elapsed >= s_TransitionSeconds)
        {
            s_TransitionDirection = 0;
            return transition;
        }

        transition.Active = true;
        transition.Direction = s_TransitionDirection;
        transition.Progress = std::max(elapsed, 0.f) / s_TransitionSeconds;
        return transition;
    }

    const SubMenu* GetCurrentSubMenu()
    {
        return g_SubMenu.Stack.empty() ? nullptr : g_SubMenu.Stack.back();
    }

    bool IsRoot()
    {
        return g_SubMenu.Stack.size() <= 1;
    }
}
