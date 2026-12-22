// Drawn pieces of the editor's screens: pad buttons without a picture, figures for people and ships, the big word of a tile.
// A pad button as the game draws it: a dark disc with a coloured letter; longer names (RB, BACK) in a pill.
float Glyph(ImDrawList* dl, ImVec2 c, float r, const char* t, ImU32 col) {   // returns its width
    ImGui::PushFont(g_fGlyph);
    const ImVec2 ts = ImGui::CalcTextSize(t);
    float w = 2 * r;
    if (strlen(t) > 1) {
        w = ts.x + r * 1.1f; if (w < 2 * r) w = 2 * r;
        dl->AddRectFilled(ImVec2(c.x - w / 2, c.y - r), ImVec2(c.x + w / 2, c.y + r), Col(20, 20, 20, 210), r);
        dl->AddRect(ImVec2(c.x - w / 2, c.y - r), ImVec2(c.x + w / 2, c.y + r), Col(200, 200, 200, 160), r, 0, 1.2f);
    } else {
        dl->AddCircleFilled(c, r, Col(20, 20, 20, 210), 24);
        dl->AddCircle(c, r, Col(200, 200, 200, 160), 24, 1.2f);
    }
    dl->AddText(ImVec2(c.x - ts.x / 2, c.y - ts.y / 2), col, t);
    ImGui::PopFont();
    return w;
}
ImU32 GlyphCol(const char* g) {
    if (!strcmp(g, "A")) return Col(110, 200, 90);
    if (!strcmp(g, "B")) return Col(230, 80, 70);
    if (!strcmp(g, "X")) return Col(80, 150, 240);
    if (!strcmp(g, "Y")) return Col(240, 200, 60);
    return Col(235, 235, 230);
}
// People, ships and kegs have no model of their own to photograph (they are spawners): a drawn figure instead, coloured by side.
// Returns false for anything else.
static bool LifeIcon(ImDrawList* dl, ImVec2 c, float r, const char* n, int tab, ImU32 ink) {
    auto has = [&](const char* w) { return strstr(n, w) != nullptr; };
    const ImU32 side = has("British") ? Col(196, 58, 48) : has("Spanish") ? Col(222, 184, 70) : has("Pirate") ? Col(70, 70, 70) : ink;
    auto person = [&](ImVec2 p, float k, ImU32 body, ImU32 trim) {
        dl->AddCircleFilled(ImVec2(p.x, p.y - 0.62f * k), 0.16f * k, ink, 20);                                  // head
        dl->AddQuadFilled(ImVec2(p.x - 0.26f * k, p.y - 0.42f * k), ImVec2(p.x + 0.26f * k, p.y - 0.42f * k),
                          ImVec2(p.x + 0.20f * k, p.y + 0.12f * k), ImVec2(p.x - 0.20f * k, p.y + 0.12f * k), body);   // coat
        dl->AddRectFilled(ImVec2(p.x - 0.18f * k, p.y + 0.12f * k), ImVec2(p.x - 0.04f * k, p.y + 0.62f * k), ink);   // legs
        dl->AddRectFilled(ImVec2(p.x + 0.04f * k, p.y + 0.12f * k), ImVec2(p.x + 0.18f * k, p.y + 0.62f * k), ink);
        dl->AddLine(ImVec2(p.x - 0.26f * k, p.y - 0.42f * k), ImVec2(p.x + 0.20f * k, p.y + 0.12f * k), trim, 0.05f * k);   // belt
    };
    if (tab == kTabShips || has("schooner") || has("brig") || has("frigate") || has("gunboat") || has("man o'")) {
        const float w = r * 1.5f;
        dl->AddQuadFilled(ImVec2(c.x - w, c.y + 0.25f * r), ImVec2(c.x + w, c.y + 0.25f * r), ImVec2(c.x + 0.7f * w, c.y + 0.7f * r), ImVec2(c.x - 0.8f * w, c.y + 0.7f * r), ink);   // hull
        dl->AddLine(ImVec2(c.x - 0.05f * r, c.y + 0.25f * r), ImVec2(c.x - 0.05f * r, c.y - 1.0f * r), ink, 0.07f * r);   // mast
        const int sails = has("man o'") || has("frigate") ? 3 : has("brig") ? 2 : 1;
        for (int i = 0; i < sails; ++i) {
            const float y0 = c.y - 0.95f * r + i * (1.1f * r / sails), y1 = y0 + 0.9f * r / sails;
            dl->AddQuadFilled(ImVec2(c.x - 0.75f * r, y0), ImVec2(c.x + 0.65f * r, y0), ImVec2(c.x + 0.75f * r, y1), ImVec2(c.x - 0.85f * r, y1), Col(225, 218, 196));
        }
        dl->AddRectFilled(ImVec2(c.x - 0.05f * r, c.y - 1.25f * r), ImVec2(c.x + 0.4f * r, c.y - 1.02f * r), side);   // flag
        return true;
    }
    if (has("Townsfolk")) { person(ImVec2(c.x - 0.5f * r, c.y + 0.1f * r), r * 1.35f, Col(120, 104, 84), ink); person(ImVec2(c.x + 0.45f * r, c.y), r * 1.5f, Col(150, 130, 96), ink); return true; }
    if (has("patrol") || has("guard post") || has("soldiers")) {
        person(ImVec2(c.x - 0.2f * r, c.y), r * 1.6f, side, Col(235, 235, 230));
        dl->AddLine(ImVec2(c.x + 0.35f * r, c.y + 0.5f * r), ImVec2(c.x + 0.35f * r, c.y - 1.05f * r), ink, 0.08f * r);   // musket
        dl->AddLine(ImVec2(c.x + 0.35f * r, c.y - 1.05f * r), ImVec2(c.x + 0.35f * r, c.y - 1.3f * r), Col(200, 200, 200), 0.05f * r);   // bayonet
        return true;
    }
    if (has("Animal")) {   // a four-legged animal side on
        dl->AddEllipseFilled(ImVec2(c.x, c.y), ImVec2(0.7f * r, 0.32f * r), ink, 0, 24);
        dl->AddCircleFilled(ImVec2(c.x + 0.78f * r, c.y - 0.3f * r), 0.2f * r, ink, 16);
        for (float x : { -0.5f, -0.25f, 0.25f, 0.5f }) dl->AddRectFilled(ImVec2(c.x + x * r - 0.06f * r, c.y + 0.15f * r), ImVec2(c.x + x * r + 0.06f * r, c.y + 0.7f * r), ink);
        return true;
    }
    if (has("Birds")) {
        for (int i = 0; i < 3; ++i) {
            const ImVec2 b(c.x + (i - 1) * 0.75f * r, c.y + (i == 1 ? -0.35f : 0.2f) * r); const float k = 0.5f * r;
            dl->AddBezierQuadratic(ImVec2(b.x - k, b.y - 0.3f * k), ImVec2(b.x - 0.4f * k, b.y - k), b, ink, 0.12f * k);
            dl->AddBezierQuadratic(b, ImVec2(b.x + 0.4f * k, b.y - k), ImVec2(b.x + k, b.y - 0.3f * k), ink, 0.12f * k);
        }
        return true;
    }
    if (has("Edward arrives")) { person(c, r * 1.6f, Col(70, 90, 140), Col(214, 178, 96)); dl->AddTriangleFilled(ImVec2(c.x - 0.3f * r, c.y + 1.15f * r), ImVec2(c.x + 0.3f * r, c.y + 1.15f * r), ImVec2(c.x, c.y + 0.85f * r), Col(214, 178, 96)); return true; }
    if (has("Golden light")) {   // the game's glowing pickup light: no model, so a glow
        for (int i = 6; i >= 1; --i) dl->AddCircleFilled(c, r * 0.15f * i, Col(255, 214, 110, 26 + (6 - i) * 20), 28);
        dl->AddCircleFilled(c, r * 0.16f, Col(255, 244, 210), 20);
        return true;
    }
    if (has("Powder keg")) {
        dl->AddRectFilled(ImVec2(c.x - 0.45f * r, c.y - 0.6f * r), ImVec2(c.x + 0.45f * r, c.y + 0.6f * r), Col(150, 40, 30), 0.15f * r);
        for (float y : { -0.35f, 0.35f }) dl->AddLine(ImVec2(c.x - 0.45f * r, c.y + y * r), ImVec2(c.x + 0.45f * r, c.y + y * r), ink, 0.08f * r);
        return true;
    }
    return false;
}
// The big word of a tile with no picture: what comes after "Kind: " ("Ground: raise" -> RAISE), a time ("Noon 12:00" -> 12:00),
// else the initials.
void BigWord(const char* name, char* out, size_t n) {
    out[0] = 0;
    if (const char* c = strstr(name, ": ")) {
        size_t k = 0; for (const char* q = c + 2; *q && k + 1 < n && k < 40; ++q) out[k++] = (char)toupper((unsigned char)*q); out[k] = 0;
        return;
    }
    const char* sp = strrchr(name, ' ');
    if (sp && strchr(sp, ':') && isdigit((unsigned char)sp[1])) { strncpy_s(out, n, sp + 1, _TRUNCATE); return; }
    int k = 0; for (const char* q = name; *q && k < 2; ++q) if ((q == name || q[-1] == ' ' || q[-1] == '_') && isalpha((unsigned char)*q)) out[k++] = (char)toupper(*q);
    out[k] = 0;
}
// The land tools: the ground's outline before (thin) and after (solid), and which way it goes.
static bool LandIcon(ImDrawList* dl, ImVec2 c, float r, const char* n, ImU32 ink, ImU32 faint) {
    enum { up, down, flat, smooth, rough, hills, crags, wear, road, kinds };
    static const char* const m[kinds] = { "Raise", "Lower", "Flatten", "Smooth", "Roughen", "Rolling hills", "Rocky crags", "Wear down", " road" };
    int k = 0; while (k < kinds && !strstr(n, m[k])) ++k; if (k == kinds) return false;
    auto bump = [](float x, float w) { const float q = x / w; return q * q < 1 ? (1 - q * q) * (1 - q * q) : 0.0f; };
    auto was = [&](float x) { return k == flat || k == smooth || k == wear ? 0.55f * bump(x + 0.35f, 0.5f) + 0.4f * bump(x - 0.45f, 0.4f) : 0.0f; };
    auto is = [&](float x) -> float {
        switch (k) {
        case up: return 0.9f * bump(x, 0.8f); case down: return -0.8f * bump(x, 0.8f); case flat: return 0.15f; case smooth: return 0.3f * bump(x, 1.2f);
        case rough: return 0.16f * sinf(x * 23) + 0.1f * sinf(x * 41 + 1); case hills: return 0.5f * bump(x + 0.45f, 0.5f) + 0.7f * bump(x - 0.4f, 0.55f);
        case crags: { const float t = x * 2.2f + 5, f = t - floorf(t); return 0.75f * (1 - fabsf(2 * f - 1)); } case wear: return 0.6f * was(x) - 0.04f; } return 0; };
    const float by = c.y + 0.35f * r, w = 1.25f * r;
    if (k == road) { for (float q : { -1.0f, 1.0f }) dl->AddLine(ImVec2(c.x + q * 0.9f * r, c.y + 0.8f * r), ImVec2(c.x + q * 0.22f * r, c.y - 0.8f * r), ink, 0.08f * r); for (int i = 0; i < 4; ++i) dl->AddLine(ImVec2(c.x, c.y + (0.7f - i * 0.4f) * r), ImVec2(c.x, c.y + (0.5f - i * 0.4f) * r), faint, 0.08f * r); return true; }
    enum { N = 48 }; ImVec2 a[N + 1], b[N + 1];
    for (int i = 0; i <= N; ++i) { const float x = -1 + 2.0f * i / N; a[i] = ImVec2(c.x + x * w, by - was(x) * r); b[i] = ImVec2(c.x + x * w, by - is(x) * r); }
    for (int i = 0; i < N; ++i) dl->AddQuadFilled(b[i], b[i + 1], ImVec2(b[i + 1].x, c.y + 1.2f * r), ImVec2(b[i].x, c.y + 1.2f * r), faint);
    dl->AddPolyline(a, N + 1, faint, 0, 0.05f * r); dl->AddPolyline(b, N + 1, ink, 0, 0.09f * r);
    if (k == up || k == down) { const float d = k == up ? -1.0f : 1.0f, y = k == up ? c.y - 0.85f * r : c.y - 0.2f * r, q = 0.2f * r; dl->AddTriangleFilled(ImVec2(c.x, y + d * q), ImVec2(c.x - q, y - d * q * 0.6f), ImVec2(c.x + q, y - d * q * 0.6f), ink); }
    return true;
}
