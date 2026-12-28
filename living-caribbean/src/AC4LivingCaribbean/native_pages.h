// AC4LivingCaribbean - the pages of the pause menu's "living caribbean" (Stage 1): the text the game's own page asks for.
#pragma once
#include <stdint.h>

enum PageTab { PAGE_SEA = 0, PAGE_CAPTAINS = 1, PAGE_EMPIRE = 2, PAGE_CONTRACTS = 3, PAGE_WORD = 4, PAGE_VENTURES = 5, PAGE_SHIP = 6, PAGE_LEGEND = 7, PAGE_TABS = 8 };
enum PageMark { PM_NONE = 0, PM_CAPTAIN = 1, PM_HUNTED = 2, PM_KING = 3, PM_GRUDGE = 4, PM_UPON = 5, PM_FORT = 6, PM_PORT = 7 };
struct PageRow {
    int id;             // unique in its tab; -1 = a line that cannot be chosen
    char name[56];      // the list line, UTF-8
    char info[2048];    // the panel, the game's html: font size / color, br
    char a[36], x[36];  // what the A and X buttons do on this row; empty = no prompt
    int mark;           // PageMark, for the sea chart; PM_NONE = not on the chart
    float wx, wy;       // where, in world metres
    uint32_t color;
};
const int PAGE_ROWS_MAX = 48;

void Pages_Set(int tab, const PageRow* r, int n);          // any thread: replaces a tab's rows; the version grows only when something changed
void Pages_SetPlayer(bool have, float x, float y, float dx, float dy);
void Pages_Show(int tab, bool on);                         // a tab that is off is not offered by the page
bool Pages_Answer(const wchar_t* name, const wchar_t* p1, wchar_t* out, size_t cap);   // menu threads; false = not a page question
bool Pages_Send(const char* id, int* tab, int* row, char* button);                     // "alc_do_<tab>_<row>_<a|x>"
void Pages_Start(int tab, int row);                       // N30, any thread: the tab and row the page opens at (row -1: the first)
bool Pages_IsOpen();
void Pages_Opened(bool on);
void Html(char* out, size_t cap, const char* fmt, ...);    // appends

// The game's own message box and objective line (native_ui.cpp), shown from the game tick, one box at a time. "Title: text" becomes title and text.
// The overlay shows the notice instead when [Native] GameMessages=0, or when there is no game tick to show it from.
void Ui_Notice(const char* text, float seconds, uint32_t color);
void Ui_Objective(const char* text);   // "" removes it
