#pragma once

namespace UI::Panels
{
    // call SetTip every frame while selected; the box fades out when nothing sets one
    void SetTip(const char* tip);
    void DrawTip();
}
