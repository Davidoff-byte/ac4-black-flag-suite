#pragma once
// What the pad does in the editor. Pure logic, no game and no Windows, so asi/test/flow_test.cpp runs it anywhere.
//
// One rule: a button does one thing at a time, and the screen names it. No button pairs.
//   Build    the empty view. Sticks fly, triggers go down and up, LB flies fast (the camera reads those itself).
//   Library  RB: everything that can be put down or painted, one list of kinds.
//   Adjust   RS: fine settings of what is in hand or under the cursor.
//   Menu     START: save, time and weather, quest, older versions, leave.
//   Maps     from the pause menu or the menu: every map, new ones, and the way back to the Caribbean (maps_game.inl).
#include <initializer_list>
#include <stdint.h>

enum : uint16_t { bUp = 1, bDown = 2, bLeft = 4, bRight = 8, bStart = 0x10, bBack = 0x20, bLS = 0x40, bRS = 0x80, bLB = 0x100, bRB = 0x200, bA = 0x1000, bB = 0x2000, bX = 0x4000, bY = 0x8000 };

enum FlowMode { fBuild, fLibrary, fAdjust, fMenu, fMaps };
enum FlowHand { hEmpty, hPiece, hCarry, hBrush, hPath };   // hPath: roads, the play area, a soldier's walk, the arrival point: A sets points

enum FlowAct {
    aNone,
    aPick, aDelete, aCopy,                      // empty hand, on what the cursor lights up
    aUse, aPutAway,                             // A and B with something in hand
    aTurnLeft, aTurnRight,                      // 15 degree steps, repeating
    aUndo, aRedo, aPlay,
    aLibOpen, aLibCat, aLibMove, aLibTake, aLibBack, aLibSearch, aLibClose,   // n: -1 / +1 for aLibCat, the new tile for aLibMove
    aAdjOpen, aAdjClose, aMenuOpen, aMenuBack, aMenuClose,
    aRow, aRowSet, aRowUse,                     // n: the new row / -1 or +1 on the row's value / A on the row
    aMapEdit, aMapMore, aMapBack,               // X, Y and B on the maps
    aTypeEnd, aNothing                          // aNothing: a press that has no use here (say why)
};

struct FlowIn {
    uint16_t held = 0; float sx = 0, sy = 0; float dt = 0;   // buttons; the left stick (-1..1, up = +1)
    FlowHand hand = hEmpty; bool hover = false, ground = false;   // ground: the brush in hand works on the ground. hover: an empty hand is over something it can take
    bool typing = false;                          // the keyboard is typing a name or a search
    int tiles = 0, tile = 0, cols = 1, rows = 0, row = 0;
};
struct FlowOut { FlowAct act = aNone; int n = 0; bool useHeld = false; float lift = 0, size = 0; };   // lift, size: -1..1 while held; aUse with a ground brush, n: 0 A (what the brush does), 1 X dig, 2 Y smooth

struct Flow {
    FlowMode mode = fBuild;
    bool camera() const { return mode == fBuild || mode == fAdjust; }   // the sticks fly

    void reset() { mode = fBuild; wait = 0xFFFF; prev = 0xFFFF; t = 0; }
    void go(FlowMode m) { mode = m; wait = prev; t = 0; stroke = false; }   // what is held now does nothing until it is let go

    FlowOut step(const FlowIn& in) {
        FlowOut o; wait &= in.held;
        const uint16_t b = in.held & ~wait, d = b & ~prev; const uint16_t was = in.held; struct Keep { uint16_t& p; uint16_t v; ~Keep() { p = v; } } keep{ prev, was };
        if (!(b & strokeB)) stroke = false;
        if (in.typing) { if (d & (bA | bB | bStart)) { o.act = aTypeEnd; wait = in.held; } return o; }
        const int nav = navigate(in, b, mode == fLibrary || mode == fMenu || mode == fMaps);   // a direction: pressed, or held and repeating
        switch (mode) {
        case fBuild: build(in, b, d, o); break;
        case fLibrary:
            if (d & bB) o.act = aLibBack;
            else if (d & bStart) o.act = aLibClose;
            else if (d & bRB) { o.act = aLibCat; o.n = 1; }
            else if (d & bLB) { o.act = aLibCat; o.n = -1; }
            else if (d & bY) o.act = aLibSearch;
            else if ((d & bA) && in.tiles) o.act = aLibTake;
            else if (nav && in.tiles) { const int to = tileTo(in, nav); if (to != in.tile) { o.act = aLibMove; o.n = to; } }
            break;
        case fAdjust:
            if (d & (bB | bRS | bStart)) o.act = aAdjClose; else rows(in, d, nav, o);
            break;
        case fMaps:
            if (d & (bB | bStart)) o.act = aMapBack; else if (d & bX) o.act = aMapEdit; else if (d & bY) o.act = aMapMore; else rows(in, d, nav, o);
            break;
        case fMenu:
            if (d & bStart) o.act = aMenuClose; else if (d & bB) o.act = aMenuBack; else rows(in, d, nav, o);
            break;
        }
        return o;
    }

private:
    uint16_t prev = 0xFFFF, wait = 0xFFFF; float t = 0; int dir = 0; bool stroke = false; uint16_t strokeB = bA;

    // Held: again after 0.35 s, then 9 times a second.
    bool repeat(float dt) { t += dt; if (t < 0.35f) return false; t -= 0.11f; return true; }
    int navigate(const FlowIn& in, uint16_t b, bool stick) {
        int now = (b & bUp) ? 1 : (b & bDown) ? 2 : (b & bLeft) ? 3 : (b & bRight) ? 4 : 0;
        if (!now && stick) { const float ax = in.sx < 0 ? -in.sx : in.sx, ay = in.sy < 0 ? -in.sy : in.sy; if (ax > 0.6f || ay > 0.6f) now = ay >= ax ? (in.sy > 0 ? 1 : 2) : (in.sx < 0 ? 3 : 4); }
        if (mode == fBuild) { dir = 0; return 0; }
        if (now != dir) { dir = now; t = 0; return now; }
        return now && repeat(in.dt) ? now : 0;
    }
    static int tileTo(const FlowIn& in, int nav) {
        const int c = in.cols < 1 ? 1 : in.cols, last = in.tiles - 1;
        if (nav == 3) return in.tile > 0 ? in.tile - 1 : 0;
        if (nav == 4) return in.tile < last ? in.tile + 1 : last;
        if (nav == 1) return in.tile >= c ? in.tile - c : in.tile;
        return in.tile + c <= last ? in.tile + c : in.tile / c < last / c ? last : in.tile;
    }
    void rows(const FlowIn& in, uint16_t d, int nav, FlowOut& o) {
        if (!in.rows) return;
        if (nav == 1) { o.act = aRow; o.n = (in.row + in.rows - 1) % in.rows; }
        else if (nav == 2) { o.act = aRow; o.n = (in.row + 1) % in.rows; }
        else if (nav) { o.act = aRowSet; o.n = nav == 3 ? -1 : 1; }
        else if (d & bA) o.act = aRowUse;
    }
    void build(const FlowIn& in, uint16_t b, uint16_t d, FlowOut& o) {
        if (d & bStart) { o.act = aMenuOpen; return; }
        if (d & bBack) { o.act = aPlay; return; }
        if (d & bRB) { o.act = aLibOpen; return; }
        if (d & bLeft) { o.act = aUndo; return; }
        if (d & bRight) { o.act = aRedo; return; }
        if (d & bRS) { o.act = in.hand != hEmpty || in.hover ? aAdjOpen : aNothing; return; }
        if (in.hand == hEmpty) {
            if (d & bA) o.act = in.hover ? aPick : aNothing;
            else if (d & bX) o.act = in.hover ? aDelete : aNothing;
            else if (d & bY) o.act = in.hover ? aCopy : aNothing;
            return;
        }
        if (d & bB) { o.act = aPutAway; return; }
        if (in.hand == hBrush) {   // one stroke at a time: another button does nothing until this one is let go
            if (!stroke) for (uint16_t k : { bA, bX, bY }) if ((d & k) && (k == bA || in.ground)) { o.act = aUse; o.n = k == bA ? 0 : k == bX ? 1 : 2; stroke = true; strokeB = k; break; }
            o.useHeld = stroke; o.size = (b & bUp ? 1.0f : 0.0f) - (b & bDown ? 1.0f : 0.0f); return;
        }
        if (d & bA) o.act = aUse;
        o.lift = (b & bUp ? 1.0f : 0.0f) - (b & bDown ? 1.0f : 0.0f);
        if (o.act) return;
        const int turn = (b & bX) ? 5 : (b & bY) ? 6 : 0;
        if (turn != dirTurn) { dirTurn = turn; t = 0; if (turn) o.act = turn == 5 ? aTurnLeft : aTurnRight; }
        else if (turn && repeat(in.dt)) o.act = turn == 5 ? aTurnLeft : aTurnRight;
    }
    int dirTurn = 0;
};
