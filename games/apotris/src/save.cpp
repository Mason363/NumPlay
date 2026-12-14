// Apotris's save, as one file: settings, leaderboards, stats (saving.cpp defaults)
#include <string.h>
#include "apo.h"
#include "engine/blockEngine.hpp"
#include "plat.h"
extern "C" {
#include "../../common/np_saves.h"
}

#define APO_SAVE "apotris.sav"
#define APO_SCRIPT "apotris_saves.py"
#define APO_MAGIC 0x314f5041u // "APO1"
#define APO_VERSION 1

void graphics_defaults(Settings& s) {
    s.skin = 12;
    s.colors = 1;
    s.palette = 5;
    s.shadow = 5;
    s.grid = 6;
    s.frameBackground = 1;
    s.backgroundType = 1;
    s.clearEffect = 2;
    s.clearText = 2;
    s.shake = 2;
    s.edges = 1;
    s.lightMode = 0;
    s.effects = 1;
    s.placeEffect = 1;
    s.gradient = 0x2dd827bf;
}

void handling_defaults(Settings& s) {
    s.das = 11;
    s.arr = 2;
    s.sfr = 2;
    s.dropProtection = 8;
    s.directionalDas = 1;
    s.irs = 1;
    s.ihs = 1;
    s.initialType = 1;
    s.delaySoftDrop = 0;
    s.sonicDrop = 0;
    s.customDas = 0;
}

void gameplay_defaults(Settings& s) {
    s.maxQueue = 5;
    s.rotationSystem = BlockEngine::SRS;
    s.randomizer = BlockEngine::BAG_7;
    s.goalLine = 2;
    s.peek = 1;
    s.spawnPreview = 0;
    s.proMode = 0;
    s.big = 0;
}

void settings_defaults(Settings& s) {
    memset(&s, 0, sizeof s);
    graphics_defaults(s);
    handling_defaults(s);
    gameplay_defaults(s);
}

void save_reset(Save& s) {
    memset(&s, 0, sizeof s);
    s.magic = APO_MAGIC;
    s.version = APO_VERSION;
    s.size = sizeof s;
    settings_defaults(s.settings);
    memcpy(s.latestName, "        ", 9);
    memset(&s.options, -1, sizeof s.options); // each mode's own defaults (menus.cpp)
}

static bool in(int v, int lo, int hi) { return v >= lo && v <= hi; }

static bool settings_ok(const Settings& s) {
    return (in(s.skin, 0, 14) || s.skin == 1001 || s.skin == 1002) && in(s.colors, 0, 6) && in(s.palette, 0, 7) &&
           in(s.shadow, 0, 7) && in(s.grid, 0, 7) && in(s.frameBackground, 0, 2) && in(s.backgroundType, 0, 1) &&
           in(s.clearEffect, 0, 3) && in(s.clearText, 0, 2) && in(s.shake, 0, 4) && in(s.das, 1, 60) &&
           in(s.arr, -1, 3) && in(s.sfr, -1, 3) && in(s.dropProtection, 0, 20) && in(s.maxQueue, 1, 5) &&
           in(s.rotationSystem, 0, 4) && in(s.randomizer, 0, 2) && in(s.goalLine, 0, 2) && in(s.customDas, 0, 1) && in(s.big, 0, 1) &&
           in(s.lightMode, 0, 1) && in(s.effects, 0, 2);
}

static const char* script() { return plat_in_numplay() ? NP_SAVES_NUMPLAY : APO_SCRIPT; }

static bool file_ok(const void* data, uint32_t n) {
    const Save* s = (const Save*)data;
    return n == sizeof(Save) && s->magic == APO_MAGIC && s->version == APO_VERSION && s->size == sizeof(Save) &&
           settings_ok(s->settings);
}

bool save_load(Save& s) {
    if (np_save_load(script(), APO_SAVE, &s, sizeof s, file_ok) < 0 || !file_ok(&s, sizeof s)) {
        save_reset(s);
        return false;
    }
    // a bone skin only lasts the game it came in
    if (s.settings.skin > 1000)
        s.settings.skin = 12;
    for (int i = 0; i < 9; i++)
        if (!s.latestName[i])
            s.latestName[i] = ' ';
    s.latestName[8] = 0;
    return true;
}

void save_write(const Save& s) { np_save_write(script(), APO_SAVE, &s, sizeof s); }
