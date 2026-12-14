// Plays Apotris on a computer, with scripted keys, and saves frames.
//
//   play [--frames N] [--keys "10-40:right,50:ok,..."] [--shots 30,60|every:N] [--out DIR] [--saves DIR]
//        [--mode M[,SUB[,GOAL]]] [--bot] [--fuzz SEED] [--draw]
//
// Keys: left right up down ok cw ccw 180 hold zone back home. "a-b:key" holds it from frame a to b, "a:key" one frame.
// --mode starts that game (Apotris's mode number: 1 Marathon .. 13 Death) past the menus; --bot then plays it with
// Apotris's own bot. --fuzz presses random keys everywhere (Home left out). --draw draws every frame.
// Screenshots are DIR/shot_<frame>.ppm. At the end: END scene S mode M score N lines L lost X won Y.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <new>
#include "../src/ui.h"

extern "C" {
extern uint32_t host_keys, host_time;
void host_shot(const char* path);
void host_save_dir(const char* d);
}
void app_begin();
void app_step(uint32_t down, uint32_t prev, bool first);
void app_frame(uint16_t* strip);

struct Hold {
    int a, b;
    uint32_t k;
};
static Hold holds[4096];
static int nholds;
static int shots[4096], nshots, every;

static uint32_t key_of(const char* s) {
    static const char* const names[] = {"left", "right", "up", "down", "ok",   "cw",
                                        "ccw",  "180",   "hold", "zone", "back", "home"};
    static const uint32_t bits[] = {K_LEFT, K_RIGHT, K_UP,   K_DOWN, K_OK,   K_CW,
                                    K_CCW,  K_180,   K_HOLD, K_ZONE, K_BACK, K_HOME};
    for (int i = 0; i < 12; i++)
        if (!strcmp(s, names[i]))
            return bits[i];
    fprintf(stderr, "unknown key %s\n", s);
    exit(2);
}

static void parse_keys(const char* spec) {
    static char buf[65536];
    snprintf(buf, sizeof buf, "%s", spec);
    for (char* tok = strtok(buf, ","); tok; tok = strtok(nullptr, ",")) {
        int a, b;
        char k[16];
        if (sscanf(tok, "%d-%d:%15s", &a, &b, k) == 3)
            holds[nholds++] = Hold{a, b, key_of(k)};
        else if (sscanf(tok, "%d:%15s", &a, k) == 2)
            holds[nholds++] = Hold{a, a, key_of(k)};
    }
}

static BlockEngine::Bot* autoBot;
static BlockEngine::Game* autoGame;
static uint32_t fuzz_state;
static uint32_t fuzz_next() {
    fuzz_state = fuzz_state * 1664525u + 1013904223u;
    return fuzz_state >> 8;
}

int main(int argc, char** argv) {
    int nframes = 600, mode = 0, sub = 0, goal = -1;
    bool bot = false, draw = false, fuzz = false;
    const char* out = "build/shots";
    const char* saves = "build/host-saves";
    for (int i = 1; i < argc; i++) {
        const char* a = argv[i];
        const char* v = i + 1 < argc ? argv[i + 1] : "";
        if (!strcmp(a, "--frames"))
            nframes = atoi(v), i++;
        else if (!strcmp(a, "--keys"))
            parse_keys(v), i++;
        else if (!strcmp(a, "--shots")) {
            if (!strncmp(v, "every:", 6))
                every = atoi(v + 6);
            else {
                static char b[65536];
                snprintf(b, sizeof b, "%s", v);
                for (char* t = strtok(b, ","); t; t = strtok(nullptr, ","))
                    shots[nshots++] = atoi(t);
            }
            i++;
        } else if (!strcmp(a, "--out"))
            out = v, i++;
        else if (!strcmp(a, "--saves"))
            saves = v, i++;
        else if (!strcmp(a, "--mode")) {
            sscanf(v, "%d,%d,%d", &mode, &sub, &goal);
            i++;
        } else if (!strcmp(a, "--bot"))
            bot = true;
        else if (!strcmp(a, "--draw"))
            draw = true;
        else if (!strcmp(a, "--fuzz"))
            fuzz = true, fuzz_state = (uint32_t)atoi(v), i++;
        else {
            fprintf(stderr, "unknown option %s\n", a);
            return 2;
        }
    }
    mkdir(out, 0755);
    mkdir(saves, 0755);
    host_save_dir(saves);
    static uint16_t strip[SCREEN_W * STRIP_H];
    app_begin();
    if (mode) {
        BlockEngine::Options o;
        o.mode = (BlockEngine::Modes)mode;
        o.subMode = sub;
        o.level = 1;
        if (goal >= 0)
            o.goal = goal;
        else if (mode == BlockEngine::MARATHON)
            o.goal = 150;
        else if (mode == BlockEngine::SPRINT)
            o.goal = 40;
        else if (mode == BlockEngine::DIG)
            o.goal = 10;
        else if (mode == BlockEngine::ULTRA || mode == BlockEngine::BLITZ)
            o.goal = 2 * 3600;
        else if (mode == BlockEngine::SURVIVAL)
            o.goal = 1;
        else if (mode == BlockEngine::BATTLE) {
            o.goal = 250;
            botThinkingSpeed = 12;
            botSleepDuration = 15;
            botStepMax = 10;
        }
        o.rotationSystem = save->settings.rotationSystem;
        o.randomizer = save->settings.randomizer;
        V.demo = false;
        game_start(o, 12345, 0);
        save->seenGuide = 1;
        scene_go(SC_GAME);
        if (bot) {
            // Apotris's bot plays the player's game (as the title's demo does)
            botThinkingSpeed = getenv("BOT_THINK") ? atoi(getenv("BOT_THINK")) : 6;
            botSleepDuration = getenv("BOT_SLEEP") ? atoi(getenv("BOT_SLEEP")) : 4;
            botStepMax = getenv("BOT_STEP") ? atoi(getenv("BOT_STEP")) : 2;
            static unsigned char mem[sizeof(BlockEngine::Bot)] __attribute__((aligned(8)));
            autoBot = new (mem) BlockEngine::Bot(game);
            autoGame = game;
        }
    }
    uint32_t prev = 0;
    int si = 0;
    int launches = 1;
    for (int f = 0; f < nframes; f++) {
        if (app_quit) {
            if (!fuzz)
                break;
            // the fuzzer opens the game again, as a player would
            app_quit = false;
            app_begin();
            launches++;
        }
        uint32_t k = 0;
        for (int i = 0; i < nholds; i++)
            if (f >= holds[i].a && f <= holds[i].b)
                k |= holds[i].k;
        if (fuzz) {
            static uint32_t held = 0;
            static int left = 0;
            if (left-- <= 0) {
                held = fuzz_next() & 0x7ff; // every key but Home
                if (fuzz_next() % 3)
                    held &= held - 1;
                left = (int)(fuzz_next() % 12);
            }
            k = held;
        }
        if (autoBot && game == autoGame && scene == SC_GAME && V.counted && !V.ended)
            autoBot->run();
        host_keys = k;
        if (k & K_HOME) {
            game_quit_save();
            break;
        }
        const int sc0 = scene;
        app_step(k, prev, true);
        prev = k;
        if (getenv("TRACE") && scene != sc0)
            printf("frame %d: scene %d -> %d, score %d lines %d timer %d\n", f, sc0, scene, game ? (int)game->score : 0,
                   game ? game->linesCleared : 0, game ? game->timer : 0);
        host_time += 17;
        bool shot = every ? f % every == 0 : false;
        while (si < nshots && shots[si] < f)
            si++;
        if (si < nshots && shots[si] == f)
            shot = true;
        if (shot || draw) {
            app_frame(strip);
            if (shot) {
                char p[512];
                snprintf(p, sizeof p, "%s/shot_%05d.ppm", out, f);
                host_shot(p);
            }
        }
    }
    if (fuzz)
        printf("LAUNCHES %d\n", launches);
    printf("END scene %d mode %d score %d lines %d lost %d won %d timer %d\n", scene, game ? game->gameMode : -1,
           game ? (int)game->score : 0, game ? game->linesCleared : 0, game ? game->lost : 0, game ? game->won : 0,
           game ? game->timer : 0);
    return 0;
}
