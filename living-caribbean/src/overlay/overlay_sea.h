// AC4 Living Caribbean - drawing for the name tags, the sea chart and the pause-page panel. Dear ImGui draw lists only (no
// Windows, no D3D), so the same code is drawn off-screen by work/phase7/tools/preview.cpp.
#pragma once

#include "imgui/imgui.h"
#include "overlay_types.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace seaui {

inline ImU32 Rgb(unsigned rgb, float a) { return IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, (int)(255.0f * (a < 0 ? 0 : (a > 1 ? 1 : a)) + 0.5f)); }
const unsigned kGold = 0xE8C878, kInk = 0xF2EFE4, kDim = 0x9FB4B8, kAlert = 0xFF7A55;

inline void ShadowText(ImDrawList* dl, ImFont* f, float sz, ImVec2 p, ImU32 col, const char* t, float a)
{
    const float o = sz * 0.07f > 1.0f ? sz * 0.07f : 1.0f;
    dl->AddText(f, sz, ImVec2(p.x + o, p.y + o), IM_COL32(0, 0, 0, (int)(200 * a)), t);
    dl->AddText(f, sz, p, col, t);
}

// ---- name tags ---------------------------------------------------------------------------------------------------
// nx / ny are in half screen heights from the centre (right, up). A tag outside the frame, or behind the camera, is drawn
// only when it asks for it (edge = 1, the hunted captain): as an arrow on an ellipse inside the frame.
inline void DrawTags(ImDrawList* dl, ImFont* f, const OverlayTag* t, int n, float W, float H)
{
    const float base = H * 0.0215f;
    // N28m: flagships first, then the nearest; a ship's name that would run into one already drawn is left out
    ImVec4 used[OVERLAY_TAGS_MAX + 1]; int usedN = 0;
    int idx[OVERLAY_TAGS_MAX]; if (n > OVERLAY_TAGS_MAX) n = OVERLAY_TAGS_MAX;
    for (int i = 0; i < n; ++i) idx[i] = i;
    for (int i = 1; i < n; ++i) for (int j = i; j > 0 && (t[idx[j]].lead != t[idx[j - 1]].lead ? t[idx[j]].lead > t[idx[j - 1]].lead : t[idx[j]].dist_m < t[idx[j - 1]].dist_m); --j) { const int k = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = k; }
    for (int i = 0; i < n; ++i) if (t[i].edge == 2 && !t[i].behind) {   // N28s: "release wheel (hold)" above the helmsman's head: from its button to the end of its text
        const float x = W * 0.5f + t[i].nx * H * 0.5f, y = H * 0.5f - t[i].ny * H * 0.5f; used[usedN++] = ImVec4(x - H * 0.035f, y - H * 0.035f, x + H * 0.26f, y + H * 0.035f); break; }
    for (int q = 0; q < n; ++q) {
        const OverlayTag& g = t[idx[q]]; if (g.edge == 2) continue;
        float x = W * 0.5f + g.nx * H * 0.5f, y = H * 0.5f - g.ny * H * 0.5f;
        const float mx = W * 0.06f, my = H * 0.10f;
        const bool off = g.behind || x < mx || x > W - mx || y < my || y > H * 0.86f;
        char dist[24];
        if (g.dist_m >= 1000.0f) snprintf(dist, sizeof(dist), "%.1f km", g.dist_m / 1000.0f); else snprintf(dist, sizeof(dist), "%.0f m", g.dist_m);
        if (off) {
            if (!g.edge) continue;
            float dx = g.nx, dy = -g.ny; if (g.behind) { dx = -dx; dy = 0.35f; }
            float l = sqrtf(dx * dx + dy * dy); if (l < 1e-4f) { dx = 0; dy = 1; l = 1; } dx /= l; dy /= l;
            const float cx = W * 0.5f + dx * W * 0.40f, s = base * 0.75f; float cy = H * 0.46f + dy * H * 0.34f;
            const float in = (cx / W - 0.66f) / 0.10f;   // N28h: at the right it stays above the game's message box (from 0.42 H down)
            if (in > 0) { const float low = H * (0.80f - 0.455f * (in > 1 ? 1 : in)); if (cy > low) cy = low; }
            dl->AddTriangleFilled(ImVec2(cx + dx * s * 1.5f, cy + dy * s * 1.5f), ImVec2(cx - dy * s, cy + dx * s), ImVec2(cx + dy * s, cy - dx * s), Rgb(g.color, 0.95f));
            const ImVec2 ts = f->CalcTextSizeA(base * 0.9f, 1e9f, 0, dist), tn = f->CalcTextSizeA(base * 0.95f, 1e9f, 0, g.title);
            float tx = cx; const float hw = (tn.x > ts.x ? tn.x : ts.x) * 0.5f;   // kept inside the frame
            if (tx + hw > W * 0.985f) tx = W * 0.985f - hw;
            if (tx - hw < W * 0.015f) tx = W * 0.015f + hw;
            ShadowText(dl, f, base * 0.95f, ImVec2(tx - tn.x * 0.5f, cy + s * 1.7f), Rgb(g.color, 0.95f), g.title, 0.95f);
            ShadowText(dl, f, base * 0.9f, ImVec2(tx - ts.x * 0.5f, cy + s * 1.7f + tn.y), Rgb(kInk, 0.95f), dist, 0.95f);
            continue;
        }
        // full strength up to 700 m, then fades to 55 %
        const bool under = !g.edge;   // N28l: a ship's name under its hull, a place's mark above its point
        if (under && y > H * 0.58f) y = H * 0.58f;   // a ship close by: clear of the round map
        const float a = g.dist_m < 700.0f ? 1.0f : (g.dist_m > 1800.0f ? 0.55f : 1.0f - 0.45f * (g.dist_m - 700.0f) / 1100.0f);
        const float k = g.dist_m < 250.0f ? 1.0f : (g.dist_m > 1500.0f ? 0.78f : 1.0f - 0.22f * (g.dist_m - 250.0f) / 1250.0f);
        const float s1 = base * 1.08f * k, s2 = base * 0.86f * k;
        const ImVec2 t1 = f->CalcTextSizeA(s1, 1e9f, 0, g.title);
        char sub[96]; if (g.sub[0] && g.dist_m < 500.0f) snprintf(sub, sizeof(sub), "%s", g.sub); else snprintf(sub, sizeof(sub), "%s%s%s", g.sub, g.sub[0] ? "  " : "", dist);   // N28j: near ships carry the game's own distance
        const ImVec2 t2 = f->CalcTextSizeA(s2, 1e9f, 0, sub);
        const float bw = H * 0.15f * k, bh = H * 0.0065f * k;
        const bool bar = g.hull01 >= 0.0f;
        const float h = t1.y + t2.y + (bar ? bh + base * 0.35f : 0);
        const float top = under ? y + base * 0.55f : y - h - base * 0.55f, wide = (t1.x > t2.x ? t1.x : t2.x) * 0.5f;
        if (x - wide < W * 0.29f && top < H * 0.26f) continue;   // N28k: never over the game's hull, crew and objective lines at the top left (N28-H1 stay_10)
        const float half = bar && bw * 0.5f > wide ? bw * 0.5f : wide; const ImVec4 box(x - half, top, x + half, top + h); bool hit = false;
        for (int u = 0; u < usedN; ++u) hit = hit || (box.x < used[u].z && box.z > used[u].x && box.y < used[u].w && box.w > used[u].y);
        if (hit && !g.edge) continue;
        used[usedN++] = box;
        ShadowText(dl, f, s1, ImVec2(x - t1.x * 0.5f, top), Rgb(g.color, a), g.title, a);
        ShadowText(dl, f, s2, ImVec2(x - t2.x * 0.5f, top + t1.y), Rgb(kInk, a * 0.92f), sub, a);
        if (bar) {
            const float bx = x - bw * 0.5f, by = top + t1.y + t2.y + base * 0.22f, v = g.hull01 > 1 ? 1 : g.hull01;
            dl->AddRectFilled(ImVec2(bx - 1.5f, by - 1.5f), ImVec2(bx + bw + 1.5f, by + bh + 1.5f), IM_COL32(8, 12, 16, (int)(190 * a)));
            dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw * v, by + bh), Rgb(v > 0.5f ? 0xF2EFE4 : (v > 0.25f ? 0xE8B04A : 0xE05A3C), a));
        }
        if (under) dl->AddTriangleFilled(ImVec2(x - base * 0.28f, y + base * 0.40f), ImVec2(x, y), ImVec2(x + base * 0.28f, y + base * 0.40f), Rgb(g.color, a));
        else dl->AddTriangleFilled(ImVec2(x - base * 0.28f, y - base * 0.40f), ImVec2(x + base * 0.28f, y - base * 0.40f), ImVec2(x, y), Rgb(g.color, a));
    }
}

// ---- sea chart ----------------------------------------------------------------------------------------------------
inline void Skull(ImDrawList* dl, ImVec2 c, float r, ImU32 col) { dl->AddCircleFilled(ImVec2(c.x, c.y - r * 0.15f), r * 0.85f, col, 16); dl->AddRectFilled(ImVec2(c.x - r * 0.42f, c.y + r * 0.3f), ImVec2(c.x + r * 0.42f, c.y + r), col); dl->AddCircleFilled(ImVec2(c.x - r * 0.32f, c.y - r * 0.1f), r * 0.22f, IM_COL32(10, 20, 26, 255)); dl->AddCircleFilled(ImVec2(c.x + r * 0.32f, c.y - r * 0.1f), r * 0.22f, IM_COL32(10, 20, 26, 255)); }
inline void Crown(ImDrawList* dl, ImVec2 c, float r, ImU32 col)
{
    dl->AddRectFilled(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y + r * 0.45f), col);
    for (int i = -1; i <= 1; ++i) dl->AddTriangleFilled(ImVec2(c.x + (i * 0.67f - 0.34f) * r, c.y), ImVec2(c.x + (i * 0.67f + 0.34f) * r, c.y), ImVec2(c.x + i * 0.75f * r, c.y - r * (i ? 0.75f : 1.0f)), col);
}

inline void DrawChart(ImDrawList* dl, ImFont* f, const OverlayChart& c, const OverlayMask* mask, ImVec2 a, ImVec2 b, float base)
{
    const bool land = mask && mask->w > 0;   // N20g: with land the frame is exactly the mapped square, so no coast ends in mid-chart
    const float minx = land ? mask->minx : c.minx, maxx = land ? mask->maxx : c.maxx, miny = land ? mask->miny : c.miny, maxy = land ? mask->maxy : c.maxy;
    const float ww = maxx - minx, wh = maxy - miny; if (ww <= 0 || wh <= 0) return;
    if (land) {
        const float k = (b.x - a.x) / ww < (b.y - a.y) / wh ? (b.x - a.x) / ww : (b.y - a.y) / wh, mx = (a.x + b.x) * 0.5f, my = (a.y + b.y) * 0.5f;
        a = ImVec2(mx - ww * k * 0.5f, my - wh * k * 0.5f); b = ImVec2(mx + ww * k * 0.5f, my + wh * k * 0.5f);
    }
    dl->AddRectFilled(a, b, IM_COL32(16, 44, 58, 245));
    dl->PushClipRect(a, b, true);
    const float s = (b.x - a.x) / ww < (b.y - a.y) / wh ? (b.x - a.x) / ww : (b.y - a.y) / wh;
    const float ox = (a.x + b.x) * 0.5f, oy = (a.y + b.y) * 0.5f, wx = (minx + maxx) * 0.5f, wy = (miny + maxy) * 0.5f;
    auto P = [&](float x, float y) { return ImVec2(ox + (x - wx) * s, oy - (y - wy) * s); };   // +y is north, up
    if (land) {   // land from the game's own sea mesh, runs of cells
        const float cw = (mask->maxx - mask->minx) / mask->w, ch = (mask->maxy - mask->miny) / mask->h;
        for (int y = 0; y < mask->h; ++y) for (int x = 0; x < mask->w;) {
            auto L = [&](int i) { const int k = y * mask->w + i; return (mask->bits[k >> 3] >> (k & 7)) & 1; };
            if (!L(x)) { ++x; continue; }
            int e = x; while (e < mask->w && L(e)) ++e;
            const ImVec2 p0 = P(mask->minx + x * cw, mask->miny + (y + 1) * ch), p1 = P(mask->minx + e * cw, mask->miny + y * ch);
            dl->AddRectFilled(p0, ImVec2(p1.x + 0.6f, p1.y + 0.6f), IM_COL32(118, 107, 76, 255));
            x = e;
        }
    }
    for (float g = -20000; g <= 20000; g += 2500) {
        const ImVec2 v = P(g, g);
        dl->AddLine(ImVec2(v.x, a.y), ImVec2(v.x, b.y), IM_COL32(150, 200, 210, 26)); dl->AddLine(ImVec2(a.x, v.y), ImVec2(b.x, v.y), IM_COL32(150, 200, 210, 26));
    }
    for (int i = 0; i < c.places && i < OVERLAY_PLACES_MAX; ++i) {
        const ImVec2 p = P(c.place[i].x, c.place[i].y);
        dl->AddCircleFilled(p, base * 0.13f, IM_COL32(220, 210, 180, 150), 8);
    }
    // compass
    { const float r = base * 1.5f; const ImVec2 o(b.x - r * 1.5f, a.y + r * 1.9f);
      dl->AddTriangleFilled(ImVec2(o.x, o.y - r), ImVec2(o.x - r * 0.28f, o.y), ImVec2(o.x + r * 0.28f, o.y), Rgb(kGold, 0.85f));
      dl->AddTriangleFilled(ImVec2(o.x, o.y + r), ImVec2(o.x - r * 0.28f, o.y), ImVec2(o.x + r * 0.28f, o.y), Rgb(kDim, 0.6f));
      const ImVec2 ts = f->CalcTextSizeA(base * 0.8f, 1e9f, 0, "N"); dl->AddText(f, base * 0.8f, ImVec2(o.x - ts.x * 0.5f, o.y - r - ts.y), Rgb(kGold, 0.9f), "N"); }
    const int kUsed = OVERLAY_MARKS_MAX * 2 + 4; ImVec4 used[kUsed]; int nu = 0;   // every mark and every label
    auto label = [&](ImVec2 p, float r, const char* t, unsigned col) {   // the first of four places that is free, else no label
        const float sz = base * 0.78f; const ImVec2 ts = f->CalcTextSizeA(sz, 1e9f, 0, t);
        const ImVec2 cand[4] = { ImVec2(p.x + r * 1.4f, p.y - ts.y * 0.5f), ImVec2(p.x - r * 1.4f - ts.x, p.y - ts.y * 0.5f), ImVec2(p.x - ts.x * 0.5f, p.y + r * 1.2f), ImVec2(p.x - ts.x * 0.5f, p.y - r * 1.2f - ts.y) };
        for (const ImVec2& q : cand) {
            if (q.x < a.x + 2 || q.x + ts.x > b.x - 2 || q.y < a.y + 2 || q.y + ts.y > b.y - 2) continue;
            bool hit = false; for (int i = 0; i < nu && !hit; ++i) hit = q.x < used[i].z && q.x + ts.x > used[i].x && q.y < used[i].w && q.y + ts.y > used[i].y;
            if (hit) continue;
            if (nu < kUsed) used[nu++] = ImVec4(q.x, q.y, q.x + ts.x, q.y + ts.y);
            ShadowText(dl, f, sz, q, Rgb(col, 1), t, 1); return;
        }
    };
    if (c.havePlayer) for (int i = 0; i < c.n; ++i) if (c.m[i].kind == OVM_HUNTED) {   // the course to the hunted captain
        const ImVec2 p = P(c.px, c.py), q = P(c.m[i].x, c.m[i].y); const float d = sqrtf((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y)), st = base * 0.45f;
        for (float u = 0; u + st * 0.5f < d; u += st) dl->AddLine(ImVec2(p.x + (q.x - p.x) * u / d, p.y + (q.y - p.y) * u / d), ImVec2(p.x + (q.x - p.x) * (u + st * 0.5f) / d, p.y + (q.y - p.y) * (u + st * 0.5f) / d), Rgb(kGold, 0.9f), 2.0f);
    }
    for (int pass = 0; pass < 2; ++pass) for (int i = c.n - 1; i >= 0; --i) {   // plain captains under the special ones; labels: nearest first below
        const OverlayMark& m = c.m[i]; if ((m.kind == OVM_CAPTAIN) != (pass == 0)) continue;
        const ImVec2 p = P(m.x, m.y); const float r = base * (0.26f + 0.022f * m.size);
        const float hl = sqrtf(m.hx * m.hx + m.hy * m.hy);
        if (hl > 1) { const float ux = m.hx / hl, uy = -m.hy / hl; dl->AddLine(p, ImVec2(p.x + ux * r * 2.4f, p.y + uy * r * 2.4f), Rgb(m.color, 0.7f), 1.5f); }
        if (m.kind == OVM_KING) { dl->AddCircleFilled(p, r * 1.15f, IM_COL32(8, 20, 28, 220)); Crown(dl, p, r * 1.05f, Rgb(kGold, 1)); }
        else if (m.kind == OVM_GRUDGE || m.kind == OVM_HUNTING) Skull(dl, p, r * 1.2f, Rgb(m.color, 1));
        else { dl->AddCircleFilled(p, r, Rgb(m.color, 1), 16); dl->AddCircle(p, r, IM_COL32(8, 20, 28, 255), 16, 1.2f); }
        if (m.kind == OVM_HUNTED) { dl->AddCircle(p, r * 2.0f, Rgb(kGold, 1), 24, 2.0f); }
        if (nu < kUsed) used[nu++] = ImVec4(p.x - r, p.y - r, p.x + r, p.y + r);
    }
    if (c.havePlayer) {
        const ImVec2 p = P(c.px, c.py); const float r = base * 0.62f; const float hl = sqrtf(c.pdx * c.pdx + c.pdy * c.pdy);
        const float ux = hl > 0.01f ? c.pdx / hl : 0, uy = hl > 0.01f ? -c.pdy / hl : -1;
        const ImVec2 q[4] = { ImVec2(p.x + ux * r * 1.4f, p.y + uy * r * 1.4f), ImVec2(p.x - ux * r - uy * r * 0.8f, p.y - uy * r + ux * r * 0.8f), ImVec2(p.x - ux * r * 0.4f, p.y - uy * r * 0.4f), ImVec2(p.x - ux * r + uy * r * 0.8f, p.y - uy * r - ux * r * 0.8f) };
        dl->AddTriangleFilled(q[0], q[1], q[2], IM_COL32(255, 255, 255, 255)); dl->AddTriangleFilled(q[0], q[2], q[3], IM_COL32(255, 255, 255, 255));
        if (nu < kUsed) used[nu++] = ImVec4(p.x - r, p.y - r, p.x + r, p.y + r);
        label(p, r, "Jackdaw", 0xFFFFFF);
    }
    for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < c.n; ++i) { const OverlayMark& m = c.m[i]; if ((m.kind == OVM_CAPTAIN) != (pass == 1) || !m.label[0]) continue; label(P(m.x, m.y), base * (0.26f + 0.022f * m.size) * (m.kind == OVM_HUNTED ? 2.1f : 1.3f), m.label, m.kind == OVM_CAPTAIN ? kInk : (m.kind == OVM_HUNTING || m.kind == OVM_GRUDGE ? kAlert : kGold)); }
    dl->PopClipRect();
    dl->AddRect(a, b, Rgb(kGold, 0.55f), 0, 0, 1.5f);
}

// ---- the page panel, right half of the pause page -----------------------------------------------------------------
// Line marks: "# " heading, "* " gold, "! " alert, "~ " quiet; anything else plain. A tab splits a right-aligned value.
inline void DrawPage(ImDrawList* dl, ImFont* f, const char* title, const char (*lines)[160], int n, const OverlayChart* chart, const OverlayMask* mask, float W, float H)
{
    const float base = H * 0.0222f, x0 = W * 0.565f, x1 = W * 0.978f, y0 = H * 0.065f, y1 = H * 0.895f, pad = base * 0.85f;
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(7, 16, 22, 250));
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y0 + H * 0.0045f), Rgb(kGold, 0.95f));
    float y = y0 + pad;
    ShadowText(dl, f, base * 1.45f, ImVec2(x0 + pad, y), Rgb(kGold, 1), title, 1);
    y += base * 1.45f * 1.45f;
    const float lh = base * 1.32f;
    if (chart && chart->on) {
        const float text = lh * (n > 0 ? (n < 7 ? n : 7) : 0);
        const float ch = y1 - pad - text - (n > 0 ? base * 0.5f : 0) - y;
        DrawChart(dl, f, *chart, mask, ImVec2(x0 + pad, y), ImVec2(x1 - pad, y + ch), base);
        y += ch + base * 0.5f;
    }
    dl->PushClipRect(ImVec2(x0, y0), ImVec2(x1, y1), true);
    for (int i = 0; i < n && y + lh <= y1 - base * 0.2f; ++i) {
        const char* t = lines[i]; unsigned col = kInk; float sz = base;
        if (t[0] && t[1] == ' ') {
            if (t[0] == '#') { col = kGold; sz = base * 1.08f; t += 2; if (i) y += base * 0.35f; }
            else if (t[0] == '*') { col = kGold; t += 2; } else if (t[0] == '!') { col = kAlert; t += 2; } else if (t[0] == '~') { col = kDim; sz = base * 0.92f; t += 2; }
        }
        char left[160]; snprintf(left, sizeof(left), "%s", t); char* tab = strchr(left, '\t'); float room = x1 - x0 - pad * 2;
        if (tab) { *tab++ = 0; const ImVec2 ts = f->CalcTextSizeA(sz, 1e9f, 0, tab); dl->AddText(f, sz, ImVec2(x1 - pad - ts.x, y), Rgb(col, 1), tab); room -= ts.x + base * 0.6f; }
        else {   // no right-hand column: a long line wraps
            const ImVec2 ws = f->CalcTextSizeA(sz, 1e9f, room, left);
            if (ws.y > sz * 1.5f && y + ws.y <= y1 - base * 0.2f) { dl->AddText(f, sz, ImVec2(x0 + pad, y), Rgb(col, 1), left, nullptr, room); y += ws.y + (lh - sz); continue; }
        }
        for (size_t k = strlen(left); k > 4 && f->CalcTextSizeA(sz, 1e9f, 0, left).x > room; --k) { left[k - 1] = 0; if (k > 4) { left[k - 2] = '.'; left[k - 3] = '.'; } }
        dl->AddText(f, sz, ImVec2(x0 + pad, y), Rgb(col, 1), left);
        y += lh;
    }
    dl->PopClipRect();
}

}  // namespace seaui
