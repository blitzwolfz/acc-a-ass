#pragma once

namespace UI::Navigation
{
    struct SubMenu
    {
        std::string Title;
        std::function<void()> View;
        const SubMenu* Parent = nullptr;

        std::string GetId() const
        {
            return "##menu." + Title;
        }

        std::vector<const SubMenu*> GetPath() const
        {
            std::vector<const SubMenu*> path;
            for (const SubMenu* node = this; node; node = node->Parent)
                path.insert(path.begin(), node);
            return path;
        }
    };

    struct SubMenuState
    {
        std::vector<const SubMenu*> Stack;
    };

    struct SubMenuTransition
    {
        bool Active = false;
        int Direction = 0; // 1 = opened a page, -1 = went back
        float Progress = 1.f;
    };

    extern SubMenuState g_SubMenu;

    void OpenSubMenu(const SubMenu& submenu);
    void CloseSubMenu();
    void DrawCurrentSubMenu();
    SubMenuTransition GetSubMenuTransition();

    const SubMenu* GetCurrentSubMenu();
    bool IsRoot();
}
