// Apotris's palettes, skins and gradient (main.cpp setPalette, setLightMode, setSkin, setPawnPalette, setGradient)
#include "art.h"
#include "apo.h"
#include "engine/tetromino.hpp"

Pal P_BG[16];
Pal P_FRAMEOBJ;
Pal P_TEXT, P_SUB, P_FADED, P_RED;
uint16_t C_BOARD;
static int s_colors, s_palette, s_light, s_classic;
// GameInfo::colors, the mono palette's colours
static const uint8_t monoColors[7][3] = {
    {50, 200, 255}, {50, 70, 237}, {249, 146, 2}, {249, 221, 2}, {70, 216, 2}, {170, 50, 250}, {211, 0, 0},
};

static inline uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }

static uint16_t monoColor() {
    if (s_palette < 7) {
        const uint8_t* c = monoColors[s_palette];
        return (uint16_t)((c[0] >> 3) | ((c[1] >> 3) << 5) | ((c[2] >> 3) << 10));
    }
    return monoPalette[s_light][0];
}

// GBA colours (BGR555) of a palette bank before conversion
static uint16_t G[16][16];

static void put(int bank, int idx, const uint16_t* src, int n) {
    for (int i = 0; i < n && idx + i < 16; i++)
        G[bank][idx + i] = src[i];
}
static void fill(int bank, int idx, uint16_t c, int n) {
    for (int i = 0; i < n && idx + i < 16; i++)
        G[bank][idx + i] = c;
}

// tonc's clr_fade: from c toward to by alpha/32
static uint16_t fade(uint16_t c, uint16_t to, int alpha) {
    int out = 0;
    for (int sh = 0; sh < 15; sh += 5) {
        int a = (c >> sh) & 31, b = (to >> sh) & 31;
        out |= ((a + ((b - a) * alpha >> 5)) & 31) << sh;
    }
    return (uint16_t)out;
}
// tonc's clr_adj_brightness (bright: 8.8 fixed, added to each channel)
static uint16_t brighten(uint16_t c, int bright) {
    int out = 0;
    int add = (bright * 31) >> 8;
    for (int sh = 0; sh < 15; sh += 5) {
        int a = ((c >> sh) & 31) + add;
        if (a > 31)
            a = 31;
        if (a < 0)
            a = 0;
        out |= a << sh;
    }
    return (uint16_t)out;
}

void art_palettes(const Settings& st, int classicPal) {
    s_colors = st.colors;
    s_palette = st.palette;
    s_light = st.lightMode;
    s_classic = classicPal;
    for (int b = 0; b < 16; b++)
        for (int i = 0; i < 16; i++)
            G[b][i] = 0;
    const int n = s_colors < 2 ? s_colors : 0;
    for (int i = 0; i < 16; i++) {
        if (i < 8 && s_colors < 2)
            put(i, 0, &palette[n][i * 16], 8);
        else if (i < 8)
            put(i, 4, &palette[n][i * 16 + 4], 4);
        else if (i > 9)
            put(i, 0, &palette[n][i * 16], 16);
    }
    const int color = s_palette + 2 * (s_palette > 6);
    if (s_colors == 2) {
        const uint8_t* cp = res(R_CLASSIC_PAL);
        for (int i = 0; i < 9; i++)
            for (int k = 0; k < 4; k++)
                G[i][k] = rd16(cp + 2 * k);
    } else if (s_colors == 3) {
        put(8, 0, &palette[n][color * 16], 16);
        for (int i = 0; i < 8; i++)
            put(i, 1, nesPalette[classicPal], 4);
    } else if (s_colors == 4) {
        put(8, 0, &palette[0][color * 16], 16);
        uint16_t c = monoColor();
        for (int i = 0; i < 9; i++)
            fill(i, 1, c, 4);
    } else if (s_colors == 5 || s_colors == 6) {
        int k = s_colors - 5;
        for (int i = 0; i < 8; i++)
            put(i, 1, arsPalette[k][i], 4);
        put(8, 0, &palette[k][color * 16], 16);
    } else {
        put(8, 0, &palette[n][color * 16], 16);
    }

    // setLightMode
    uint16_t frameObj6;
    if (s_light) {
        G[0][0] = 0x5ad6;
        G[8][4] = 0x0421;
        G[8][5] = 0x001f;
        G[0][8] = 0x5ad6;
        frameObj6 = 0x6739;
    } else {
        G[0][0] = 0;
        G[8][4] = 0x7fff;
        G[8][5] = 0x001f;
        G[0][8] = 0x0c63;
        frameObj6 = 0x0c63;
    }
    put(15, 0, fontPalettes[s_light][1], 5);
    put(14, 0, fontPalettes[s_light][0], 5);
    G[15][5] = 0x14b9; // RGB15(25, 5, 5)

    for (int b = 0; b < 16; b++) {
        P_BG[b].c[0] = 0;
        for (int i = 1; i < 16; i++)
            P_BG[b].c[i] = c565(G[b][i]);
    }
    P_FRAMEOBJ = P_BG[8];
    P_FRAMEOBJ.c[6] = c565(frameObj6);
    P_TEXT = P_BG[15];
    P_SUB = P_BG[14];
    // the faded text (bank 13)
    P_FADED.c[0] = 0;
    for (int i = 1; i < 5; i++) {
        uint16_t c = fontPalettes[s_light][0][i];
        P_FADED.c[i] = c565(s_light ? brighten(c, 64) : fade(c, 0, 15));
    }
    P_RED = P_TEXT;
    P_RED.c[2] = c565(0x14b9);
    C_BOARD = c565(G[0][8]);
}

void art_piece_pal(Pal& out, int n, int blend, bool flip) {
    uint16_t src[16] = {};
    int first = 0, count = 5;
    if (s_colors == 2) {
        const uint8_t* cp = res(R_CLASSIC_PAL);
        for (int k = 0; k < 5; k++)
            src[k] = rd16(cp + 2 * k);
    } else if (s_colors == 3) {
        first = 1;
        count = 4;
        for (int k = 0; k < 4; k++)
            src[1 + k] = nesPalette[s_classic][k];
    } else if (s_colors == 4) {
        first = 1;
        count = 4;
        for (int k = 0; k < 4; k++)
            src[1 + k] = monoColor();
    } else if (s_colors == 5 || s_colors == 6) {
        first = 1;
        count = 4;
        for (int k = 0; k < 4; k++)
            src[1 + k] = arsPalette[s_colors - 5][n][k];
    } else {
        for (int k = 0; k < 5; k++)
            src[k] = palette[s_colors >= 0 ? s_colors : 0][n * 16 + k];
    }
    // the bank keeps its other colours (index 5 on: the piece's own bank)
    uint16_t g[16];
    for (int i = 0; i < 16; i++)
        g[i] = G[n & 7][i];
    for (int k = first; k < first + count; k++) {
        if (s_light != (int)flip)
            g[k] = fade(src[k], 0, blend);
        else
            g[k] = brighten(src[k], blend);
    }
    out.c[0] = 0;
    for (int i = 1; i < 16; i++)
        out.c[i] = c565(g[i]);
}

static const int connectedSprite[4] = {R_SPRITE38, R_SPRITE39, R_SPRITE40, R_SPRITE53};

bool art_skin_connected(int skin) { return skin >= 11 && skin <= 14; }
bool art_skin_classic(int skin) { return skin == 7 || skin == 8; }

const uint8_t* art_block(int skin, int piece, int conn) {
    switch (skin) {
    case 0: return res(R_SPRITE1);
    case 1: return res(R_SPRITE7);
    case 2: return res(R_SPRITE9);
    case 3: return res(R_SPRITE14);
    case 4: return res(R_SPRITE18);
    case 5: return res(R_SPRITE19);
    case 6: return res(R_SPRITE21);
    case 7: return res(R_CLASSIC1 + (piece & 7));
    case 8: return res(R_CLASSIC9 + (piece & 7));
    case 9: return res(R_SPRITE27);
    case 10: return res(R_SPRITE28);
    case 11: case 12: case 13: case 14:
        return res(connectedSprite[skin - 11]) + GameInfo::connectedConversion[conn % 24] * 32;
    case 1001: return res(R_SPRITE55);
    case 1002: return res(R_SPRITE56);
    }
    return res(R_SPRITE1);
}

const uint8_t* art_mini(int skin) {
    if (skin < 7)
        return res(R_SMALL1 + skin);
    if (skin == 9 || skin == 10)
        return res(R_SMALL1 + skin - 2);
    if (skin == 1001 || skin == 1002)
        return res(R_SMALL10 + skin - 1001);
    return nullptr;
}

const uint8_t* art_shadow(int shadow, int skin, int piece, int conn, bool& blend) {
    blend = false;
    switch (shadow) {
    case 0: return res(R_SPRITE2);
    case 1: return res(R_SPRITE15);
    case 2: return res(R_SPRITE16);
    case 3:
    case 7:
        blend = true;
        return art_block(skin, piece, conn);
    case 4: return nullptr;
    case 5: return res(R_SPRITE51) + GameInfo::connectedConversion[conn % 24] * 32;
    case 6: return res(R_SPRITE60) + GameInfo::connectedConversion[conn % 24] * 32;
    }
    return res(R_SPRITE2);
}

void art_gradient(uint32_t grad, int type, bool light) {
    const uint16_t c1 = grad & 0xffff, c2 = (grad >> 16) & 0xffff;
    for (int i = 0; i < 160; i++) {
        uint16_t c;
        if (light && grad == 0)
            c = 0x5ad6;
        else if (type == 0)
            c = fade(0, c1, ((159 - i) / 20) * 2 + 16);
        else
            c = fade(c2, c1, ((159 - i) / 10) * 2);
        g_grad[i] = c565(c);
    }
}
