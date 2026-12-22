#pragma once
// Editor state shared between the game-frame side (ac4mapcreator.cpp) and the overlay (overlay.cpp).
enum { kTabTerrain, kTabPaint, kTabCaves, kTabPlants, kTabObjects, kTabMisc, kTabPeople, kTabShips, kTabQuests, kTabWeather, kTabs };
enum { kSilTris = 16000, kRing = 40, kLines = 12000 };
enum { kMaxItems = 4096, kWin = 96, kMaxMarks = 64, kLegend = 16, kLibCols = 6 };   // kLibCols: the full-screen Library's columns   // kWin: the strip's window of items sent to the panel
struct Mark { float nx, ny, dist; char label[48]; };
struct LegendItem { char g[8]; char t[40]; };   // a pad button and what it does now   // nx, ny: -1..1 of the half height from the screen centre
struct EditorView {
    bool open; int tab; int item; int nItems; int winFirst; char items[kWin][64];
    int keys[kWin]; unsigned long long ids[kWin]; bool live[kWin]; int previewKey; int stable; bool touring;
    float cursor[3]; bool cursorOk; int placed; int saveState; float yawDeg; float lift; float cam[3]; int detail;   // detail: kDetailNames index
    bool sel; char selName[64]; int selDetail; int changes;
    bool pv; float pvX, pvY, pvSize; unsigned long long pvId;   // picture preview of an item not loaded here (centre, side; half-height units)
    int nSil; float silXY[kSilTris * 3][2]; unsigned silCol[kSilTris];   // silhouettes (preview gray, placed pieces tinted): projected triangles, far to near
    int nLines; float lines[kLines][2][2]; unsigned lineCol[kLines];   // the new shape of the ground, as a mesh of lines
    int nRing; float ring[kRing][2]; float brushR; char brushName[48];   // brush circle at the cursor
    int snap; bool chain, chainOn;   // grid step in metres, 0 = off
    int nMarks; Mark marks[kMaxMarks];
    unsigned tileCol[kWin];   // a colour swatch for the tile (surfaces), 0 = none
    bool pvSil;   // the preview is drawn as a silhouette (no picture then)
    bool unsaved; char saveWhy[160]; float saveHold;   // saveHold: 0..1 while the left stick is held
    char toast[200]; int toastAge; bool toastBad;   // the last action's line, and how old it is (ms)
    bool searching; char query[48]; int nHits, hitAt;
    bool naming; float hour; bool hold; long weather;
    bool selOk; float selX, selY;   // the selected object on screen
    int nLegend; LegendItem legend[kLegend];
    int nQuest; char quest[12][64]; int questReward;
    int app;   // 0 Map Editor (the live world), 1 Map Creator (the own map)
    bool libOpen; bool hoverOk; float hoverPos[3]; char hoverName[96]; int tabCount[kTabs];
    int nMini; struct MiniDot { float x, y, r; unsigned col; } mini[1024];   // Map Creator: a top-down map (world metres): ground touches, pieces
    int nEdge; float edge[64][2]; bool edgeClosed; float camXY[2], camDir[2];   // the play area's corners; the camera and where it looks   // the full-screen Library is open; pieces in each tab
    char banner[96];   // in play (panel closed): the play-area warning, drawn alone   // the map's quest, shown on the Quests tab
};
enum { kDetails = 5 };
static const char* const kDetailNames[kDetails] = { "Normal", "Full", "Low", "Far x2", "Far x4" };   // build-mod Add::lod: -, full, low, far2, far4
void EditorViewCopy(EditorView& out);
bool EditorViewOpen();
void OverlayPicDir(const char* dir);   // <game>\\MapCreator\\pics\\ : catalog pictures <HEXID>.png
