#pragma once
#include "gfx.h"
const SkyField kSkyFields[kNSky] = {
    {"Coverage", 0.3f, -0.5f, 1.2f, "How much of the sky clouds fill in fair weather; storms add to it"},
    {"Density", 0.03f, 0.005f, 0.12f, "How thick the clouds are"},
    {"Height", 900, 400, 4000, "Height of the cloud base (m)"},
    {"Thickness", 1900, 500, 5000, "Height of the tallest clouds (m)"},
    {"Size", 3000, 1000, 12000, "Size of a cloud (m)"},
    {"Detail", 1, 0, 2.5f, "Wispiness of the edges"},
    {"Wind", 10, 0, 120, "How fast the clouds drift and change shape (m/s)"},
    {"SunLight", 1, 0, 3, "Sun and moon light on the clouds"},
    {"SkyLight", 1, 0, 3, "Sky light in their shaded side"},
    {"Halo", 1, 0, 3, "Glow around the sun"},
    {"Haze", 1, 0, 3, "How soon far clouds sink into the horizon"},
    {"Steps", 56, 24, 128, "March steps: quality against speed"},
    {"HighClouds", 1, 0, 2.5f, "Thin streaks of ice cloud high above"},
};
