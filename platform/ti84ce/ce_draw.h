/* The TI-84 Plus CE's pixel mixing, in the eZ80's own instructions (a C loop costs a few hundred cycles a pixel
 * there): for launcher/src/gfx.c's drawing (gfx_ce.c) and the games' own on the CE.
 *
 *   CE_MIX_ASM     the body of a naked color_t f(color_t a, color_t b, unsigned t): (a (32 - t) + b t) / 32 for each
 *                  of red, green and blue, t 0..32 (the NumWorks's 32-bit mixing, the same results)
 *   CE_BLEND_ASM   the body of a naked void f(color_t *p, unsigned n, const uint8_t *tables): n pixels (1..255, 0 for
 *                  256) at p mixed with one colour, through tables ce_tables made (several times faster)
 *   ce_tables(m, c, t)   those tables at m (CE_TABLES bytes, 256-aligned) for colour c and level t
 *   CE_RECT_ASM    the body of a naked void f(color_t *p, unsigned w, unsigned h, color_t c, unsigned pitch): h rows
 *                  (1..255) of w pixels (2..320) of c, pitch pixels apart
 *   CE_PATTERN_ASM the body of a naked void f(color_t *p, unsigned w, unsigned h, const color_t *pat, unsigned s):
 *                  h rows (1..255) of w pixels (4..320), a screen's width apart, row j the 4 colours at pat + 4 j over
 *                  and over from colour s (0..3) on
 *   CE_LUT_ASM     the body of a naked void f(color_t *o, const uint8_t *r, unsigned n, const color_t *pal): n pixels
 *                  (1..255), o[i] = pal[r[i]], r's values 0..7, the 8 colours of pal within a 256-byte page
 *   CE_BITS_ASM    the body of a naked void f(color_t *p, unsigned b, color_t c): p[i] = c for each bit i of b's 16 */
#ifndef NP_CE_DRAW_H
#define NP_CE_DRAW_H
#include <stdint.h>
#include <string.h>

#define CE_MIX_ASM \
  "ld iy, 0\n" \
  "add iy, sp\n" \
  "ld d, (iy + 9)\n" \
  "ld a, 32\n" \
  "sub a, d\n" \
  "ld e, a\n" \
  "ld a, (iy + 4)\n" \
  "rrca\n" \
  "rrca\n" \
  "rrca\n" \
  "and a, 31\n" \
  "ld b, a\n" \
  "ld c, e\n" \
  "mlt bc\n" \
  "ld a, (iy + 7)\n" \
  "rrca\n" \
  "rrca\n" \
  "rrca\n" \
  "and a, 31\n" \
  "ld h, a\n" \
  "ld l, d\n" \
  "mlt hl\n" \
  "add hl, bc\n" \
  "add hl, hl\n" \
  "add hl, hl\n" \
  "add hl, hl\n"         /* h = the sum / 32 */ \
  "ld a, h\n" \
  "rlca\n" \
  "rlca\n" \
  "rlca\n" \
  "push af\n"            /* red << 3 */ \
  "ld a, (iy + 3)\n"     /* green: 3 bits of each byte */ \
  "rlca\n" \
  "rlca\n" \
  "rlca\n" \
  "and a, 7\n" \
  "ld b, a\n" \
  "ld a, (iy + 4)\n" \
  "and a, 7\n" \
  "rlca\n" \
  "rlca\n" \
  "rlca\n" \
  "or a, b\n" \
  "ld b, a\n" \
  "ld c, e\n" \
  "mlt bc\n" \
  "ld a, (iy + 6)\n" \
  "rlca\n" \
  "rlca\n" \
  "rlca\n" \
  "and a, 7\n" \
  "ld h, a\n" \
  "ld a, (iy + 7)\n" \
  "and a, 7\n" \
  "rlca\n" \
  "rlca\n" \
  "rlca\n" \
  "or a, h\n" \
  "ld h, a\n" \
  "ld l, d\n" \
  "mlt hl\n" \
  "add hl, bc\n" \
  "add hl, hl\n" \
  "add hl, hl\n" \
  "add hl, hl\n"         /* h = green */ \
  "ld a, h\n" \
  "rrca\n" \
  "rrca\n" \
  "rrca\n"               /* bits 0-2: green >> 3, bits 5-7: green & 7 */ \
  "ld c, a\n" \
  "and a, 7\n" \
  "ld b, a\n" \
  "pop af\n" \
  "or a, b\n" \
  "ld b, a\n"            /* b: the high byte */ \
  "ld a, c\n" \
  "and a, 224\n" \
  "ld c, a\n"            /* c: green's part of the low byte */ \
  "push bc\n" \
  "ld a, (iy + 3)\n"     /* blue: the low byte's 5 bits */ \
  "and a, 31\n" \
  "ld b, a\n" \
  "ld c, e\n" \
  "mlt bc\n" \
  "ld a, (iy + 6)\n" \
  "and a, 31\n" \
  "ld h, a\n" \
  "ld l, d\n" \
  "mlt hl\n" \
  "add hl, bc\n" \
  "add hl, hl\n" \
  "add hl, hl\n" \
  "add hl, hl\n" \
  "pop bc\n" \
  "ld a, h\n" \
  "or a, c\n" \
  "ld l, a\n" \
  "ld h, b\n" \
  "ret\n"

/* five pages: the red of a high byte, the blue of a low byte, the green from each byte (the same for every
 * colour), then the green mixed (its high byte's part, and at +64 its low byte's) */
enum { CE_T_R = 0, CE_T_B = 256, CE_T_GHI = 512, CE_T_GLO = 768, CE_T_GH = 1024, CE_T_GL = 1088, CE_TABLES = 1280 };

#define CE_BLEND_ASM \
  "ld iy, 0\n" \
  "add iy, sp\n" \
  "push ix\n" \
  "ld ix, (iy + 3)\n" \
  "ld b, (iy + 6)\n" \
  "ld hl, (iy + 9)\n" \
  "1:\n" \
  "ld e, (ix + 0)\n"     /* e: the low byte, d: the high byte */ \
  "ld d, (ix + 1)\n" \
  "inc h\n" \
  "inc h\n" \
  "ld l, d\n" \
  "ld a, (hl)\n" \
  "inc h\n" \
  "ld l, e\n" \
  "or a, (hl)\n"         /* the pixel's green */ \
  "inc h\n" \
  "ld l, a\n" \
  "ld c, (hl)\n" \
  "set 6, l\n" \
  "ld a, (hl)\n" \
  "dec h\n" \
  "dec h\n" \
  "dec h\n" \
  "ld l, e\n" \
  "or a, (hl)\n" \
  "ld (ix + 0), a\n" \
  "dec h\n" \
  "ld l, d\n" \
  "ld a, (hl)\n" \
  "or a, c\n" \
  "ld (ix + 1), a\n" \
  "lea ix, ix + 2\n" \
  "djnz 1b\n" \
  "pop ix\n" \
  "ret\n"

#define CE_RECT_ASM \
  "ld iy, 0\n" \
  "add iy, sp\n" \
  "push ix\n" \
  "ld ix, (iy + 6)\n" \
  "dec ix\n" \
  "add ix, ix\n"          /* the bytes after a row's first pixel */ \
  "ld hl, (iy + 15)\n" \
  "add hl, hl\n" \
  "ld (iy + 15), hl\n"     /* (the pitch in bytes) */ \
  "ld a, (iy + 9)\n" \
  "ld de, (iy + 3)\n" \
  "1:\n" \
  "ld hl, (iy + 12)\n" \
  "ex de, hl\n" \
  "push hl\n" \
  "ld (hl), e\n" \
  "inc hl\n" \
  "ld (hl), d\n" \
  "inc hl\n" \
  "ex de, hl\n" \
  "pop hl\n" \
  "push hl\n" \
  "lea bc, ix + 0\n" \
  "ldir\n"                /* (the first pixel, copied along) */ \
  "pop hl\n" \
  "ld de, (iy + 15)\n" \
  "add hl, de\n" \
  "ex de, hl\n" \
  "dec a\n" \
  "jr nz, 1b\n" \
  "pop ix\n" \
  "ret\n"

#define CE_PATTERN_ASM \
  "ld iy, 0\n" \
  "add iy, sp\n" \
  "push ix\n" \
  "ld hl, -16\n" \
  "add hl, sp\n" \
  "ld sp, hl\n" \
  "push hl\n" \
  "pop ix\n"              /* ix: a row's 4 colours, twice */ \
  "ld hl, (iy + 6)\n" \
  "ld bc, -4\n" \
  "add hl, bc\n" \
  "add hl, hl\n" \
  "ld (iy + 6), hl\n"     /* the bytes after a row's first 4 pixels */ \
  "ld hl, (iy + 15)\n" \
  "add hl, hl\n" \
  "ld (iy + 15), hl\n" \
  "1:\n" \
  "ld hl, (iy + 12)\n" \
  "lea de, ix + 0\n" \
  "ld bc, 8\n" \
  "ldir\n" \
  "ld (iy + 12), hl\n"    /* (the next row's colours) */ \
  "lea hl, ix + 0\n" \
  "ld bc, 8\n" \
  "ldir\n" \
  "lea hl, ix + 0\n" \
  "ld bc, (iy + 15)\n" \
  "add hl, bc\n" \
  "ld de, (iy + 3)\n" \
  "ld bc, 8\n" \
  "ldir\n"                /* the row's first 4 pixels */ \
  "ld bc, (iy + 6)\n" \
  "ld a, b\n" \
  "or a, c\n" \
  "jr z, 2f\n" \
  "ld hl, (iy + 3)\n" \
  "ldir\n"                /* the others, copies of the 4 before them */ \
  "2:\n" \
  "ld hl, (iy + 3)\n" \
  "ld bc, 640\n" \
  "add hl, bc\n" \
  "ld (iy + 3), hl\n" \
  "dec (iy + 9)\n" \
  "jr nz, 1b\n" \
  "ld hl, 16\n" \
  "add hl, sp\n" \
  "ld sp, hl\n" \
  "pop ix\n" \
  "ret\n"

#define CE_LUT_ASM \
  "ld iy, 0\n" \
  "add iy, sp\n" \
  "ld de, (iy + 3)\n" \
  "ld bc, (iy + 12)\n" \
  "ld h, c\n"             /* (pal's page in b and above, its first byte there in h) */ \
  "ld l, (iy + 9)\n" \
  "ld iy, (iy + 6)\n" \
  "1:\n" \
  "ld a, (iy + 0)\n" \
  "inc iy\n" \
  "add a, a\n" \
  "add a, h\n" \
  "ld c, a\n" \
  "ld a, (bc)\n" \
  "ld (de), a\n" \
  "inc de\n" \
  "inc c\n" \
  "ld a, (bc)\n" \
  "ld (de), a\n" \
  "inc de\n" \
  "dec l\n" \
  "jr nz, 1b\n" \
  "ret\n"

#define CE_BITS_ASM \
  "ld iy, 0\n" \
  "add iy, sp\n" \
  "ld hl, (iy + 3)\n" \
  "ld de, (iy + 6)\n" \
  "ld bc, (iy + 9)\n" \
  "1:\n" \
  "ld a, d\n" \
  "or a, e\n" \
  "ret z\n" \
  "srl d\n" \
  "rr e\n" \
  "jr nc, 2f\n" \
  "ld (hl), c\n" \
  "inc hl\n" \
  "ld (hl), b\n" \
  "inc hl\n" \
  "jr 1b\n" \
  "2:\n" \
  "inc hl\n" \
  "inc hl\n" \
  "jr 1b\n"

__attribute__((unused)) static void ce_tables(uint8_t *m, uint16_t c, unsigned t) {
  if (m[CE_T_GHI + 255] != 56) /* (the green pages, the first time) */
    for (unsigned v = 0; v < 256; v++) m[CE_T_GHI + v] = (uint8_t)((v & 7) << 3), m[CE_T_GLO + v] = (uint8_t)(v >> 5);
  unsigned u = 32 - t, cr = (unsigned)(c >> 11) * t, cg = (unsigned)(c >> 5 & 63) * t, cb = (unsigned)(c & 31) * t;
  for (unsigned v = 0; v < 32; v++, cr += u, cb += u) {
    memset(m + CE_T_R + v * 8, (int)((cr >> 5) << 3), 8);
    m[CE_T_B + v] = (uint8_t)(cb >> 5);
  }
  for (int k = 32; k < 256; k += 32) memcpy(m + CE_T_B + k, m + CE_T_B, 32);
  for (unsigned v = 0; v < 64; v++, cg += u)
    m[CE_T_GH + v] = (uint8_t)(cg >> 5 >> 3), m[CE_T_GL + v] = (uint8_t)((cg >> 5 & 7) << 5);
}
#endif
