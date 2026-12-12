/* G-Switch 2 for the NumWorks calculator.
 *
 * Inspired by G-Switch 2 by Vasco Freitas (Serius Games), not affiliated with him.
 * NumWorks / NumPlay EADK Platform Adapter.
 */
#include <eadk.h>
#include <string.h>
#include "../../common/epsilon_app.h"
#include "../../common/epsilon_files.h"
#define NP_SAVES_IMPL
#include "../../common/np_saves.h"
#include "gs_game.h"

#ifndef NP_PORT
const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "G-Switch 2";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;
#endif

uint32_t perf_frames __attribute__((used)); /* read by tools/emu.py */
uint32_t perf_max __attribute__((used));

#define GS_SAVE_NAME "gswitch2.sav"
#define GS_COPY_NAME "gswitch2_saves.py"

/* Single static engine state in .bss (zero heap usage) */
static GsGame g_game;

void gs_plat_push_rect(int x, int y, int w, int h, const uint16_t *rgb565_pixels) {
    if (w <= 0 || h <= 0) return;
    eadk_rect_t r = { (uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h };
    eadk_display_push_rect(r, rgb565_pixels);
}

void gs_plat_fill_rect(int x, int y, int w, int h, uint16_t rgb565_color) {
    if (w <= 0 || h <= 0) return;
    eadk_rect_t r = { (uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h };
    eadk_display_push_rect_uniform(r, rgb565_color);
}

uint64_t gs_plat_keys(void) {
    return (uint64_t)eadk_keyboard_scan();
}

uint32_t gs_plat_millis(void) {
    return (uint32_t)eadk_timing_millis();
}

void gs_plat_sleep_ms(uint32_t ms) {
    eadk_timing_msleep(ms);
}

uint32_t gs_plat_random_seed(void) {
    uint32_t r = eadk_random();
    return r ? r : ((uint32_t)eadk_timing_millis() ^ 0xA5A55A5Au);
}

/* the save: a line of gswitch2_saves.py (games/common/np_saves.h), the only files NumWorks' web installer keeps */
bool gs_plat_save_write(const void *data, size_t len) {
    return np_save_write(GS_COPY_NAME, GS_SAVE_NAME, data, (uint32_t)len);
}

bool gs_plat_save_read(void *data, size_t max_len, size_t *out_len) {
    int32_t n = np_save_load(GS_COPY_NAME, GS_SAVE_NAME, data, (uint32_t)max_len, gs_save_ok);
    if (n < 0) return false;
    if (out_len) *out_len = (size_t)n;
    return true;
}

int main(void) {
    np_app_begin();
    gs_game_init(&g_game);

    /* Wait for the launcher's OK keypress to be fully released so it isn't
     * read as the first game input (which would instantly start gameplay). */
    while (eadk_keyboard_scan()) {
        eadk_timing_msleep(10);
    }

    /* Exact 60.0 Hz fixed-timestep loop using thirds-of-a-millisecond (50/3 ms = 16.6667 ms)
     * with catch-up up to 3 logic ticks per rendered frame (keeps exact speed on N0110/N0115/N0120). */
    uint32_t next_tick = gs_plat_millis() * 3u;
    while (g_game.running) {
        uint64_t keys = gs_plat_keys();
        if (gs_key_down(keys, GS_KEY_HOME) || gs_key_down(keys, GS_KEY_ON_OFF)) {
            break;
        }
        int ticks = 0;
        uint32_t now = gs_plat_millis() * 3u;
        while ((int32_t)(now - next_tick) >= 0 && ticks < 3 && g_game.running) {
            keys = gs_plat_keys();
            if (gs_key_down(keys, GS_KEY_HOME) || gs_key_down(keys, GS_KEY_ON_OFF)) {
                g_game.running = false;
                break;
            }
            gs_game_step(&g_game, keys);
            next_tick += 50u;
            ticks++;
        }
        if (!g_game.running) break;
        if ((int32_t)(now - next_tick) > 300) {
            next_tick = now;
        }
        if (ticks > 0) {
            uint32_t t0 = gs_plat_millis();
            gs_game_render(&g_game);
            uint32_t dt = gs_plat_millis() - t0;
            if (dt > perf_max && perf_frames > 30u) perf_max = dt;
            perf_frames++;
        } else {
            gs_plat_sleep_ms(1u);
        }
    }

    gs_game_write_save(&g_game);
    return np_app_end();
}
