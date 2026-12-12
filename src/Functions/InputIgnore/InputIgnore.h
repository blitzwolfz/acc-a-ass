#pragma once

namespace Features::InputIgnore
{
    struct Request
    {
        bool Menu = false;       // open, or just closed (its button may still be down)
        bool Controller = false;
        bool ControllerY = false;
        bool MouseKeyX = false;
        bool Mouse = false;
        bool Capture = false;
        int CursorStyle = 0;     // SET_MOUSE_CURSOR_STYLE sprite
    };

    void Tick(const Request& request);
}
