// AC4LivingCaribbean N28 - a deadline that only counts played time: pauses, loading and time away from the game move it on.
#pragma once
#include <stdint.h>
struct PlayedClock {
    int64_t last = 0, start = 0, end = 0; long ticks = 0;
    void Begin(int64_t now, int64_t len, long tk) { last = start = now; end = now + len; ticks = tk; }
    // about once a second; tk = the player's update count, which stands still while the game is paused (0 = not counted here)
    void Step(int64_t now, long tk)
    {
        const int64_t d = now - last; int64_t move = 0;
        if (d < 0 || (tk != 0 && tk == ticks)) move = d; else if (d > 2500) move = d - 1000;   // the PC's clock went back / paused / loading
        start += move; end += move; last = now; ticks = tk;
    }
    bool Over() const { return last >= end; }
    int Seconds() const { return (int)((last - start) / 1000); }
};
