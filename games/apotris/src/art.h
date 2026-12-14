// Apotris's palettes and skins (main.cpp setPalette, setSkin, setPawnPalette)
#pragma once
#include "gfx.h"
#include "res.h"
#include <stdint.h>

extern const uint16_t nesPalette[10][4];
extern const uint16_t monoPalette[2][4];
extern const uint16_t palette[2][256];
extern const uint16_t arsPalette[2][8][4];
extern const uint16_t fontPalettes[2][2][5];

// the banks the game screen draws with: 0-6 the pieces, 7 gray, 8 the frame (BG), 9 the frame's sprites (OBJ 8)
extern Pal P_BG[16];
extern Pal P_FRAMEOBJ;
extern Pal P_TEXT, P_SUB, P_FADED, P_RED;
extern uint16_t C_BOARD;    // the board's and boxes' fill (0x0c63), blended

struct Settings;
// colours from the settings; classicPal: the NES set's row (level or seed)
void art_palettes(const Settings& s, int classicPal);
// the piece colours, faded toward black by blend/32 (the lock delay), or toward white
void art_piece_pal(Pal& out, int piece, int blend, bool white);
// the skin's tile for a piece, and for the connected skins its connection (the engine's board value >> 4)
const uint8_t* art_block(int skin, int piece, int conn);
bool art_skin_connected(int skin);
bool art_skin_classic(int skin);
// the 6x6 mini block of the skin (hold and queue), or nullptr for the skins drawn scaled
const uint8_t* art_mini(int skin);
// the ghost piece tile (shadow setting 0-7), nullptr: none; blend: drawn as the piece's own block, faded
const uint8_t* art_shadow(int shadow, int skin, int piece, int conn, bool& blend);
// the background gradient (backgroundGradient, backgroundType) into g_grad
void art_gradient(uint32_t grad, int type, bool light);

static inline Pal pal_from(const uint16_t* gba, int first, int n) {
    Pal p = {};
    for (int i = 0; i < n && first + i < 16; i++)
        p.c[first + i] = c565(gba[i]);
    return p;
}
