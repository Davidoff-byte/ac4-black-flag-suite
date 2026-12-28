// What a new map can start as. All are cut from the Cozumel map (newmap.rs); "flood" lays its old island under the sea.
// Ground lines as ground.txt: S (shape) or P (paint), what, x, y, radius, strength, level, stroke.
// One land stroke reaches its level only at its centre; the same stroke again widens the flat part (measured 2026-12-28).
#define TWICE(l) l l
#define FOUR(l) TWICE(l) TWICE(l)
#define OWN_HEAD "DataPC_Cozumel.forge\nCell00340_DataBlock\n"
static const MapKind kMapKinds[] = {
    { "island", "Small island", "A sandy island with grass in the middle and a low hill. Shape it into anything.",
      OWN_HEAD "{\"land\":\"island\",\"start\":[40,0,3.5],\"turn\":0}\n\"flood\":-10\n",
      FOUR("S land 40 0 52 1 3 1\n") FOUR("S land 78 22 40 1 3.5 1\n") FOUR("S land 6 -20 36 1 2.5 1\n") TWICE("S land 74 26 24 1 9 1\n") "S smooth 74 26 30 0.5 9 1\n"
      "P sand 40 0 80 1 0 1\nP sand 80 24 66 1 0 1\nP sand 4 -20 58 1 0 1\nP moss 46 6 36 1 0 1\nP moss 76 26 34 1 0 1\n" },
    { "sea", "Open sea", "Only water and one small sandbank to stand on. Build land wherever you want it.",
      OWN_HEAD "{\"land\":\"island\",\"start\":[40,0,2.3],\"turn\":0}\n\"flood\":-10\n",
      FOUR("S land 40 0 18 1 2 1\n") "P sand 40 0 30 1 0 1\n" },
    // (The natural Cozumel ground without its objects was a third kind until 2026-12-28: full of holes where rocks had stood.)
    { "big", "Big island", "A wide island with a mountain, hills, meadows and beaches. Room for a town.",
      OWN_HEAD "{\"land\":\"island\",\"start\":[-5,-35,3.4],\"turn\":0}\n\"flood\":-10\n",
      FOUR("S land 60 -10 95 1 3 1\n") FOUR("S land 0 -40 75 1 2.5 1\n") FOUR("S land 110 40 80 1 4 1\n") FOUR("S land 30 60 70 1 3 1\n")
      TWICE("S land 95 35 58 1 12 1\n") "S land 100 38 36 1 23 1\n" TWICE("S land 30 62 36 1 9 1\n") "S hills 70 -55 40 1 0 1\nS crags 100 38 28 1.2 0 1\nS smooth 60 0 100 0.5 0 1\nS smooth 60 0 100 0.5 0 1\n"
      "P sand 60 -10 118 1 0 1\nP sand 0 -40 95 1 0 1\nP sand 110 40 100 1 0 1\nP sand 30 60 90 1 0 1\n"
      "P moss 60 -5 88 1 0 1\nP moss 10 -30 48 1 0 1\nP moss 108 38 76 1 0 1\nP moss 30 58 58 1 0 1\nP cliff 100 38 24 1 0 1\n" },
};
#undef OWN_HEAD
#undef FOUR
#undef TWICE
