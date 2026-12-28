// AC4 Living Caribbean - plain data handed from the plugin to the overlay (name tags, sea chart). No Windows types.
#pragma once

#include <stdint.h>

#define OVERLAY_TAGS_MAX 18
#define OVERLAY_MARKS_MAX 48
#define OVERLAY_PLACES_MAX 80

// One tag over a ship or a sea position. nx right / ny up, in half screen heights from the screen centre.
typedef struct OverlayTag {
    float nx, ny;
    int behind;          // 1 = behind the camera (nx / ny mirrored)
    int edge;            // 1 = show an arrow at the edge when out of view, 2 = nothing to draw: the game's own prompt stands here, no name over it
    float dist_m;
    int lead;            // 1 = a flagship: its name wins over any other when two would overlap
    float hull01;        // 0..1 hull bar, < 0 none
    unsigned int color;  // 0xRRGGBB
    char title[64];
    char sub[64];
} OverlayTag;

enum { OVM_CAPTAIN = 0, OVM_KING = 1, OVM_GRUDGE = 2, OVM_HUNTED = 3, OVM_HUNTING = 4 };
typedef struct OverlayMark {
    float x, y;          // world metres, +y north
    float hx, hy;        // heading (any length, 0 none)
    float size;          // strength 1..12
    unsigned int color;
    int kind;            // OVM_*
    char label[40];
} OverlayMark;

typedef struct OverlayPlace { float x, y; } OverlayPlace;
typedef struct OverlayChart {
    int on;
    float minx, miny, maxx, maxy;
    int havePlayer;
    float px, py, pdx, pdy;
    int n;
    OverlayMark m[OVERLAY_MARKS_MAX];   // nearest first (labels are given in this order)
    int places;
    OverlayPlace place[OVERLAY_PLACES_MAX];
} OverlayChart;

// Land mask for the chart: one bit per cell, row 0 = south, bit set = land.
typedef struct OverlayMask {
    int w, h;            // 0 = none
    float minx, miny, maxx, maxy;
    uint8_t bits[256 * 256 / 8];
} OverlayMask;
