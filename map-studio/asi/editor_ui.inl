// The editor's screens, drawn with ImGui only (no game, no Windows), so asi/test/ui_shots.cpp draws the same pictures on any PC.
// Included by overlay.cpp inside its namespace, after: Col, Ui / UiTex, Pic, g_thumbs, the fonts, Glyph, GlyphCol, LifeIcon, BigWord.
//
// Build: the world, and four small things round it: the map and whether it is saved (top left), what is in hand (bottom left),
// what the buttons do now (bottom middle), the Library and the menu (bottom right). Everything else opens when asked for.
struct Ease1 { float v = -1; float to(float target, float jump = 40) { if (v < -0.5f || fabsf(v - target) > jump) v = target; else v += (target - v) * 0.3f; if (fabsf(v - target) < 0.002f) v = target; return v; } };

void Draw(const EditorView& v) {
    ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y, s = H / 1080.0f, M = 40 * s;   // M: the margin all round
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const ImU32 ink = Col(10, 14, 18, 218), text = Col(243, 238, 226), soft = Col(206, 199, 183), mute = Col(158, 153, 141), gold = Col(227, 194, 122), goldDeep = Col(201, 168, 92),
                green = Col(104, 196, 126), red = Col(232, 104, 84), hair = Col(243, 238, 226, 34), dark = Col(18, 24, 29);
    auto TW = [](ImFont* f, const char* t) { return f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, t).x; };
    auto T = [&](ImFont* f, float x, float yMid, ImU32 col, const char* t) { dl->AddText(f, f->FontSize, ImVec2(x, yMid - f->FontSize * 0.53f), col, t); };   // by its middle line
    auto TS = [&](ImFont* f, float x, float yMid, ImU32 col, const char* t) { T(f, x + 1.5f * s, yMid + 1.5f * s, Col(0, 0, 0, 190), t); T(f, x, yMid, col, t); };   // over the world
    auto Fit = [&](ImFont* f, const char* t, float w, char* out, size_t n) {   // shortened with dots when it is too long
        strncpy_s(out, n, t, _TRUNCATE); size_t k = strlen(out); if (TW(f, out) <= w) return;
        while (k > 1) { --k; strcpy_s(out + k, n - k, "..."); if (TW(f, out) <= w) return; } };
    auto Box = [&](float x0, float y0, float x1, float y1, float r) { dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), ink, r); };
    auto Key = [&](const char* g, float x, float yc, float h) -> float {   // one pad button; returns its width
        static const char* const m[][2] = { { "LS", "LSpress" }, { "RS", "RSpress" }, { "START", "Start" }, { "BACK", "Back" }, { "UP", "Up" }, { "DOWN", "Down" }, { "LEFT", "Left" }, { "RIGHT", "Right" }, { "PAD", "Dpad" } };
        const char* f = g; for (auto& e : m) if (!strcmp(g, e[0])) f = e[1];
        char n[32]; sprintf_s(n, "glyphs\\%s", f); const UiTex* ref = Ui("glyphs\\A");
        if (const UiTex* t = Ui(n)) { const float k = h / (ref ? ref->h : t->h), w = t->w * k, hh = t->h * k; dl->AddImage((ImTextureID)t->srv, ImVec2(x, yc - hh / 2), ImVec2(x + w, yc + hh / 2)); return w; }
        const float r = h / 2, w = strlen(g) > 1 ? (std::max)(h, TW(g_fGlyph, g) + r * 1.1f) : h; Glyph(dl, ImVec2(x + w / 2, yc), r, g, GlyphCol(g)); return w;
    };
    // "X Y": both buttons, then the words. Measured first (draw = false), so a row can be centred.
    auto HintAt = [&](const Hint& h, float x, float yc, bool draw) -> float {
        const float x0 = x, kh = 34 * s; char g[12]; strcpy_s(g, h.g);
        for (char* q = g; *q;) { char* e = strchr(q, ' '); if (e) *e = 0;
            if (draw) x += Key(q, x, yc, kh); else { ImDrawList* keep = dl; static ImDrawList* none; if (!none) none = IM_NEW(ImDrawList)(ImGui::GetDrawListSharedData()); none->_ResetForNewFrame(); none->PushClipRectFullScreen(); none->PushTextureID(io.Fonts->TexID); dl = none; x += Key(q, x, yc, kh); dl = keep; }
            x += 5 * s; if (!e) break; q = e + 1; }
        x += 5 * s; if (draw) TS(g_fUi, x, yc, text, h.t); return x + TW(g_fUi, h.t) - x0;
    };
    auto HintRow = [&](const Hint* h, int n, float x, float yc, int align) {   // align 0 left, 1 middle, 2 right
        const float gap = 30 * s; float w = -gap; for (int i = 0; i < n; ++i) w += HintAt(h[i], 0, yc, false) + gap; if (n <= 0) return;
        x -= align == 1 ? w / 2 : align == 2 ? w : 0;
        Box(x - 20 * s, yc - 28 * s, x + w + 20 * s, yc + 28 * s, 28 * s);
        for (int i = 0; i < n; ++i) x += HintAt(h[i], x, yc, true) + gap;
    };
    auto Picture = [&](ImVec2 a, ImVec2 b, const char* name, int key, unsigned long long id, int tab, unsigned swatch, int mat, int& budget) {   // a piece's picture, else its colour, figure or word
        auto th = g_thumbs.find(key); auto* pic = th != g_thumbs.end() ? th->second : Pic(id, budget);
        const float w = b.x - a.x, h = b.y - a.y, side = (w < h ? w : h) * 0.94f, mx = (a.x + b.x) / 2, my = (a.y + b.y) / 2;
        if (void* look = mat > 0 && budget > 0 ? LookPic(mat - 1) : nullptr) { const float k = w > h ? h / w : 1, u = 0.5f * k; dl->AddImageRounded((ImTextureID)look, a, b, ImVec2(0, 0), ImVec2(0.5f, u), IM_COL32_WHITE, 8 * s); }   // the ground's own texture
        else if (swatch) dl->AddRectFilled(a, b, swatch | 0xFF000000u, 8 * s);
        else if (pic) dl->AddImage((ImTextureID)pic, ImVec2(mx - side / 2, my - side / 2), ImVec2(mx + side / 2, my + side / 2));
        else if (tab == kTabTerrain && LandIcon(dl, ImVec2(mx, my), h * 0.3f, name, text, Col(227, 194, 122, 90))) {}
        else if (!LifeIcon(dl, ImVec2(mx, my), h * 0.3f, name, tab, soft)) { char bw[64]; BigWord(name, bw, sizeof bw); ImFont* f = TW(g_fCinM, bw) < w - 12 * s ? g_fCinM : g_fUiB; char sh[64]; Fit(f, bw, w - 12 * s, sh, sizeof sh); T(f, mx - TW(f, sh) / 2, my, soft, sh); }
    };
    auto MapPic = [&](ImVec2 a, float mw, bool cam) {   // an own map from above: land, materials, pieces, and in the editor the play area and the camera
        const ImVec2 b(a.x + mw, a.y + mw); dl->AddRectFilled(a, b, Col(23, 64, 88, 235), 14 * s); if (!v.nMini && !v.nEdge) { T(g_fUi, a.x + 20 * s, (a.y + b.y) / 2, soft, "The island as nature left it"); return; }
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; auto grow = [&](float x, float y, float r) { x0 = (std::min)(x0, x - r); x1 = (std::max)(x1, x + r); y0 = (std::min)(y0, y - r); y1 = (std::max)(y1, y + r); };
        if (cam) grow(v.camXY[0], v.camXY[1], 0);
        for (int i = 0; i < v.nMini; ++i) grow(v.mini[i].x, v.mini[i].y, v.mini[i].r > 0 ? v.mini[i].r : 2);
        for (int i = 0; i < v.nEdge; ++i) grow(v.edge[i][0], v.edge[i][1], 0);
        const float span = (std::max)((std::max)(x1 - x0, y1 - y0) * 1.12f, 60.0f), k = mw / span; auto P = [&](float x, float y) { return ImVec2((a.x + b.x) / 2 + (x - (x0 + x1) / 2) * k, (a.y + b.y) / 2 - (y - (y0 + y1) / 2) * k); };
        dl->PushClipRect(a, b, true);
        for (int i = 0; i < v.nMini; ++i) if (v.mini[i].r > 0) dl->AddCircleFilled(P(v.mini[i].x, v.mini[i].y), (std::max)(v.mini[i].r * k, 1.5f * s), v.mini[i].col | 0xFF000000u, 0);
        for (int i = 0; i < v.nMini; ++i) if (v.mini[i].r <= 0) dl->AddCircleFilled(P(v.mini[i].x, v.mini[i].y), 3 * s, Col(60, 44, 30), 8);
        for (int i = 0; i + 1 < v.nEdge || (v.edgeClosed && i < v.nEdge && v.nEdge > 2); ++i) { const int q = (i + 1) % v.nEdge; dl->AddLine(P(v.edge[i][0], v.edge[i][1]), P(v.edge[q][0], v.edge[q][1]), red, 2.5f * s); if (i + 1 >= v.nEdge) break; }
        if (cam) { const ImVec2 c = P(v.camXY[0], v.camXY[1]); const float dx = v.camDir[0], dy = -v.camDir[1], r = 12 * s;
            dl->AddTriangleFilled(ImVec2(c.x + dx * r, c.y + dy * r), ImVec2(c.x - dx * r * 0.6f - dy * r * 0.55f, c.y - dy * r * 0.6f + dx * r * 0.55f), ImVec2(c.x - dx * r * 0.6f + dy * r * 0.55f, c.y - dy * r * 0.6f - dx * r * 0.55f), text); }
        dl->PopClipRect(); char t[32]; sprintf_s(t, "%.0f m across", span); TS(g_fUiS, a.x + 16 * s, b.y - 22 * s, text, t);
    };
    auto Screen = [&](float nx, float ny) { return ImVec2(W / 2 + nx * H / 2, H / 2 - ny * H / 2); };

    if (!v.open) {   // play: only the play-area banner, in the game's desync-warning style (red rules)
        const float y = 230 * s, w = TW(g_fTitle, v.banner);
        dl->AddRectFilled(ImVec2(0, y - 40 * s), ImVec2(W, y + 40 * s), Col(10, 6, 6, 170));
        for (float q : { -40.0f, 40.0f }) dl->AddLine(ImVec2(W * 0.2f, y + q * s), ImVec2(W * 0.8f, y + q * s), red, 2.0f * s);
        T(g_fTitle, W / 2 - w / 2, y, text, v.banner); return;
    }

    // ---- the world: what is in hand, placed pieces, the brush, marks
    if (v.mode != fLibrary && v.mode != fMaps) {
        for (int i = 0; i < v.nSil; ++i) { const float (*q)[2] = &v.silXY[i * 3]; dl->AddTriangleFilled(Screen(q[0][0], q[0][1]), Screen(q[1][0], q[1][1]), Screen(q[2][0], q[2][1]), v.silCol[i]); }
        for (int i = 0; i < v.nLines; ++i) dl->AddLine(Screen(v.lines[i][0][0], v.lines[i][0][1]), Screen(v.lines[i][1][0], v.lines[i][1][1]), v.lineCol[i], 2.0f * s);
        for (int i = 0; i + 1 < v.nRing; ++i) dl->AddLine(Screen(v.ring[i][0], v.ring[i][1]), Screen(v.ring[i + 1][0], v.ring[i + 1][1]), gold, 3.0f * s);
        if (v.pv && !v.pvSil) { int budget = 1; auto* pic = Pic(v.pvId, budget); const float side = v.pvSize * H / 2; const ImVec2 c = Screen(v.pvX, v.pvY);
            if (pic && side > 4 && side < 4 * H) dl->AddImage((ImTextureID)pic, ImVec2(c.x - side / 2, c.y - side / 2), ImVec2(c.x + side / 2, c.y + side / 2), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 215)); }
        for (int i = 0; i < v.nMarks; ++i) {
            const ImVec2 p = Screen(v.marks[i].nx, v.marks[i].ny); if (p.x < 0 || p.x > W || p.y < 0 || p.y > H) continue;
            const float r = 8 * s; dl->AddTriangleFilled(p, ImVec2(p.x - r, p.y - 1.8f * r), ImVec2(p.x + r, p.y - 1.8f * r), gold);
            const bool near1 = hypotf(p.x - W / 2, p.y - H / 2) < 260 * s;   // names only near the middle: a full map was a wall of words
            if (near1) TS(g_fUiS, p.x - TW(g_fUiS, v.marks[i].label) / 2, p.y - 32 * s, text, v.marks[i].label);
        }
        const ImVec2 c(W / 2, H / 2);
        if (v.mode != fMenu) { dl->AddCircle(c, 9 * s, Col(0, 0, 0, 130), 28, 4 * s); dl->AddCircle(c, 9 * s, v.hoverOk ? gold : v.cursorOk ? Col(255, 255, 255, 235) : Col(232, 104, 84, 235), 28, 2 * s); }
        if (v.hoverOk && v.hoverName[0] && v.mode == fBuild) { const float w = TW(g_fUiB, v.hoverName); Box(c.x - w / 2 - 14 * s, c.y + 26 * s, c.x + w / 2 + 14 * s, c.y + 62 * s, 18 * s); T(g_fUiB, c.x - w / 2, c.y + 44 * s, gold, v.hoverName); }
    }

    if (v.mode == fMenu) dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(W * 0.62f, H), Col(6, 9, 12, 190), Col(6, 9, 12, 0), Col(6, 9, 12, 0), Col(6, 9, 12, 190));

    // ---- the map and whether it is saved
    if (v.mode != fLibrary && v.mode != fMaps) {
        const char* st = v.saveState == 1 ? "Saving, you can go on building" : v.saveState == 3 ? "The save failed" : v.unsaved ? "Not saved" : "Saved";
        const ImU32 sc = v.saveState == 1 ? gold : v.saveState == 3 ? red : v.unsaved ? gold : green;
        char nm[64]; Fit(g_fUiB, v.mapName[0] ? v.mapName : v.app ? "Your map" : "Caribbean Sea", 420 * s, nm, sizeof nm);
        const float w = TW(g_fUiB, nm) + TW(g_fUi, st) + 74 * s, y = M + 26 * s; Box(M, M, M + w, M + 52 * s, 26 * s);
        T(g_fUiB, M + 20 * s, y, text, nm); const float x = M + 20 * s + TW(g_fUiB, nm) + 20 * s; dl->AddCircleFilled(ImVec2(x, y), 5 * s, sc); T(g_fUi, x + 13 * s, y, v.saveState == 3 ? red : soft, st);
        if (v.saveState == 3 && v.saveWhy[0]) { char wy[176]; Fit(g_fUiS, v.saveWhy, W * 0.5f, wy, sizeof wy); TS(g_fUiS, M + 20 * s, M + 74 * s, red, wy); }
    }

    // ---- Build: what is in hand, and the buttons
    const float foot = H - M - 28 * s;
    if (v.mode == fBuild || v.mode == fAdjust) {
        float left = M;
        if (v.hand != hEmpty) {
            const float ph = 92 * s, y1 = H - M, y0 = y1 - ph - 20 * s; char nm[64]; Fit(g_fCinM, v.handName, 330 * s, nm, sizeof nm);
            const float tw = (std::max)(TW(g_fCinM, nm), TW(g_fUi, v.handSub)); left = M + 10 * s + ph + 20 * s + tw + 26 * s;
            Box(M, y0, left, y1, 14 * s); int budget = 1; Picture(ImVec2(M + 10 * s, y0 + 10 * s), ImVec2(M + 10 * s + ph, y0 + 10 * s + ph), v.handName, v.handKey, v.handId, v.handTab, v.handCol, v.handMat, budget);
            const float tx = M + ph + 30 * s; T(g_fCinM, tx, y0 + 38 * s, text, nm); T(g_fUi, tx, y0 + 76 * s, soft, v.handSub);
        }
        static const Hint kAlways[] = { { "RB", "Library" }, { "BACK", "Try it" }, { "START", "Menu" } };
        if (v.mode == fBuild) {
            HintRow(kAlways, 3, W - M - 20 * s, foot, 2);
            float right = 0; for (auto& h : kAlways) right += HintAt(h, 0, foot, false) + 30 * s;
            float w = -30 * s; for (int i = 0; i < v.nHints; ++i) w += HintAt(v.hints[i], 0, foot, false) + 30 * s;
            const float lo = left + 40 * s, hi = W - M - right - 60 * s, mid = (std::max)(lo + w / 2 + 20 * s, (std::min)(hi - w / 2 - 20 * s, W / 2));
            if (w <= hi - lo - 40 * s) HintRow(v.hints, v.nHints, mid, foot, 1); else HintRow(v.hints, v.nHints, W / 2, foot - 130 * s, 1);   // no room beside a long name: a line higher
        } else HintRow(v.hints, v.nHints, W - M - 20 * s, foot, 2);
    }

    // ---- a list of rows: the menu (left) and Adjust (right)
    auto List = [&](float x, float y, float w, float rowH) {
        static Ease1 at; const float pad = 28 * s, head = 86 * s; const int vis = (std::min)(v.nRows, (int)((H - y - 200 * s - head) / rowH)); int first = v.rowAt - vis / 2; if (first > v.nRows - vis) first = v.nRows - vis; if (first < 0) first = 0;
        const float noteH = v.note[0] ? g_fUiS->CalcTextSizeA(g_fUiS->FontSize, FLT_MAX, w - 2 * pad, v.note).y + 24 * s : 0;
        Box(x, y, x + w, y + head + vis * rowH + 18 * s + noteH, 14 * s);
        T(g_fCin, x + pad, y + 46 * s, text, v.title); const float top = y + head, sel = at.to((float)(v.rowAt - first), 6);
        if (v.nRows) dl->AddRectFilled(ImVec2(x + 12 * s, top + sel * rowH), ImVec2(x + w - 12 * s, top + (sel + 1) * rowH - 4 * s), goldDeep, 8 * s);
        for (int i = first; i < first + vis; ++i) {
            const RowView& r = v.rows[i]; const bool on = i == v.rowAt; const float yc = top + (i - first) * rowH + rowH / 2 - 2 * s; const ImU32 c = on ? dark : r.off ? Col(158, 153, 141, 130) : text;
            float rx = x + w - pad;
            if (r.more) { const float q = 6 * s; dl->AddTriangleFilled(ImVec2(rx - q, yc - q), ImVec2(rx, yc), ImVec2(rx - q, yc + q), c); rx -= 22 * s; }
            if (r.set && on) { const float q = 6 * s; dl->AddTriangleFilled(ImVec2(rx - q, yc - q), ImVec2(rx, yc), ImVec2(rx - q, yc + q), dark); rx -= 18 * s; }
            if (r.value[0]) { char t[48]; Fit(g_fUiB, r.value, w * 0.5f, t, sizeof t); rx -= TW(g_fUiB, t); T(g_fUiB, rx, yc, on ? dark : r.set ? gold : mute, t); rx -= 12 * s; }
            if (r.set && on) { const float q = 6 * s; dl->AddTriangleFilled(ImVec2(rx, yc - q), ImVec2(rx - q, yc), ImVec2(rx, yc + q), dark); rx -= 18 * s; }
            char t[64]; Fit(on ? g_fUiB : g_fUi, r.label, rx - x - pad - 10 * s, t, sizeof t); T(on ? g_fUiB : g_fUi, x + pad, yc, c, t);
        }
        if (first + vis < v.nRows || first > 0) { const float h = vis * rowH, a = (float)first / v.nRows, b = (float)(first + vis) / v.nRows; dl->AddRectFilled(ImVec2(x + w - 7 * s, top + h * a), ImVec2(x + w - 4 * s, top + h * b), goldDeep, 2 * s); }
        if (v.note[0]) dl->AddText(g_fUiS, g_fUiS->FontSize, ImVec2(x + pad, top + vis * rowH + 10 * s), soft, v.note, nullptr, w - 2 * pad);
    };
    if (v.mode == fAdjust) List(W - M - 470 * s, 180 * s, 470 * s, 54 * s);
    if (v.mode == fMenu) {
        List(M, 130 * s, 640 * s, 58 * s); HintRow(v.hints, v.nHints, M + 20 * s, foot, 0);
        if (v.nMini || v.nEdge) { const float mw = 460 * s; MapPic(ImVec2(W - M - mw, 130 * s), mw, true); }
    }

    // ---- My maps: every map on the left, the one picked from above on the right
    if (v.mode == fMaps) {
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), Col(12, 17, 21, 244)); T(g_fCinXL, M, 78 * s, text, v.title);
        const float pw = 640 * s, px = W - M - pw, top = 150 * s, lw = px - M - 60 * s, rh = 92 * s; const int vis = (std::max)(1, (int)((foot - 60 * s - top) / rh)); int first = v.rowAt - vis / 2; if (first > v.nRows - vis) first = v.nRows - vis; if (first < 0) first = 0;
        static Ease1 at; const float sel = at.to((float)(v.rowAt - first), 6);
        if (v.nRows) dl->AddRectFilled(ImVec2(M, top + sel * rh), ImVec2(M + lw, top + (sel + 1) * rh - 10 * s), goldDeep, 10 * s); else T(g_fUi, M, top + 30 * s, soft, v.note);
        for (int i = first; i < v.nRows && i < first + vis; ++i) {
            const RowView& r = v.rows[i]; const bool on = i == v.rowAt; const float y = top + (i - first) * rh, yc = y + rh / 2 - 5 * s; char t[96];
            if (!on) dl->AddRectFilled(ImVec2(M, y), ImVec2(M + lw, y + rh - 10 * s), Col(32, 39, 44), 10 * s);
            float x = M + 26 * s; if (r.set) { dl->AddCircleFilled(ImVec2(x + 5 * s, r.value[0] ? yc - 15 * s : yc), 6 * s, on ? dark : gold); x += 24 * s; }
            Fit(g_fCinM, r.label, lw - 90 * s, t, sizeof t); T(g_fCinM, x, r.value[0] ? yc - 15 * s : yc, on ? dark : text, t);
            if (r.value[0]) { Fit(g_fUiS, r.value, lw - 90 * s, t, sizeof t); T(g_fUiS, M + 26 * s, yc + 19 * s, on ? Col(40, 34, 20) : mute, t); }
            if (r.more) { const float q = 8 * s, rx = M + lw - 26 * s; dl->AddTriangleFilled(ImVec2(rx - q, yc - q), ImVec2(rx, yc), ImVec2(rx - q, yc + q), on ? dark : mute); }
        }
        if (first > 0 || first + vis < v.nRows) { const float h = vis * rh, a = (float)first / v.nRows, z = (float)(first + vis) / v.nRows; dl->AddRectFilled(ImVec2(M + lw + 14 * s, top + h * a), ImVec2(M + lw + 18 * s, top + h * z), goldDeep, 2 * s); }
        if (v.mapsPic == 1) MapPic(ImVec2(px, top), pw, false);
        else if (v.mapsPic == 2) {   // the Caribbean: a compass on the sea, not a chart that would claim to be one
            const ImVec2 a(px, top), z(px + pw, top + pw), c(px + pw / 2, top + pw / 2); dl->AddRectFilled(a, z, Col(23, 64, 88), 14 * s);
            for (float r : { 0.40f, 0.385f, 0.27f }) dl->AddCircle(c, pw * r, Col(243, 238, 226, 70), 96, 2 * s);
            for (int i = 0; i < 16; ++i) { const float an = 6.2832f * i / 16, len = pw * (i % 4 == 0 ? 0.37f : i % 2 == 0 ? 0.25f : 0.16f), wd = 0.42f; const ImVec2 tip(c.x + sinf(an) * len, c.y - cosf(an) * len);
                for (int sd = -1; sd <= 1; sd += 2) { const float q = an + sd * wd, in = pw * (i % 4 == 0 ? 0.065f : 0.05f); dl->AddTriangleFilled(c, tip, ImVec2(c.x + sinf(q) * in, c.y - cosf(q) * in), sd < 0 ? Col(227, 194, 122, i % 4 == 0 ? 255 : 150) : Col(140, 112, 62, i % 4 == 0 ? 255 : 150)); } }
            T(g_fCinM, c.x - TW(g_fCinM, "N") / 2, c.y - pw * 0.435f, text, "N");
        }
        if (v.mapsPic && v.note[0]) dl->AddText(g_fUi, g_fUi->FontSize, ImVec2(px, top + pw + 20 * s), soft, v.note, nullptr, pw);
        HintRow(v.hints, v.nHints, M + 20 * s, foot, 0);
    }

    // ---- the Library
    if (v.mode == fLibrary) {
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), Col(12, 17, 21, 242));
        const float railW = 300 * s, gx = M + railW + 40 * s, gw = W - M - gx - 16 * s, top = 150 * s, bottom = H - 130 * s;
        T(g_fCinXL, M, 78 * s, text, "Library");
        {   // where we are, or what is typed
            char t[160]; const char* kind = v.nCats ? kCatNames[v.cats[v.cat]] : "";
            if (v.searching) sprintf_s(t, "Type a word: %s_", v.query); else if (v.query[0]) sprintf_s(t, "\"%s\"", v.query); else if (v.crumb[0]) sprintf_s(t, "%s  \xE2\x80\xBA  %s", kind, v.crumb); else strcpy_s(t, kind);
            T(g_fCinM, gx, 82 * s, v.searching ? gold : text, t); char n[40]; sprintf_s(n, "%d", v.nItems); T(g_fUi, gx + TW(g_fCinM, t) + 18 * s, 84 * s, mute, n);
        }
        static Ease1 railAt; const float rh = 56 * s, ra = railAt.to((float)v.cat, 20); const bool found = v.searching || v.query[0];
        if (!found) dl->AddRectFilled(ImVec2(M, top + ra * rh), ImVec2(M + railW, top + (ra + 1) * rh - 6 * s), goldDeep, 8 * s);
        for (int i = 0; i < v.nCats; ++i) { const bool on = !found && i == v.cat; T(on ? g_fUiB : g_fUi, M + 18 * s, top + i * rh + rh / 2 - 3 * s, on ? dark : soft, kCatNames[v.cats[i]]); }
        const float gap = 16 * s, tw = (gw - gap * (kLibCols - 1)) / kLibCols, th = tw * 0.92f, nameH = 44 * s; const int vis = (std::max)(1, (int)((bottom - top + gap) / (th + gap)));
        if (!v.nItems) T(g_fUi, gx, top + 30 * s, soft, found ? (v.query[0] ? "Nothing has that name" : "Start typing on the keyboard") : v.cats[v.cat] == cRecent ? "What you use shows up here" : "Nothing of this kind on this map");
        const int last = (v.nItems - 1) / kLibCols; int row0 = v.item / kLibCols - vis / 2; if (row0 > last - vis + 1) row0 = last - vis + 1; if (row0 < 0) row0 = 0;
        static Ease1 scroll; const float sr = scroll.to((float)row0, 8); int budget = 4;
        dl->PushClipRect(ImVec2(gx - 8 * s, top - 8 * s), ImVec2(W, bottom + 8 * s), true);
        for (int i = v.winFirst; i < v.nItems && i < v.winFirst + kWin; ++i) {
            const int j = i - v.winFirst; const float x = gx + (i % kLibCols) * (tw + gap), y = top + (i / kLibCols - sr) * (th + gap); if (y + th < top - gap || y > bottom) continue;
            const bool on = i == v.item; const ImVec2 a(x, y), b(x + tw, y + th);
            dl->AddRectFilled(a, b, on ? Col(58, 66, 70) : Col(32, 39, 44), 10 * s);
            Picture(ImVec2(x + 10 * s, y + 10 * s), ImVec2(b.x - 10 * s, b.y - nameH), v.items[j], v.keys[j], v.ids[j], v.tabs[j], v.tileCol[j], v.tileMat[j], budget);
            char ct[24] = ""; float cw = 0; if (v.looks[j] > 1) { sprintf_s(ct, "%d", v.looks[j]); cw = TW(g_fUiS, ct) + 18 * s; }
            char t[64]; Fit(on ? g_fUiB : g_fUiS, v.items[j], tw - 24 * s - cw, t, sizeof t); T(on ? g_fUiB : g_fUiS, x + 13 * s, b.y - nameH / 2, on ? text : soft, t);
            if (ct[0]) T(g_fUiS, b.x - 13 * s - TW(g_fUiS, ct), b.y - nameH / 2, gold, ct);
            if (on) dl->AddRect(ImVec2(a.x - 3 * s, a.y - 3 * s), ImVec2(b.x + 3 * s, b.y + 3 * s), gold, 12 * s, 0, 3.5f * s);
        }
        dl->PopClipRect();
        if (last + 1 > vis) { const float f0 = sr / (last + 1), f1 = (sr + vis) / (last + 1), h = bottom - top; dl->AddRectFilled(ImVec2(W - M + 6 * s, top), ImVec2(W - M + 10 * s, bottom), hair, 2 * s); dl->AddRectFilled(ImVec2(W - M + 6 * s, top + h * f0), ImVec2(W - M + 10 * s, top + h * f1), goldDeep, 2 * s); }
        HintRow(v.hints, v.nHints, W / 2, foot, 1);
    }

    // ---- the last action's line, fading out
    const int life = v.toastBad ? 4500 : 2600;
    if (v.toast[0] && v.toastAge < life) {
        const float a = v.toastAge < life - 400 ? 1.0f : (life - v.toastAge) / 400.0f; const ImVec2 ts = g_fUi->CalcTextSizeA(g_fUi->FontSize, FLT_MAX, 900 * s, v.toast); const float y = M + 6 * s, x = W / 2 - ts.x / 2; const int al = (int)(255 * a);
        dl->AddRectFilled(ImVec2(x - 26 * s, y - 13 * s), ImVec2(x + ts.x + 26 * s, y + ts.y + 13 * s), v.toastBad ? Col(70, 22, 16, (int)(235 * a)) : Col(10, 14, 18, (int)(235 * a)), 24 * s);
        dl->AddText(g_fUi, g_fUi->FontSize, ImVec2(x, y), v.toastBad ? Col(255, 214, 202, al) : Col(243, 238, 226, al), v.toast, nullptr, 900 * s);
    }
}
