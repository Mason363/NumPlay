// Drawing in Apotris's 240x160 coordinates at 1.5x, into a strip of screen rows.
#include "gfx.h"
#include "res.h"

const uint8_t G_P[9] = {0, 1, 3, 4, 6, 8, 9, 11, 12};
static const uint8_t M12[12] = {0, 1, 1, 2, 3, 3, 4, 4, 5, 6, 6, 7};

static uint16_t* S;
static int SY0, SH0;
uint16_t g_grad[160];

// the GBA pixel each screen column and row shows
static uint8_t INVX[SCREEN_W], INVY[SCREEN_H];
static bool inv_ready;

static void inv_init() {
    for (int c = 0; c < SCREEN_W; c++)
        INVX[c] = (uint8_t)(8 * ((c + 20) / 12) + M12[(c + 20) % 12]);
    for (int r = 0; r < SCREEN_H; r++)
        INVY[r] = (uint8_t)(8 * (r / 12) + M12[r % 12]);
    inv_ready = true;
}

void g_strip(uint16_t* px, int y0, int h) {
    if (!inv_ready)
        inv_init();
    S = px;
    SY0 = y0;
    SH0 = h;
}
int g_strip_y0() { return SY0; }
int g_strip_h() { return SH0; }

static inline uint16_t blend(uint16_t top, uint16_t bot) {
    unsigned r = (top >> 11) + (((bot >> 11) * 5) >> 4);
    unsigned g = ((top >> 5) & 63) + ((((bot >> 5) & 63) * 5) >> 4);
    unsigned b = (top & 31) + (((bot & 31) * 5) >> 4);
    if (r > 31)
        r = 31;
    if (g > 63)
        g = 63;
    if (b > 31)
        b = 31;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline uint16_t darken(uint16_t c, int keep) {
    unsigned r = ((c >> 11) * keep) >> 4, g = (((c >> 5) & 63) * keep) >> 4, b = ((c & 31) * keep) >> 4;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

// the screen rectangle a GBA rectangle covers, cut to the strip; false if none
static inline bool span(int gx, int gy, int gw, int gh, int& x0, int& x1, int& y0, int& y1) {
    y0 = SY(gy);
    y1 = SY(gy + gh);
    if (y0 < SY0)
        y0 = SY0;
    if (y1 > SY0 + SH0)
        y1 = SY0 + SH0;
    if (y0 >= y1)
        return false;
    x0 = SX(gx);
    x1 = SX(gx + gw);
    if (x0 < 0)
        x0 = 0;
    if (x1 > SCREEN_W)
        x1 = SCREEN_W;
    return x0 < x1;
}

void s_fill(int x, int y, int w, int h, uint16_t c) {
    int y0 = y < SY0 ? SY0 : y, y1 = y + h > SY0 + SH0 ? SY0 + SH0 : y + h;
    int x0 = x < 0 ? 0 : x, x1 = x + w > SCREEN_W ? SCREEN_W : x + w;
    for (int r = y0; r < y1; r++) {
        uint16_t* p = S + (r - SY0) * SCREEN_W;
        for (int i = x0; i < x1; i++)
            p[i] = c;
    }
}

void g_fill(int gx, int gy, int gw, int gh, uint16_t c) {
    int x0, x1, y0, y1;
    if (!span(gx, gy, gw, gh, x0, x1, y0, y1))
        return;
    for (int r = y0; r < y1; r++) {
        uint16_t* p = S + (r - SY0) * SCREEN_W;
        for (int i = x0; i < x1; i++)
            p[i] = c;
    }
}

void g_fill_blend(int gx, int gy, int gw, int gh, uint16_t c) {
    int x0, x1, y0, y1;
    if (!span(gx, gy, gw, gh, x0, x1, y0, y1))
        return;
    for (int r = y0; r < y1; r++) {
        uint16_t* p = S + (r - SY0) * SCREEN_W;
        for (int i = x0; i < x1; i++)
            p[i] = blend(c, p[i]);
    }
}

void g_darken(int gx, int gy, int gw, int gh, int keep16) {
    int x0, x1, y0, y1;
    if (!span(gx, gy, gw, gh, x0, x1, y0, y1))
        return;
    for (int r = y0; r < y1; r++) {
        uint16_t* p = S + (r - SY0) * SCREEN_W;
        for (int i = x0; i < x1; i++)
            p[i] = darken(p[i], keep16);
    }
}

void g_pixel(int gx, int gy, uint16_t c) { g_fill(gx, gy, 1, 1, c); }

void g_tiles(int gx, int gy, const uint8_t* tiles, int tw, int th, const Pal& pal, int flags) {
    const int W = tw * 8, H = th * 8;
    int x0, x1, y0, y1;
    if (!span(gx, gy, W, H, x0, x1, y0, y1))
        return;
    for (int r = y0; r < y1; r++) {
        int ly = INVY[r] - gy;
        if (flags & T_VF)
            ly = H - 1 - ly;
        const uint8_t* row = tiles + (ly >> 3) * tw * 32 + (ly & 7) * 4;
        uint16_t* p = S + (r - SY0) * SCREEN_W;
        for (int c = x0; c < x1; c++) {
            int lx = INVX[c] - gx;
            if (flags & T_HF)
                lx = W - 1 - lx;
            uint8_t b = row[(lx >> 3) * 32 + ((lx & 7) >> 1)];
            int n = (lx & 1) ? b >> 4 : b & 15;
            if (!n)
                continue;
            if (flags & T_SHADOW)
                p[c] = darken(p[c], 8);
            else if (flags & T_BLEND)
                p[c] = blend(pal.c[n], p[c]);
            else
                p[c] = pal.c[n];
        }
    }
}

void g_tile_part(int gx, int gy, const uint8_t* tile, int w, int h, const Pal& pal, int flags) {
    int x0, x1, y0, y1;
    if (!span(gx, gy, w, h, x0, x1, y0, y1))
        return;
    for (int r = y0; r < y1; r++) {
        int ly = INVY[r] - gy;
        if (flags & T_VF)
            ly = h - 1 - ly;
        const uint8_t* row = tile + ly * 4;
        uint16_t* p = S + (r - SY0) * SCREEN_W;
        for (int c = x0; c < x1; c++) {
            int lx = INVX[c] - gx;
            if (flags & T_HF)
                lx = w - 1 - lx;
            uint8_t b = row[lx >> 1];
            int n = (lx & 1) ? b >> 4 : b & 15;
            if (!n)
                continue;
            p[c] = (flags & T_BLEND) ? blend(pal.c[n], p[c]) : pal.c[n];
        }
    }
}

static const int16_t SIN_Q[65] = {
    0,    101,  201,  301,  401,  501,  601,  700,  799,  897,  995,  1092, 1189, 1285, 1380, 1474, 1567,
    1660, 1751, 1842, 1931, 2019, 2106, 2191, 2276, 2359, 2440, 2520, 2598, 2675, 2751, 2824, 2896, 2967,
    3035, 3102, 3166, 3229, 3290, 3349, 3406, 3461, 3513, 3564, 3612, 3659, 3703, 3745, 3784, 3822, 3857,
    3889, 3920, 3948, 3973, 3996, 4017, 4036, 4052, 4065, 4076, 4085, 4091, 4095, 4096};

int isin(int a) {
    int i = (a >> 8) & 255;
    int q = i >> 6, k = i & 63;
    switch (q) {
    case 0: return SIN_Q[k];
    case 1: return SIN_Q[64 - k];
    case 2: return -SIN_Q[k];
    default: return -SIN_Q[64 - k];
    }
}

void g_affine(int gx, int gy, const uint8_t* tiles, int tw, int w, int h, const Pal& pal, int flags, int pa, int pb,
              int pc, int pd, bool dbl) {
    const int bw = dbl ? 2 * w : w, bh = dbl ? 2 * h : h;
    int x0, x1, y0, y1;
    if (!span(gx, gy, bw, bh, x0, x1, y0, y1))
        return;
    // centres in half pixels, as the GBA takes them
    const int cx = 2 * gx + bw, cy = 2 * gy + bh;
    for (int r = y0; r < y1; r++) {
        const int dy = 2 * INVY[r] + 1 - cy;
        uint16_t* p = S + (r - SY0) * SCREEN_W;
        for (int c = x0; c < x1; c++) {
            const int dx = 2 * INVX[c] + 1 - cx;
            int tx = ((pa * dx + pb * dy) >> 9) + (w >> 1);
            int ty = ((pc * dx + pd * dy) >> 9) + (h >> 1);
            if ((unsigned)tx >= (unsigned)w || (unsigned)ty >= (unsigned)h)
                continue;
            uint8_t b = tiles[((ty >> 3) * tw + (tx >> 3)) * 32 + (ty & 7) * 4 + ((tx & 7) >> 1)];
            int n = (tx & 1) ? b >> 4 : b & 15;
            if (!n)
                continue;
            p[c] = (flags & T_BLEND) ? blend(pal.c[n], p[c]) : pal.c[n];
        }
    }
}

void g_whiten(int n) {
    if (n <= 0)
        return;
    if (n > 32)
        n = 32;
    for (int i = 0; i < SCREEN_W * SH0; i++) {
        uint16_t c = S[i];
        unsigned r = c >> 11, g = (c >> 5) & 63, b = c & 31;
        r += ((31 - r) * n) >> 5;
        g += ((63 - g) * n) >> 5;
        b += ((31 - b) * n) >> 5;
        S[i] = (uint16_t)((r << 11) | (g << 5) | b);
    }
}

void g_backdrop() {
    for (int r = SY0; r < SY0 + SH0; r++) {
        uint16_t c = g_grad[INVY[r]];
        uint16_t* p = S + (r - SY0) * SCREEN_W;
        for (int i = 0; i < SCREEN_W; i++)
            p[i] = c;
    }
}

// ---- text ----

static const uint8_t fontWidths[97][2] = {
    {1, 1}, {2, 4}, {1, 5}, {0, 7}, {0, 7}, {0, 8}, {0, 8}, {1, 3}, {1, 5}, {2, 5}, {0, 7}, {0, 7}, {2, 3},
    {0, 7}, {2, 3}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 8},
    {2, 3}, {1, 3}, {0, 5}, {0, 7}, {2, 5}, {0, 7}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 7}, {0, 7},
    {0, 8}, {0, 8}, {1, 6}, {1, 6}, {0, 8}, {0, 7}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 8},
    {1, 7}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 8}, {0, 7}, {1, 5}, {0, 8}, {2, 5}, {0, 8}, {0, 8}, {3, 4},
    {1, 7}, {1, 6}, {1, 6}, {1, 6}, {1, 6}, {1, 6}, {1, 6}, {1, 6}, {2, 4}, {1, 5}, {1, 6}, {1, 5}, {0, 8},
    {1, 6}, {1, 6}, {1, 6}, {1, 6}, {1, 6}, {1, 6}, {1, 6}, {1, 6}, {1, 6}, {0, 8}, {1, 6}, {1, 6}, {1, 6},
    {1, 5}, {2, 3}, {2, 5}, {0, 7}, {0, 8}, {0, 8},
};

static const uint16_t font3x5[96] = {
    0x0000, 0x4904, 0xb400, 0xbefa, 0x7bbc, 0xa54a, 0x555c, 0x4800, 0x2922, 0x4494, 0x1550, 0xba0,
    0x0028, 0x0380, 0x0004, 0x2548, 0x76dc, 0x592e, 0xc5ce, 0xc51c, 0x92f2, 0xf39c, 0x73dc, 0xe548,
    0x77dc, 0x779c, 0x0820, 0x0828, 0x2a22, 0x1c70, 0x88a8, 0xe504, 0x56c6, 0x77da, 0x775c, 0x7246,
    0xd6dc, 0x73ce, 0x73c8, 0x72d6, 0xb7da, 0xe92e, 0x64d4, 0xb75a, 0x924e, 0xbeda, 0xd6da, 0x56d4,
    0xd7c8, 0x76f6, 0x775a, 0x711c, 0xe924, 0xb6d6, 0xb6d4, 0xb6fa, 0xb55a, 0xb524, 0xe54e, 0x6926,
    0x9112, 0x6496, 0x5400, 0x000e, 0x4400, 0x0ed6, 0x9adc, 0x0e46, 0x2ed6, 0x0ee6, 0x5668, 0x559d,
    0x935a, 0x4122, 0x4129, 0x975a, 0x4922, 0x17da, 0x1ada, 0x0ad4, 0xd6e9, 0x76b3, 0x1748, 0x0f1c,
    0x9a46, 0x16d6, 0x16dc, 0x16fa, 0x155a, 0xb595, 0x1cae, 0x6b26, 0x4924, 0xc9ac, 0x5400, 0x56f0,
};

static inline int glyph(char ch) {
    int c = (unsigned char)ch - 32;
    return c < 0 || c > 94 ? 0 : c;
}

void t_mono(int gx, int gy, const char* s, const Pal& pal) {
    const uint8_t* font = res(R_FONT1);
    for (; *s; s++, gx += 8) {
        int c = glyph(*s);
        if (c)
            g_tile(gx, gy, font + (c - 1) * 32, pal, 0);
    }
}

int t_width(const char* s) {
    int w = 0;
    for (; *s; s++) {
        int c = glyph(*s);
        w += c ? fontWidths[c][1] + 1 : 6;
    }
    return w;
}

void t_var(int gx, int gy, const char* s, const Pal& pal) {
    const uint8_t* font = res(R_FONT1);
    int y0, y1, x0, x1;
    if (!span(gx, gy, t_width(s), 8, x0, x1, y0, y1))
        return;
    for (; *s; s++) {
        int c = glyph(*s);
        if (!c) {
            gx += 6;
            continue;
        }
        const int start = fontWidths[c][0], w = fontWidths[c][1];
        const uint8_t* t = font + (c - 1) * 32;
        if (span(gx, gy, w, 8, x0, x1, y0, y1)) {
            for (int r = y0; r < y1; r++) {
                const uint8_t* row = t + (INVY[r] - gy) * 4;
                uint16_t* p = S + (r - SY0) * SCREEN_W;
                for (int cc = x0; cc < x1; cc++) {
                    int lx = INVX[cc] - gx + start;
                    uint8_t b = row[lx >> 1];
                    int n = (lx & 1) ? b >> 4 : b & 15;
                    if (n)
                        p[cc] = pal.c[n];
                }
            }
        }
        gx += w + 1;
    }
}

int t_small_width(const char* s) {
    int w = 0;
    for (; *s; s++)
        w += 8;
    return w;
}

void t_small(int x, int y, const char* s, uint16_t c, uint16_t shadow) {
    for (; *s; s++, x += 8) {
        if (*s == ' ')
            continue;
        uint16_t ch = font3x5[glyph(*s)];
        int drop = ch & 1;
        int k = 0;
        for (int j = 0; j < 5; j++)
            for (int i = 0; i < 3; i++, k++)
                if ((ch >> (15 - k)) & 1)
                    s_fill(x + i * 2, y + (j + drop) * 2, 2, 2, j > 2 ? shadow : c);
    }
}
