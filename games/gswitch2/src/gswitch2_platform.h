/* G-Switch 2 — Bare-metal Platform Interface (NumWorks eadk / SDL2 / Test) */
#ifndef GSWITCH2_PLATFORM_H
#define GSWITCH2_PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GS_SCREEN_W 320
#define GS_SCREEN_H 240

/* Exact NumWorks eadk_key_t bit positions (0..52) */
typedef enum {
    GS_KEY_LEFT        = 0,
    GS_KEY_UP          = 1,
    GS_KEY_DOWN        = 2,
    GS_KEY_RIGHT       = 3,
    GS_KEY_OK          = 4,
    GS_KEY_BACK        = 5,
    GS_KEY_HOME        = 6,
    GS_KEY_ON_OFF      = 8,
    GS_KEY_SHIFT       = 12,
    GS_KEY_ALPHA       = 13,
    GS_KEY_XNT         = 14,
    GS_KEY_VAR         = 15,
    GS_KEY_TOOLBOX     = 16,
    GS_KEY_BACKSPACE   = 17,
    GS_KEY_EXP         = 18,
    GS_KEY_LN          = 19,
    GS_KEY_LOG         = 20,
    GS_KEY_IMAGINARY   = 21,
    GS_KEY_COMMA       = 22,
    GS_KEY_POWER       = 23,
    GS_KEY_SINE        = 24,
    GS_KEY_COSINE      = 25,
    GS_KEY_TANGENT     = 26,
    GS_KEY_PI          = 27,
    GS_KEY_SQRT        = 28,
    GS_KEY_SQUARE      = 29,
    GS_KEY_SEVEN       = 30,
    GS_KEY_EIGHT       = 31,
    GS_KEY_NINE        = 32,
    GS_KEY_LPAREN      = 33,
    GS_KEY_RPAREN      = 34,
    GS_KEY_FOUR        = 36,
    GS_KEY_FIVE        = 37,
    GS_KEY_SIX         = 38,
    GS_KEY_MULT        = 39,
    GS_KEY_DIV         = 40,
    GS_KEY_ONE         = 42,
    GS_KEY_TWO         = 43,
    GS_KEY_THREE       = 44,
    GS_KEY_PLUS        = 45,
    GS_KEY_MINUS       = 46,
    GS_KEY_ZERO        = 48,
    GS_KEY_DOT         = 49,
    GS_KEY_EE          = 50,
    GS_KEY_ANS         = 51,
    GS_KEY_EXE         = 52
} GsKey;

static inline uint64_t gs_key_bit(GsKey k) {
    return (uint64_t)1u << (uint8_t)k;
}

static inline bool gs_key_down(uint64_t mask, GsKey k) {
    return ((mask >> (uint8_t)k) & 1u) != 0u;
}

/* Platform-supplied callbacks (implemented by platform/numworks/ or platform/sdl2/) */
void     gs_plat_push_rect(int x, int y, int w, int h, const uint16_t *rgb565_pixels);
void     gs_plat_fill_rect(int x, int y, int w, int h, uint16_t rgb565_color);
uint64_t gs_plat_keys(void);
uint32_t gs_plat_millis(void);
void     gs_plat_sleep_ms(uint32_t ms);
uint32_t gs_plat_random_seed(void);
bool     gs_plat_save_write(const void *data, size_t len);
bool     gs_plat_save_read(void *data, size_t max_len, size_t *out_len);

/* Human-readable short key label for NumWorks keycap badges */
const char *gs_key_label(uint8_t eadk_key);

#endif /* GSWITCH2_PLATFORM_H */
