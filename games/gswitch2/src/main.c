/* G-Switch 2 for the NumWorks calculator.
 *
 * Inspired by G-Switch 2 by Vasco Freitas (Serius Games), not affiliated with him.
 * NumWorks / NumPlay EADK Platform Adapter.
 */
#include <eadk.h>
#include <string.h>
#include "../../common/epsilon_app.h"
#include "../../common/epsilon_files.h"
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

/* Python script backup copy ("#>gswitch2.sav:<base64>"):
 * NumWorks' web installer keeps only .py scripts when updating apps,
 * so saves automatically restore from this copy if gswitch2.sav was wiped. */
static const char s_copy_head[] = "# G-Switch 2's saves: keep this file\n";
static const char s_b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

#define GS_SAVE_MAX_BYTES 128u
#define GS_COPY_BUF_BYTES (1u + (sizeof(s_copy_head) - 1u) + 2u + (sizeof(GS_SAVE_NAME) - 1u) + 1u + ((GS_SAVE_MAX_BYTES + 2u) / 3u) * 4u + 2u)

static bool copy_write(const uint8_t *d, uint32_t len) {
    if (len == 0u || len > GS_SAVE_MAX_BYTES) return false;
    uint8_t o[GS_COPY_BUF_BYTES];
    uint8_t *p = o;
    *p++ = 0u; /* Python script status byte (not auto-imported) */
    memcpy(p, s_copy_head, sizeof(s_copy_head) - 1u);
    p += sizeof(s_copy_head) - 1u;
    *p++ = '#';
    *p++ = '>';
    memcpy(p, GS_SAVE_NAME, sizeof(GS_SAVE_NAME) - 1u);
    p += sizeof(GS_SAVE_NAME) - 1u;
    *p++ = ':';
    for (uint32_t i = 0; i < len; i += 3u, p += 4) {
        uint32_t left = len - i;
        uint32_t v = ((uint32_t)d[i] << 16)
                   | (left > 1u ? ((uint32_t)d[i + 1u] << 8) : 0u)
                   | (left > 2u ? (uint32_t)d[i + 2u] : 0u);
        p[0] = (uint8_t)s_b64[(v >> 18) & 63u];
        p[1] = (uint8_t)s_b64[(v >> 12) & 63u];
        p[2] = left > 1u ? (uint8_t)s_b64[(v >> 6) & 63u] : (uint8_t)'=';
        p[3] = left > 2u ? (uint8_t)s_b64[v & 63u] : (uint8_t)'=';
    }
    *p++ = '\n';
    *p++ = '\0';
    return ef_write(GS_COPY_NAME, o, (uint32_t)(p - o));
}

static int b64_value(uint8_t c) {
    for (int i = 0; i < 64; i++) {
        if ((uint8_t)s_b64[i] == c) return i;
    }
    return -1;
}

static bool copy_read(uint8_t *out, size_t max_len, size_t *out_len) {
    uint32_t n = 0u;
    const uint32_t nl = (uint32_t)(sizeof(GS_SAVE_NAME) - 1u);
    const uint8_t *c = ef_read(GS_COPY_NAME, &n);
    if (!c) return false;
    const uint8_t *l = NULL;
    for (uint32_t i = 0; i + nl + 3u <= n && !l; i++) {
        if (c[i] == '#' && c[i + 1u] == '>'
            && memcmp(c + i + 2u, GS_SAVE_NAME, nl) == 0
            && c[i + 2u + nl] == ':') {
            l = c + i + 3u + nl;
        }
    }
    if (!l) return false;
    uint32_t len = 0u;
    while (l + len < c + n && l[len] != '\n' && l[len] != '\r' && l[len] != '\0') {
        len++;
    }
    if (len == 0u || (len & 3u) != 0u) return false;
    size_t o = 0u;
    for (uint32_t i = 0; i < len; i += 4u) {
        int pad = (l[i + 3u] != '=') ? 0 : (l[i + 2u] != '=' ? 1 : 2);
        if (pad && i + 4u != len) return false;
        int v0 = b64_value(l[i]);
        int v1 = b64_value(l[i + 1u]);
        int v2 = (pad >= 2) ? 0 : b64_value(l[i + 2u]);
        int v3 = (pad >= 1) ? 0 : b64_value(l[i + 3u]);
        if (v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0) return false;
        uint32_t w = ((uint32_t)v0 << 18) | ((uint32_t)v1 << 12) | ((uint32_t)v2 << 6) | (uint32_t)v3;
        size_t take = (size_t)(3 - pad);
        if (o + take > max_len) return false;
        if (take >= 1u) out[o++] = (uint8_t)(w >> 16);
        if (take >= 2u) out[o++] = (uint8_t)(w >> 8);
        if (take >= 3u) out[o++] = (uint8_t)w;
    }
    if (out_len) *out_len = o;
    return o > 0u;
}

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

bool gs_plat_save_write(const void *data, size_t len) {
    bool ok = ef_write(GS_SAVE_NAME, data, (uint32_t)len);
    bool cok = copy_write((const uint8_t *)data, (uint32_t)len);
    return ok && cok;
}

bool gs_plat_save_read(void *data, size_t max_len, size_t *out_len) {
    uint32_t rlen = 0u;
    const uint8_t *ptr = ef_read(GS_SAVE_NAME, &rlen);
    if (ptr) {
        if (rlen > max_len) return false;
        memcpy(data, ptr, rlen);
        if (out_len) *out_len = (size_t)rlen;
        return true;
    }
    return copy_read((uint8_t *)data, max_len, out_len);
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
