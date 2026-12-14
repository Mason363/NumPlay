// Apotris for NumPlay: settings, saves and scenes
#pragma once
#include <stdint.h>

// Apotris's settings that the calculator keeps (save.h Settings), same values and defaults
struct Settings {
    // graphics
    int16_t skin;          // 0-14
    int8_t colors;         // palette 0-6
    int8_t palette;        // frame color 0-7
    int8_t shadow;         // ghost piece 0-7
    int8_t grid;           // backgroundGrid 0-7
    int8_t frameBackground;// 0-2
    int8_t backgroundType; // 0 single, 1 dual
    int8_t clearEffect;    // clear style 0-3
    int8_t clearText;      // 0 off, 1 combo only, 2 all
    int8_t shake;          // 0-4 (shakeAmount)
    int8_t edges, lightMode, effects, placeEffect;
    uint32_t gradient;
    // handling
    int8_t das, arr, sfr, dropProtection;
    int8_t directionalDas, irs, ihs, initialType, delaySoftDrop, sonicDrop;
    // gameplay
    int8_t maxQueue, rotationSystem, randomizer, goalLine, peek, spawnPreview, proMode;
    int8_t customDas, big;
    int8_t pad[1];
};

struct Entry {
    char name[9];
    int8_t pro;
    int16_t grade;
    int32_t value;
};
struct Board {
    Entry e[5];
};

// boards in Apotris's order (ModeBoards)
struct Boards {
    Board marathon[4], sprint[3], dig[3], ultra[3], blitz[2], combo, survival[3], sprintAttack[3],
        digEfficiency[3], classic[2], master[2], zone[4];
    uint32_t zen;
    Board death[2], tower[4];
    uint32_t zenTower, zenLines;
    Board cascade[4];
    uint32_t zenCascade, zenZone;
};

struct TotalStats {
    int32_t timePlayed, gamesStarted, gamesCompleted, gamesLost;
    int32_t clears[4], tspins, perfectClears, maxStreak, maxCombo, holds;
    int32_t maxLevel, totalLines;
    int32_t maxZoned, maxCascade, secretGrade;
};

// the last options picked on each mode's page
struct ModeOptions {
    int8_t sel[16][6];
};

struct Save {
    uint32_t magic;
    uint16_t version, size;
    Settings settings;
    Boards boards;
    TotalStats stats;
    ModeOptions options;
    char latestName[9];
    uint8_t seenGuide;
    uint8_t pad[2];
    int32_t seed;
};

extern Save* save;

void settings_defaults(Settings& s);
void graphics_defaults(Settings& s);
void handling_defaults(Settings& s);
void gameplay_defaults(Settings& s);
void save_reset(Save& s);
bool save_load(Save& s);
void save_write(const Save& s);
