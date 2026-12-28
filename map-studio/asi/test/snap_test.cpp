// g++ -std=c++17 -Wall snap_test.cpp -o snap_test && ./snap_test
#include "../snap.h"
#include <stdio.h>
static int fails, checks;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; printf("line %d: %s\n", __LINE__, #x); } } while (0)
static bool Is(float a, float b, float e = 0.002f) { return fabsf(a - b) < e; }
static const float kPi = 3.14159265f, kH = kPi / 2;
static std::vector<float> Cube(const SnapBox& b) {   // 12 triangles
    std::vector<float> v; const int f[6][4] = { { 0, 1, 3, 2 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 }, { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 3, 7, 5 } };
    for (auto& q : f) for (int i : { 0, 1, 2, 0, 2, 3 }) for (int k = 0; k < 3; ++k) v.push_back((q[i] >> k & 1) ? b.hi[k] : b.lo[k]);
    return v;
}
int main() {
    const float I[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; float t, n[3];
    {   // the ray: front, top, a turned and a twice as big piece, a miss, from inside
        const SnapBox b{ { -1, -1, 0 }, { 1, 1, 2 } }; const auto c = Cube(b); SnapBox g; CHECK(BoxOf(c, g) && g.lo[0] == -1 && g.hi[2] == 2);
        const float p[3] = { 10, 0, 0 }, o[3] = { 0, 0, 1 }, d[3] = { 1, 0, 0 }; CHECK(RayShape(o, d, I, p, c, t, n) && Is(t, 9) && Is(n[0], -1));
        const float up[3] = { 10, 0.2f, 9 }, dn[3] = { 0, 0, -1 }; CHECK(RayShape(up, dn, I, p, c, t, n) && Is(t, 7) && Is(n[2], 1));
        const float q = sqrtf(0.5f), r45[9] = { q, q, 0, -q, q, 0, 0, 0, 1 }; const float o2[3] = { 0, 0.1f, 1 }; CHECK(RayShape(o2, d, r45, p, c, t, n) && Is(t, 10 - sqrtf(2.0f) + 0.1f) && Is(n[0], -q) && Is(n[1], q));
        const float big[9] = { 2, 0, 0, 0, 2, 0, 0, 0, 2 }; CHECK(RayShape(o, d, big, p, c, t, n) && Is(t, 8) && Is(n[0], -1));
        const float away[3] = { 0, 5, 1 }; CHECK(!RayShape(away, d, I, p, c, t, n)); const float bk[3] = { -1, 0, 0 }; CHECK(!RayShape(o, bk, I, p, c, t, n));
        const float in[3] = { 10, 0, 1 }; CHECK(RayShape(in, d, I, p, c, t, n) && Is(t, 1) && n[0] < 0);
    }
    {   // which way wall pieces face: real boxes
        const SnapBox lantern{ { -0.09f, -0.16f, -1.10f }, { 1.94f, 0.15f, 0 } }, sign{ { -0.28f, -0.15f, -1.84f }, { 1.74f, 0.16f, 0.14f } }, ext{ { -0.12f, -0.35f, -0.52f }, { 0.12f, 0, 0.01f } },
            shutter{ { -0.70f, -0.06f, -1.04f }, { 0.71f, 0.09f, 1.03f } }, warShutter{ { -0.07f, -0.70f, -0.76f }, { 0.09f, 0.70f, 0.76f } }, awning{ { -0.02f, -0.01f, -0.89f }, { 1.15f, 6.07f, 0.57f } }, roofAwn{ { -1.57f, -6.02f, -0.74f }, { 0.14f, 0.07f, 0.14f } };
        CHECK(Is(WallSideOf(lantern).yaw, 0) && WallSideOf(lantern).origin); CHECK(Is(WallSideOf(sign).yaw, 0) && WallSideOf(sign).origin); CHECK(Is(WallSideOf(awning).yaw, 0));
        CHECK(Is(WallSideOf(ext).yaw, 3 * kH) && WallSideOf(ext).origin); CHECK(Is(WallSideOf(shutter).yaw, kH) && !WallSideOf(shutter).origin); CHECK(Is(WallSideOf(warShutter).yaw, 0) && !WallSideOf(warShutter).origin); (void)roofAwn;
        const float nx[3] = { 1, 0, 0 }, ny[3] = { 0, 1, 0 }; CHECK(Is(Reach(lantern, 0, nx), 0.09f)); CHECK(Is(Reach(lantern, kH, ny), 0.09f)); CHECK(Is(Reach(lantern, kPi, nx), 1.94f)); CHECK(Is(Reach(shutter, -kH, nx), 0.06f));
        CHECK(HangDrop(lantern) == 0); CHECK(Is(HangDrop({ { 0, 0, -1.52f }, { 1, 1, 1.14f } }), 1.14f)); CHECK(HangDrop({ { 0, 0, -1.84f }, { 1, 1, 0.06f } }) == 0);
    }
    for (float yaw : { 0.0f, 0.7f, 2.0f, -2.5f }) for (float a : { 0.0f, 1.0f, 3.0f, 5.0f }) {   // the lean puts the piece's up on the slope's normal, in the order the engine's Pose turns
        const float s = 0.4f, nn[3] = { sinf(s) * cosf(a), sinf(s) * sinf(a), cosf(s) }; float f, sd; SlopeLean(nn, yaw, f, sd);
        const float v1[3] = { sinf(sd), 0, cosf(sd) }, v2[3] = { v1[0], v1[1] * cosf(f) - v1[2] * sinf(f), v1[1] * sinf(f) + v1[2] * cosf(f) }, up[3] = { v2[0] * cosf(yaw) - v2[1] * sinf(yaw), v2[0] * sinf(yaw) + v2[1] * cosf(yaw), v2[2] };
        CHECK(Is(up[0], nn[0]) && Is(up[1], nn[1]) && Is(up[2], nn[2]));
    }
    CHECK(GridSize(-0.37f) == 0); CHECK(GridSize(6.26f) == 6); CHECK(GridSize(9.16f) == 9); CHECK(GridSize(-2.89f) == -3); CHECK(GridSize(5.19f) == 5); CHECK(Is(GridSize(4.65f), 4.65f)); CHECK(GridSize(20.56f) == 21 || GridSize(20.56f) == 20.56f);
    const SnapBox f3{ { -0.25f, -0.21f, -1 }, { 3.07f, 0.09f, 1.27f } }, f6{ { 0.05f, -0.33f, -1 }, { 5.95f, 0.20f, 1.28f } }, dock{ { -0.37f, -0.19f, -0.61f }, { 6.26f, 9.16f, 0.11f } }, small{ { -0.03f, -6.06f, -0.44f }, { 2.99f, 0.10f, 0.05f } };
    for (float base : { 0.0f, 0.5f, 2.2f }) {   // fences, in any heading of the first one
        auto W = [&](float x, float y, float o[2]) { o[0] = 100 + x * cosf(base) - y * sinf(base); o[1] = 50 + x * sinf(base) + y * cosf(base); };
        std::vector<SnapPiece> v{ { f3, { 100, 50, 2 }, base } }; float w[2];
        { W(3.6f, 0.4f, w); float at[3] = { w[0], w[1], 2.3f }, y = base + 0.1f; CHECK(SnapTo(f6, v, at, y)); W(3, 0, w); CHECK(Is(at[0], w[0]) && Is(at[1], w[1]) && at[2] == 2 && Is(y, base)); }
        { W(3.3f, 0.2f, w); float at[3] = { w[0], w[1], 2 }, y = base + 0.6f; CHECK(SnapTo(f3, v, at, y)); W(3, 0, w); CHECK(Is(at[0], w[0]) && Is(at[1], w[1]) && Is(y, base + 0.6f)); }   // round a bend
        { W(-3.4f, 0, w); float at[3] = { w[0], w[1], 2 }, y = base; CHECK(SnapTo(f3, v, at, y)); W(-3, 0, w); CHECK(Is(at[0], w[0]) && Is(at[1], w[1])); }
        { W(0.2f, 0.1f, w); float at[3] = { w[0], w[1], 2 }, y = base; CHECK(!SnapTo(f3, v, at, y)); }   // not on top of the first
        { W(3, 0, w); v.push_back({ f3, { w[0], w[1], 2 }, base }); float at[3] = { w[0], w[1], 2 }, y = base; const bool s = SnapTo(f3, v, at, y); CHECK(!s || hypotf(at[0] - w[0], at[1] - w[1]) > 0.4f); }   // nor where one stands
        { W(3.2f, 0, w); float at[3] = { w[0], w[1], 9 }, y = base; CHECK(!SnapTo(f3, v, at, y)); }   // a storey higher
        { W(20, 20, w); float at[3] = { w[0], w[1], 2 }, y = base; CHECK(!SnapTo(f3, v, at, y)); }
        // docks: side on side, corners in line, also of two sizes and turned
        std::vector<SnapPiece> d{ { dock, { 100, 50, 0 }, base } };
        { W(6.8f, 0.5f, w); float at[3] = { w[0], w[1], 0.3f }, y = base - 0.2f; CHECK(SnapTo(dock, d, at, y)); W(6, 0, w); CHECK(Is(at[0], w[0]) && Is(at[1], w[1]) && Is(y, base)); }
        { W(6.5f, 6.4f, w); float at[3] = { w[0], w[1], 0 }, y = base; CHECK(SnapTo(small, d, at, y)); W(6, 6, w); CHECK(Is(at[0], w[0]) && Is(at[1], w[1])); }
        { W(0.4f, 9.3f, w); float at[3] = { w[0], w[1], 0 }, y = base + kH; CHECK(SnapTo(small, d, at, y)); W(0, 9, w); CHECK(Is(at[0], w[0]) && Is(at[1], w[1]) && Is(y, base + kH)); }   // a quarter turn: its 6 m side along the 6 m side
        { W(6.5f, 0.2f, w); float at[3] = { w[0], w[1], 0 }, y = base + 0.7f; CHECK(!SnapTo(dock, d, at, y)); }   // broad parts do not join askew
    }
    { const SnapBox crate{ { -0.5f, -0.5f, 0 }, { 0.5f, 0.5f, 1 } }; std::vector<SnapPiece> v{ { crate, { 0, 0, 0 }, 0 } }; float at[3] = { 1.1f, 0, 0 }, y = 0; CHECK(!SnapTo(crate, v, at, y)); }   // small things stay free
    printf("%d checks, %d failed\n", checks, fails); return fails != 0;
}
