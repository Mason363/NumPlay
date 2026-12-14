// Apotris for the NumWorks calculator.
//
// A game by akouzoukos (AGPL-3.0), not affiliated with them. This version made as part of NumPlay.
#include "ui.h"

static Save saveData;
Save* save = &saveData;
Keys keys;

#ifndef HOST
uint32_t perf_frames __attribute__((used)); // read by tools/emu.py
uint32_t perf_max __attribute__((used));
#else
uint32_t perf_frames, perf_max;
#endif

// the screen, strip by strip (24 rows each)
void app_frame(uint16_t* strip) {
    for (int y = 0; y < SCREEN_H; y += STRIP_H) {
        g_strip(strip, y, STRIP_H);
        app_draw();
        plat_push(0, y, SCREEN_W, STRIP_H, strip);
    }
}

void app_begin() {
    save_load(saveData);
    randSetFullState((uint32_t)save->seed ^ (plat_millis() * 2654435761u));
    save->seed++;
    scene_go(SC_TITLE);
}

// one 60th of a second; first: the first of the frames caught up, the only one that sees keys go down
void app_step(uint32_t down, uint32_t prev, bool first) {
    keys.down = down;
    keys.hit = first ? down & ~prev : 0;
    keys.up = first ? prev & ~down : 0;
    app_tick();
}

#ifndef HOST
int main() {
    uint16_t strip[SCREEN_W * STRIP_H];
    plat_begin();
    app_begin();
    // the game's frames at 60 a second, caught up 3 at most before drawing
    uint32_t next = plat_millis() * 3, prev = 0;
    for (;;) {
        const uint32_t down = plat_keys();
        if (down & K_HOME) {
            game_quit_save();
            break;
        }
        int n = 0;
        const uint32_t now = plat_millis() * 3;
        while ((int32_t)(now - next) >= 0 && n < 3 && !app_quit) {
            app_step(down, prev, n == 0);
            next += 50;
            n++;
        }
        if (n)
            prev = down;
        if (app_quit) {
            save_write(*save);
            break;
        }
        if ((int32_t)(now - next) > 300)
            next = now;
        if (n) {
            const uint32_t t0 = plat_millis();
            app_frame(strip);
            const uint32_t dt = plat_millis() - t0;
            if (dt > perf_max && perf_frames > 30)
                perf_max = dt;
            perf_frames++;
        } else {
            plat_sleep(1);
        }
    }
    return plat_end();
}
#endif
