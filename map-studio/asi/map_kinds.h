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
    { "jungle", "Bare island", "A big natural island with hills, cliffs and beaches, and nothing built on it.",
      OWN_HEAD "{\"land\":\"island\",\"start\":[58,50,12.8],\"turn\":0}\n\n", "" },
};
#undef OWN_HEAD
#undef FOUR
#undef TWICE
