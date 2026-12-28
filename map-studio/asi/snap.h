#pragma once
// Where a piece goes when it is put down: against a wall, under a roof, along a slope, or end to end with the piece beside it.
// Pure geometry, no game and no Windows, so asi/test/snap_test.cpp runs it anywhere.
//
// The game's own pieces follow two habits, read from the shapes of its 1,904 props (2026-12-28):
//   - What hangs on a wall has its origin on the wall and reaches away from it, nearly always along its own +x (lanterns, signs,
//     awnings, torches, balconies); a few along another side. Flat ones (shutters, cloths) have it in the middle of their thickness.
//   - Building parts are cut to a 3 m grid (some to whole metres) with the origin in a corner or in the middle. Their shapes stick
//     out over it by up to 0.4 m, so parts are joined by the grid size, not by the shape.
#include <math.h>
#include <string.h>
#include <vector>

struct SnapBox { float lo[3], hi[3]; };   // the piece's own frame, metres
inline bool BoxOf(const std::vector<float>& tris, SnapBox& b) {
    if (tris.size() < 9) return false;
    for (int k = 0; k < 3; ++k) b.lo[k] = 1e9f, b.hi[k] = -1e9f;
    for (size_t i = 0; i < tris.size(); ++i) { const int k = (int)(i % 3); if (tris[i] < b.lo[k]) b.lo[k] = tris[i]; if (tris[i] > b.hi[k]) b.hi[k] = tris[i]; }
    return true;
}

// The first triangle a ray meets. rows: the piece's axes in the world (their length is its scale), p: where it stands.
// t: how far along d (in d's lengths). n: the side that faces the ray, world, length 1.
inline bool RayShape(const float o[3], const float d[3], const float rows[9], const float p[3], const std::vector<float>& tris, float& t, float n[3]) {
    float a0[3], v[3];
    for (int i = 0; i < 3; ++i) { const float* q = rows + i * 3; const float l = q[0] * q[0] + q[1] * q[1] + q[2] * q[2]; if (l < 1e-6f) return false; a0[i] = v[i] = 0; for (int k = 0; k < 3; ++k) { a0[i] += q[k] * (o[k] - p[k]) / l; v[i] += q[k] * d[k] / l; } }
    float best = -1; size_t at = 0;
    for (size_t i = 0; i + 9 <= tris.size(); i += 9) {
        const float* a = &tris[i]; const float e1[3] = { a[3] - a[0], a[4] - a[1], a[5] - a[2] }, e2[3] = { a[6] - a[0], a[7] - a[1], a[8] - a[2] };
        const float h[3] = { v[1] * e2[2] - v[2] * e2[1], v[2] * e2[0] - v[0] * e2[2], v[0] * e2[1] - v[1] * e2[0] }, det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2]; if (fabsf(det) < 1e-9f) continue;
        const float s[3] = { a0[0] - a[0], a0[1] - a[1], a0[2] - a[2] }, u = (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]) / det; if (u < 0 || u > 1) continue;
        const float q[3] = { s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - s[0] * e1[2], s[0] * e1[1] - s[1] * e1[0] }, w = (v[0] * q[0] + v[1] * q[1] + v[2] * q[2]) / det; if (w < 0 || u + w > 1) continue;
        const float k = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) / det; if (k > 1e-4f && (best < 0 || k < best)) { best = k; at = i; }
    }
    if (best < 0) return false;
    float c[3][3]; for (int j = 0; j < 3; ++j) for (int k = 0; k < 3; ++k) c[j][k] = tris[at + j * 3] * rows[k] + tris[at + j * 3 + 1] * rows[3 + k] + tris[at + j * 3 + 2] * rows[6 + k];
    const float x[3] = { c[1][0] - c[0][0], c[1][1] - c[0][1], c[1][2] - c[0][2] }, y[3] = { c[2][0] - c[0][0], c[2][1] - c[0][1], c[2][2] - c[0][2] };
    n[0] = x[1] * y[2] - x[2] * y[1]; n[1] = x[2] * y[0] - x[0] * y[2]; n[2] = x[0] * y[1] - x[1] * y[0];
    const float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (l < 1e-12f) return false;
    const float s = (n[0] * d[0] + n[1] * d[1] + n[2] * d[2]) > 0 ? -1 / l : 1 / l; for (int k = 0; k < 3; ++k) n[k] *= s;
    t = best; return true;
}

// The way a wall piece faces, as the heading (radians) of "away from the wall" in its own frame. origin: its own origin goes on the wall.
struct WallSide { float yaw; bool origin; };
inline WallSide WallSideOf(const SnapBox& b) {
    static const float half = 1.5707963f; const float far_[4] = { b.hi[0], b.hi[1], -b.lo[0], -b.lo[1] }, back[4] = { -b.lo[0], -b.lo[1], b.hi[0], b.hi[1] };   // +x, +y, -x, -y
    int at = -1; float best = 0;
    for (int k = 0; k < 4; ++k) {
        if (far_[k] < 0.2f || back[k] > 0.8f || back[k] > (far_[k] > 3 ? 0.25f : 0.45f) * far_[k] || back[k] < -0.1f) continue;
        const float s = 1 - (back[k] > 0 ? back[k] : 0) / far_[k] + (k == 0 ? 0.35f : 0);   // +x is the game's habit
        if (s > best) { best = s; at = k; }
    }
    if (at >= 0) return { at * half, true };
    return { b.hi[0] - b.lo[0] <= b.hi[1] - b.lo[1] ? 0 : half, false };   // flat: across its thin side
}
// How far a piece turned by yaw reaches back along n (level) from its origin: pushed out by this, it touches a wall instead of standing in it.
inline float Reach(const SnapBox& b, float yaw, const float n[3]) {
    const float c = cosf(yaw), s = sinf(yaw), a[2] = { n[0] * c + n[1] * s, -n[0] * s + n[1] * c }; float r = 0;
    for (int k = 0; k < 2; ++k) r += a[k] * (a[k] > 0 ? b.lo[k] : b.hi[k]);
    return -r;
}
inline float HangDrop(const SnapBox& b) { return b.hi[2] > 0.15f || b.hi[2] < -0.5f ? b.hi[2] : 0; }   // from the roof down to its origin
// The lean (about its own x, then the engine's order: sideways, forward, turn) that lays a piece turned by yaw on a slope.
inline void SlopeLean(const float n[3], float yaw, float& fwd, float& side) {
    const float c = cosf(yaw), s = sinf(yaw), x = n[0] * c + n[1] * s, y = -n[0] * s + n[1] * c;
    side = asinf(x < -1 ? -1 : x > 1 ? 1 : x); fwd = atan2f(-y, n[2]);
}

// ---- end to end
struct SnapPiece { SnapBox b; float p[3], yaw; };
inline float GridSize(float v) {   // a side of a building part, by the grid it was cut to
    if (fabsf(v) <= 0.4f) return 0;
    const float t = floorf(v / 3 + 0.5f) * 3; if (fabsf(v - t) <= 0.4f) return t;
    const float w = floorf(v + 0.5f); return fabsf(v - w) <= 0.21f ? w : v;
}
struct Plan2 { float lo[2], hi[2]; int longAx; bool thin; float mid; };   // from above; mid: where its line runs across the thin side
inline Plan2 PlanOf(const SnapBox& b) {
    Plan2 r{}; for (int k = 0; k < 2; ++k) { r.lo[k] = b.lo[k]; r.hi[k] = b.hi[k]; if (b.hi[k] - b.lo[k] >= 1.5f) { const float l = GridSize(b.lo[k]), h = GridSize(b.hi[k]); if (h - l > 1) r.lo[k] = l, r.hi[k] = h; } }
    r.longAx = r.hi[0] - r.lo[0] >= r.hi[1] - r.lo[1] ? 0 : 1; const int s = 1 - r.longAx; r.thin = r.hi[s] - r.lo[s] < 1.5f && r.hi[r.longAx] - r.lo[r.longAx] >= 1.5f;
    r.mid = r.lo[s] <= 0.1f && r.hi[s] >= -0.1f ? 0 : (r.lo[s] + r.hi[s]) / 2; return r;
}
inline bool SnapSized(const SnapBox& b) { const float x = b.hi[0] - b.lo[0], y = b.hi[1] - b.lo[1]; return (x >= 1.5f || y >= 1.5f) && x <= 26 && y <= 26; }
// `at`, `yaw`: where the piece in hand would go. True: they were moved so that it joins one of `near_`.
inline bool SnapTo(const SnapBox& box, const std::vector<SnapPiece>& near_, float at[3], float& yaw) {
    if (!SnapSized(box)) return false;
    const float half = 1.5707963f; const Plan2 me = PlanOf(box); const float longest = me.hi[me.longAx] - me.lo[me.longAx];
    float best = longest * 0.35f < 1.5f ? longest * 0.35f : 1.5f, bp[3] = {}, by = 0; bool got = false;
    auto mid = [](const Plan2& q, const float p[3], float y, float o[2]) { const float mx = (q.lo[0] + q.hi[0]) / 2, my = (q.lo[1] + q.hi[1]) / 2, c = cosf(y), s = sinf(y); o[0] = p[0] + mx * c - my * s; o[1] = p[1] + mx * s + my * c; };
    auto offer = [&](float x, float y, float z, float q) {
        const float d = hypotf(x - at[0], y - at[1]); if (d >= best || fabsf(z - at[2]) > 1.5f) return;
        const float np[3] = { x, y, z }; float a[2]; mid(me, np, q, a);
        for (auto& o : near_) { const Plan2 r = PlanOf(o.b); float m[2]; mid(r, o.p, o.yaw, m); if (hypotf(a[0] - m[0], a[1] - m[1]) < 0.4f && fabsf(o.p[2] - z) < 1) return; }   // one stands there already
        best = d; memcpy(bp, np, 12); by = q; got = true;
    };
    for (auto& o : near_) {
        if (!SnapSized(o.b) || hypotf(o.p[0] - at[0], o.p[1] - at[1]) > 45) continue;
        const Plan2 r = PlanOf(o.b); const float turn = floorf((yaw - o.yaw) / half + 0.5f), off = yaw - o.yaw - turn * half, c = cosf(o.yaw), s = sinf(o.yaw);
        auto world = [&](float x, float y, float w[2]) { w[0] = o.p[0] + x * c - y * s; w[1] = o.p[1] + x * s + y * c; };
        if (me.thin && r.thin) {   // walls, fences: end on end, at any angle; straight and square when nearly so
            const float q = fabsf(off) < 0.18f ? o.yaw + turn * half : yaw, cq = cosf(q), sq = sinf(q);
            for (int e = 0; e < 2; ++e) for (int f = 0; f < 2; ++f) {
                float te[2], me2[2], w[2]; te[r.longAx] = e ? r.hi[r.longAx] : r.lo[r.longAx]; te[1 - r.longAx] = r.mid; me2[me.longAx] = f ? me.hi[me.longAx] : me.lo[me.longAx]; me2[1 - me.longAx] = me.mid;
                world(te[0], te[1], w); offer(w[0] - (me2[0] * cq - me2[1] * sq), w[1] - (me2[0] * sq + me2[1] * cq), o.p[2], q);
            }
            continue;
        }
        if (fabsf(off) > 0.35f) continue;
        // side on side: my box as it lies in the other's frame
        const int k = (((int)turn % 4) + 4) % 4; float lo[2], hi[2];
        switch (k) { case 0: lo[0] = me.lo[0]; hi[0] = me.hi[0]; lo[1] = me.lo[1]; hi[1] = me.hi[1]; break; case 1: lo[0] = -me.hi[1]; hi[0] = -me.lo[1]; lo[1] = me.lo[0]; hi[1] = me.hi[0]; break;
                     case 2: lo[0] = -me.hi[0]; hi[0] = -me.lo[0]; lo[1] = -me.hi[1]; hi[1] = -me.lo[1]; break; default: lo[0] = me.lo[1]; hi[0] = me.hi[1]; lo[1] = -me.hi[0]; hi[1] = -me.lo[0]; }
        for (int ax = 0; ax < 2; ++ax) for (int e = 0; e < 2; ++e) {
            float q[2]; q[ax] = e ? r.hi[ax] - lo[ax] : r.lo[ax] - hi[ax];
            for (float l : { r.lo[1 - ax] - lo[1 - ax], r.hi[1 - ax] - hi[1 - ax], (r.lo[1 - ax] + r.hi[1 - ax] - lo[1 - ax] - hi[1 - ax]) / 2 }) { q[1 - ax] = l; float w[2]; world(q[0], q[1], w); offer(w[0], w[1], o.p[2], o.yaw + turn * half); }
        }
    }
    if (got) { memcpy(at, bp, 12); yaw = by; } return got;
}
