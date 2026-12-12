#include "Common.hpp"

#include "Functions/AimAssist/HudState.h"

namespace Features::Aim::Hud
{
    static std::mutex s_Mutex;
    static State s_Latest;

    void Publish(const State& state)
    {
        std::lock_guard lock(s_Mutex);
        s_Latest = state;
    }

    State Read()
    {
        std::lock_guard lock(s_Mutex);
        return s_Latest;
    }
}
