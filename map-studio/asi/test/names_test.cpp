// g++ -std=c++17 -Wall names_test.cpp -o names_test && ./names_test
#include "../editor_names.h"
#include <stdio.h>
int main() {
    static const struct { const char* n; const char* f; LibCat c; } T[] = {
        { "SF Dt Floor01D", "Floor", cBuildings }, { "House 638 (Nassau)", "House", cBuildings }, { "House 998 (Havana)", "House", cBuildings }, { "WoodenFence 01A", "Wooden fence", cBuildings },
        { "AmbreKey Temple CrateStack Small", "Ambre key temple crate stack small", cProps }, { "BAHIA MineRail Turn Dmg", "Bahia mine rail turn broken", cBuildings },
        { "WoodenStaircase 3x3", "Wooden staircase 3x3", cBuildings }, { "SinglePillar 1m", "Single pillar 1m", cBuildings }, { "Scafolding01A", "Scaffolding", cBuildings },
        { "Sound - Cayman Bay", "Sound Cayman bay", cSounds }, { "Dock Pillars (Principe)", "Dock pillars", cHarbour }, { "MedRock", "Medium rock", cRocks }, { "Stalking Shrubs", "Stalking shrubs", cNature },
        { "Prop Beer Mug Group", "Beer mug group", cProps }, { "01A", "01A", cProps }, { "SQ12 M30 Placeholder GEN TablePub (Havana)", "Placeholder table pub", cProps } };
    int bad = 0;
    for (auto& t : T) { const std::string f = FriendlyName(t.n); const LibCat c = PieceKind(t.n); if (f != t.f || c != t.c) { ++bad; printf("%s -> \"%s\" / %s\n", t.n, f.c_str(), kCatNames[c]); } }
    if (!HiddenPiece("CliffBlocker 16 01A9254") || HiddenPiece("House 1")) { ++bad; puts("hidden"); }
    printf("%d names, %d wrong\n", (int)(sizeof T / sizeof *T), bad); return bad != 0;
}
