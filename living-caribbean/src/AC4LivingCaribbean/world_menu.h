// AC4LivingCaribbean N30 - the pause menu, asked for at an object in the world. The rules only: no game address, no clock of its own (work\phase7\n30-world\world_test.cpp runs this file).
//   IDLE   nothing asked                WANT    LB was held at a lit spot, waits for free play
//   SENT   the game was asked to open its pause menu; for 3 s our page may be opened instead of the root, once
//   SHOWN  our page is open             CLOSING the menu came without our page: it is asked to close
//   SETTLE nothing is open any more; half a second later, and as soon as play is free again, the small choice window may open instead
// Never two windows: the choice window is given out only when nothing has been open for kSettle. An ordinary press of the pause button finds IDLE and gets no.
#pragma once
#include <stdint.h>

struct WorldMenu {
    enum State { IDLE = 0, WANT, SENT, SHOWN, CLOSING, SETTLE };
    enum Act { A_NONE = 0, A_CLOSE, A_CHOICE };              // what the worker has to do now
    enum End { E_NONE = 0, E_OK, E_CHOICE, E_LEFT_OPEN, E_DROPPED, E_CLEARED, E_BACKED_OUT };   // how the last one ended, for the journal
    static const uint32_t kFree = 2000, kWantFor = 1500, kLimit = 3000, kCloseFor = 2500, kSettle = 500, kCalmFor = 5000, kGone = 300; static const int kMaxFails = 2, kMaxCloses = 2;

    State st = IDLE; End end = E_NONE; int fails = 0, closes = 0, spot = -1, tab = 0, row = -1; bool taken = false, page = false, seen = false, world = false;
    uint32_t at = 0, gone = 0, freeAt = 0, took = 0; bool isFree = false, wasGone = false;   // took = ms from the request to our page

    void Free(bool calm, uint32_t now) { if (!calm) isFree = false; else if (!isFree) { isFree = true; freeAt = now; } }
    bool FreeNow(uint32_t now) const { return isFree && now - freeAt >= kFree; }
    bool Busy() const { return st != IDLE; }
    bool Works() const { return fails < kMaxFails; }
    bool Ask(int s, int t, int r, uint32_t now) { if (st != IDLE || !Works()) return false; st = WANT; at = now; spot = s; tab = t; row = r; taken = page = seen = world = wasGone = false; closes = 0; end = E_NONE; return true; }
    bool Send(uint32_t now) { if (st != WANT || !FreeNow(now)) return false; st = SENT; at = now; return true; }   // game tick: true = ask the game now
    void SendFailed(uint32_t now) { if (st != SENT) return; ++fails; Settle(now); }
    bool Direct(uint32_t now) { if (st != SENT || taken || now - at >= kLimit) return false; taken = world = true; return true; }   // the root page's question; yes once
    bool FromWorld() const { return world; }   // our page's question: B goes back to the game
    void PageOpen(bool open) { page = open; }
    void Clear() { if (st != IDLE) Finish(E_CLEARED); world = false; }   // a load, a death, another world, a fight
    // worker, every 50 ms. open = the game shows a page or a window of its own (its pause menu too)
    Act Tick(bool open, uint32_t now)
    {
        if (open) { seen = true; wasGone = false; } else if (!wasGone) { wasGone = true; gone = now; }
        switch (st) {
        case IDLE: if (!open && !page) world = false; return A_NONE;
        case WANT: if (open || now - at >= kWantFor + kFree) Finish(E_DROPPED); return A_NONE;
        case SENT:
            if (taken && page) { st = SHOWN; took = now - at; return A_NONE; }
            if (taken && seen && !open && now - gone >= kGone) { Finish(E_BACKED_OUT); return A_NONE; }   // the player closed it before our page was there
            if (now - at < kLimit) return A_NONE;
            ++fails; taken = false; if (open) return Close(now); Settle(now); return A_NONE;
        case SHOWN: if (!open && !page && now - gone >= kGone) { world = false; Finish(E_OK); } return A_NONE;
        case CLOSING:
            if (!open) { Settle(now); return A_NONE; }
            if (now - at >= kCloseFor) { if (closes < kMaxCloses) return Close(now); Finish(E_LEFT_OPEN); }   // it stays an ordinary pause menu, B closes it
            return A_NONE;
        case SETTLE:
            if (open) { if (closes < kMaxCloses) return Close(now); Finish(E_LEFT_OPEN); return A_NONE; }   // it came late
            if (now - at < kSettle || now - gone < kSettle) return A_NONE;
            if (!isFree) { if (now - at >= kCalmFor) Finish(E_DROPPED); return A_NONE; }   // run N30-W1: the HUD was back 9 ms after the half second, and the window was refused. It waits for the game now
            Finish(E_CHOICE); return A_CHOICE;
        }
        return A_NONE;
    }
private:
    void Settle(uint32_t now) { st = SETTLE; at = now; }
    Act Close(uint32_t now) { st = CLOSING; at = now; ++closes; return A_CLOSE; }
    void Finish(End e) { st = IDLE; end = e; taken = false; }
};
