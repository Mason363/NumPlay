// Drawing in Apotris's own 240x160 coordinates, shown 1.5x on the 320x240 screen, one strip of rows at a time.
#pragma once
#include <stdint.h>

enum { SCREEN_W = 320, SCREEN_H = 240, STRIP_H = 24 };

// a GBA x or y to the screen: each 8 pixels become 12, the cell's first and last pixel one screen pixel wide
extern const uint8_t G_P[9];
static inline int SX(int gx) { return 12 * (gx >> 3) + G_P[gx & 7] - 20; }
static inline int SY(int gy) { return 12 * (gy >> 3) + G_P[gy & 7]; }

// GBA BGR555 to RGB565
static inline uint16_t c565(uint16_t c) {
    unsigned r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
    return (uint16_t)((r << 11) | (g << 6) | (g >> 4) | b);
}

struct Pal {
    uint16_t c[16]; // RGB565, index 0 transparent
};

enum {
    T_HF = 1,     // mirrored
    T_VF = 2,     // upside down
    T_BLEND = 4,  // GBA alpha blend: the colour plus 5/16 of what is under it
    T_SHADOW = 8, // only darken what is under it (pause)
};

void g_strip(uint16_t* px, int y0, int h);
int g_strip_y0();
int g_strip_h();
// in GBA coordinates
void g_fill(int gx, int gy, int gw, int gh, uint16_t c);
void g_fill_blend(int gx, int gy, int gw, int gh, uint16_t c);
void g_darken(int gx, int gy, int gw, int gh, int keep16);
// a 4bpp GBA tile (32 bytes), any size multiple of 8 laid out as GBA sprite tiles (tw x th tiles, row by row)
void g_tiles(int gx, int gy, const uint8_t* tiles, int tw, int th, const Pal& pal, int flags);
static inline void g_tile(int gx, int gy, const uint8_t* tile, const Pal& pal, int flags) {
    g_tiles(gx, gy, tile, 1, 1, pal, flags);
}
// only the top-left w x h pixels of a tile (mini pieces: 6 x 6)
void g_tile_part(int gx, int gy, const uint8_t* tile, int w, int h, const Pal& pal, int flags);
// a GBA affine sprite: w x h pixels of tiles (tw tiles a row), its box at (gx, gy), doubled if dbl;
// pa..pd: the screen-to-texture matrix in 8.8, as the GBA takes it
void g_affine(int gx, int gy, const uint8_t* tiles, int tw, int w, int h, const Pal& pal, int flags, int pa, int pb,
              int pc, int pd, bool dbl);
// sine and cosine of a GBA angle (0x10000 a turn), 4.12 fixed
int isin(int a);
static inline int icos(int a) { return isin(a + 0x4000); }
// what tonc's obj_aff_rotscale gives
static inline void rotscale(int sx, int sy, int a, int& pa, int& pb, int& pc, int& pd) {
    int ss = isin(a), cc = icos(a);
    pa = cc * sx >> 12;
    pb = -ss * sx >> 12;
    pc = ss * sy >> 12;
    pd = cc * sy >> 12;
}
// the strip, toward white by n/32 (the zone's flash)
void g_whiten(int n);
// one GBA pixel
void g_pixel(int gx, int gy, uint16_t c);
// in screen coordinates
void s_fill(int x, int y, int w, int h, uint16_t c);
// the background gradient: one colour per GBA row
extern uint16_t g_grad[160];
void g_backdrop();

// text in Apotris's font: monospaced in 8-pixel cells (aprint), or its variable widths (WordSprite)
void t_mono(int gx, int gy, const char* s, const Pal& pal);
int t_width(const char* s);
void t_var(int gx, int gy, const char* s, const Pal& pal);
static inline void t_right(int gx, int gy, const char* s, const Pal& pal) { t_var(gx - t_width(s), gy, s, pal); }
// the 3x5 font, at 2 screen pixels a dot
void t_small(int x, int y, const char* s, uint16_t c, uint16_t shadow);
int t_small_width(const char* s);
