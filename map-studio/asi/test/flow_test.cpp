// g++ -std=c++17 -Wall flow_test.cpp -o flow_test && ./flow_test
#include "../editor_flow.h"
#include <stdio.h>
static int fails, checks;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; printf("line %d: %s\n", __LINE__, #x); } } while (0)
struct Rig {
    Flow f; FlowIn in; Rig() { in.dt = 1 / 60.0f; f.step(in); }
    FlowOut hold(uint16_t b) { in.held = b; return f.step(in); }
    FlowOut press(uint16_t b) { hold(0); FlowOut o = hold(b); hold(0); return o; }
    int count(uint16_t b, FlowAct a, int frames) { hold(0); int n = 0; for (int i = 0; i < frames; ++i) n += hold(b).act == a; hold(0); return n; }
};
int main() {
    { Flow f; FlowIn in; in.held = bA; in.hand = hBrush; CHECK(f.step(in).act == aNone); CHECK(!f.step(in).useHeld); }   // held while the editor opens: nothing
    { Rig r; CHECK(r.press(bA).act == aNothing); r.in.hover = true; CHECK(r.press(bA).act == aPick); CHECK(r.press(bX).act == aDelete); CHECK(r.press(bY).act == aCopy); CHECK(r.press(bB).act == aNone); }
    { Rig r; r.in.hand = hPiece; CHECK(r.press(bA).act == aUse); CHECK(!r.hold(bA).useHeld); r.hold(0); CHECK(r.press(bB).act == aPutAway); CHECK(r.press(bX).act == aTurnLeft); CHECK(r.press(bY).act == aTurnRight);
      CHECK(r.count(bX, aTurnLeft, 60) >= 5); CHECK(r.count(bX, aTurnLeft, 15) == 1); CHECK(r.hold(bUp).lift == 1); CHECK(r.hold(bDown).lift == -1); }
    // B never undoes, however often it is pressed
    for (int h = 0; h < 5; ++h) { Rig r; r.in.hand = (FlowHand)h; r.in.hover = true; for (int i = 0; i < 40; ++i) { const FlowAct a = r.press(bB).act; CHECK(a != aUndo && a != aDelete); } }
    { Rig r; CHECK(r.press(bLeft).act == aUndo); CHECK(r.press(bRight).act == aRedo); CHECK(r.count(bLeft, aUndo, 200) == 1); }   // held: one step only
    { Rig r; r.in.hand = hBrush; CHECK(r.hold(bA).act == aUse); CHECK(r.hold(bA).useHeld); CHECK(r.hold(bA | bUp).size == 1); CHECK(!r.hold(0).useHeld); CHECK(r.hold(bDown).size == -1); CHECK(r.press(bX).act == aNone); }
    { Rig r; r.in.hand = hBrush; r.in.ground = true; CHECK(r.hold(bX).act == aUse); CHECK(r.hold(bX).useHeld); CHECK(r.hold(bX | bA).act == aNone); CHECK(r.hold(bA).act == aNone); CHECK(!r.hold(bA).useHeld); r.hold(0); FlowOut o = r.hold(bY); CHECK(o.act == aUse && o.n == 2); r.hold(0); o = r.hold(bA); CHECK(o.act == aUse && o.n == 0); r.hold(0); CHECK(r.hold(bX).n == 1); }   // dig, smooth, add
    { Rig r; r.f.go(fMaps); r.in.rows = 3; CHECK(!r.f.camera()); CHECK(r.press(bDown).n == 1); CHECK(r.press(bA).act == aRowUse); CHECK(r.press(bX).act == aMapEdit); CHECK(r.press(bY).act == aMapMore); CHECK(r.press(bB).act == aMapBack); CHECK(r.press(bStart).act == aMapBack); r.in.typing = true; CHECK(r.press(bX).act == aNone); CHECK(r.press(bA).act == aTypeEnd); }
    { Rig r; r.in.hand = hBrush; r.in.tiles = 20; r.in.cols = 6; CHECK(r.press(bRB).act == aLibOpen); r.f.go(fLibrary); CHECK(!r.f.camera());
      CHECK(r.press(bRight).n == 1); r.in.tile = 5; CHECK(r.press(bDown).n == 11); r.in.tile = 17; CHECK(r.press(bDown).n == 19); r.in.tile = 19; CHECK(r.press(bDown).act == aNone); CHECK(r.press(bUp).n == 13);
      r.hold(0); CHECK(r.hold(bA).act == aLibTake); r.f.go(fBuild); CHECK(r.hold(bA).act == aNone); CHECK(!r.hold(bA).useHeld); r.hold(0); CHECK(r.hold(bA).useHeld); }   // the A that took the tile paints nothing
    { Rig r; r.f.go(fLibrary); r.in.tiles = 9; r.in.cols = 3; r.in.sx = 1; int n = 0; for (int i = 0; i < 60; ++i) n += r.f.step(r.in).act == aLibMove; CHECK(n >= 5 && n <= 9); }
    { Rig r; r.f.go(fMenu); r.in.rows = 4; CHECK(r.press(bUp).n == 3); r.in.row = 3; CHECK(r.press(bDown).n == 0); CHECK(r.press(bRight).act == aRowSet); CHECK(r.press(bA).act == aRowUse); CHECK(r.press(bB).act == aMenuBack); CHECK(r.press(bStart).act == aMenuClose); }
    { Rig r; r.in.hand = hCarry; CHECK(r.press(bRS).act == aAdjOpen); r.f.go(fAdjust); CHECK(r.f.camera()); r.in.rows = 3; CHECK(r.press(bB).act == aAdjClose); }
    { Rig r; r.in.typing = true; r.in.hand = hPiece; CHECK(r.press(bX).act == aNone); CHECK(r.press(bA).act == aTypeEnd); }
    printf("%d checks, %d failed\n", checks, fails); return fails != 0;
}
