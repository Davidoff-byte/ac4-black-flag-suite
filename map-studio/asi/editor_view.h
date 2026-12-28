#pragma once
// Editor state shared between the game-frame side (ac4mapcreator.cpp) and the overlay (overlay.cpp, editor_ui.inl).
enum { kTabTerrain, kTabPaint, kTabCaves, kTabPlants, kTabObjects, kTabMisc, kTabPeople, kTabShips, kTabQuests, kTabWeather, kTabs };   // the item lists the game side fills; the Library shows its own kinds (editor_names.h)
enum { kSilTris = 16000, kRing = 40, kLines = 12000 };
enum { kMaxItems = 4096, kWin = 96, kMaxMarks = 64, kHints = 6, kLibCols = 6, kRows = 32, kViewCats = 16 };   // kWin: the part of the Library's tiles sent to the panel; kLibCols: its columns
struct Mark { float nx, ny, dist; char label[48]; };   // nx, ny: -1..1 of the half height from the screen centre
struct Hint { char g[12]; char t[32]; };   // pad buttons ("A", "X Y") and what they do now
struct RowView { char label[56]; char value[48]; bool more, set, off; };   // more: opens a page; set: left / right change the value; off: can't be used now
struct EditorView {
    bool open; int mode, hand;   // FlowMode, FlowHand
    int app;   // 0 Map Editor (the live world), 1 Map Creator (the own map)
    char mapName[48]; int placed; int saveState; bool unsaved; char saveWhy[160];
    // the Library: kinds, and a window of the open kind's tiles
    int nCats, cat; int cats[kViewCats], catCount[kViewCats]; char crumb[64];   // cats: LibCat; crumb: the piece whose looks are shown
    int item, nItems, winFirst; char items[kWin][64]; int looks[kWin]; int keys[kWin]; unsigned long long ids[kWin]; int tabs[kWin]; unsigned tileCol[kWin]; int tileMat[kWin];   // tileCol: a colour swatch for the tile (surfaces), 0 = none; tileMat: the ground material + 1, 0 = none
    bool searching; char query[48];
    // in hand
    char handName[64], handSub[96]; int handKey, handTab; unsigned long long handId; unsigned handCol; int handMat; int previewKey, stable;
    // the Adjust and Menu lists
    char title[48], note[200]; int mapsPic; int nRows, rowAt;   // mapsPic: beside the maps, 0 nothing, 1 a map from above (mini), 2 the Caribbean
    RowView rows[kRows];
    int nHints; Hint hints[kHints];
    // the world: cursor, what it is on, silhouettes, lines, marks
    bool cursorOk; float cam[3];
    bool hoverOk; float hoverX, hoverY; char hoverName[96];   // on screen, half-height units
    bool pv; float pvX, pvY, pvSize; unsigned long long pvId; bool pvSil;   // picture preview of a piece that is not loaded here and has no silhouette
    int nSil; float silXY[kSilTris * 3][2]; unsigned silCol[kSilTris];   // silhouettes: projected triangles, far to near
    int nLines; float lines[kLines][2][2]; unsigned lineCol[kLines];
    int nRing; float ring[kRing][2]; float brushR;
    int nMarks; Mark marks[kMaxMarks];
    char toast[200]; int toastAge; bool toastBad;   // the last action's line, and how old it is (ms)
    // the map from above, beside the menu
    int nMini; struct MiniDot { float x, y, r; unsigned col; } mini[1024];
    int nEdge; float edge[64][2]; bool edgeClosed; float camXY[2], camDir[2];
    char banner[96];   // in play (panel closed): the play-area warning, drawn alone
};
enum { kDetails = 5 };
static const char* const kDetailNames[kDetails] = { "Normal", "Full", "Low", "Far x2", "Far x4" };   // build-mod Add::lod: -, full, low, far2, far4
void EditorViewCopy(EditorView& out);
bool EditorViewOpen();
void OverlayPicDir(const char* dir);   // <game>\\MapCreator\\pics\\ : catalog pictures <HEXID>.png
