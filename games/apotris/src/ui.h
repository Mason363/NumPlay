// Apotris for NumPlay: keys, scenes and the game screen's state
#pragma once
#include <stdint.h>
#include "apo.h"
#include "art.h"
#include "engine/blockEngine.hpp"

#include "plat.h" // the keypad
struct Keys {
    uint32_t down, hit, up;
};
extern Keys keys;
static inline bool hit(uint32_t k) { return (keys.hit & k) != 0; }
static inline bool held(uint32_t k) { return (keys.down & k) != 0; }
static inline bool released(uint32_t k) { return (keys.up & k) != 0; }

extern BlockEngine::Game* game;
extern BlockEngine::Game* botGame;
extern BlockEngine::Bot* testBot;
extern int botThinkingSpeed, botSleepDuration, botStepMax;
extern bool proMode;
extern Save* save;

// ---- the game screen ----
struct FloatText {
    char text[20];
    int timer;
};
struct PlaceFx {
    int x, y, dx, dy, piece, rotation, rotating, timer;
};
struct Effect {
    int timer, duration, type, x, y;
};

struct View {
    int peek, peekValue, peekShift;
    int shake, shakeBuff, shakeVelocity, push;
    int clearTimer, maxClearTimer, eventPauseTimer, flashTimer;
    int goalLineHeight;
    int gameSeconds;
    bool counted, paused, ended;
    int endAnim, endOff;     // the board sliding away at the end (endAnimation)
    int countdown;           // the 3-2-1 frames left
    FloatText floats[6];
    int nfloats;
    PlaceFx place[3];
    int nplace;
    Effect effects[4];
    int neffects;
    uint8_t glow[20][10];
    uint8_t enemy[20][10];
    int attackFlash, attackAnim;
    int rainbow, rainbowUp, fullMeterTimer;
    int timesPaused;
    int boneSkin;            // a bone skin (Master's last section), 0 none
    int mode;                // the option's index (the leaderboard)
    int initialLevel;
    bool demo;               // the title's demo
    bool veil;               // the graphics settings: the dark veil over the game behind them
};
extern View V;

// scenes
enum SceneId {
    SC_TITLE,
    SC_MENU,    // main menu
    SC_MODES,   // the mode list
    SC_OPTIONS, // a mode's options and leaderboard
    SC_GAME,
    SC_PAUSE,
    SC_END,
    SC_NAME,
    SC_SETTINGS,
    SC_SETLIST,
    SC_STATS,
    SC_CREDITS,
    SC_HELP,
};
void scene_go(int id);
extern int scene;

// game.cpp
void game_start(const BlockEngine::Options& o, int seed, int mode);
void game_restart();
void game_tick();      // one 60th of a second
void game_draw();      // into the current strip
void pause_tick();
void pause_draw();
void end_tick();
void end_draw();
void name_tick();
void name_draw();
void game_quit_save(); // Home: keep the stats
void add_game_stats();
const char* mode_name(int gm);

// view.cpp
void view_reset();
void view_board_tick();   // effects that run every frame
void draw_backdrop_board(bool board, bool pieces);
void draw_game_text();
void float_add(const char* s);
void glow_drop(const BlockEngine::Drop& d);
void place_add(const BlockEngine::Drop& d);
void time_string(char* out, int frames, bool small);
void apply_palettes();

// menus.cpp
void app_tick();          // one 60th of a second, whatever the scene
void app_draw();          // into the current strip
extern bool app_quit;     // the main menu's Quit
void falling_tick();
void falling_draw(bool dim);
void menu_cursor(int x, int y);
void ui_text_center(int gy, const char* s, const Pal& p);
extern int cursorFloat;

// game.cpp: the pause, results and name entry's state, the graphics settings' game
int pause_selection();
int pause_hold();
void pause_reset();
int end_record();
int end_sel();
void name_begin();
const char* name_text();
int name_pos();
bool name_on_done();
bool name_blink();
void preview_start();
void preview_end();
char* put_int(char* p, long v);
