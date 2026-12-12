#pragma once

namespace Features::Aim::Hud
{
    struct State
    {
        bool InGame = false;
        bool Enabled = false;
        bool Engaged = false;
        bool Locked = false;
        bool TargetOnScreen = false;
        float TargetX = 0.f;         // 0..1 of the screen, top-left origin
        float TargetY = 0.f;
        float TargetDistance = 0.f;
        bool TargetHuman = true;
        int Candidates = 0;
        float FovRadius = 0.f;       // fraction of the screen height
        bool AimHoldOn = false;
    };

    void Publish(const State& state);
    State Read();
}
