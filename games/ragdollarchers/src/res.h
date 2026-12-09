/* Packed sprite and Boncegro font reader (src/data.bin). */
#ifndef RA_RES_H
#define RA_RES_H
#include <stdint.h>
#include "data.h"

typedef struct {
  uint16_t w, h;
  int16_t px4, py4;
  uint8_t ncol, flags;
} Pic;

typedef struct {
  uint8_t w, h;
  int8_t yoff;
  uint8_t adv;
  uint16_t off;
} BFontGlyph;

typedef struct {
  uint8_t cap_h;  /* cap height in pixels: glyph rows are measured from the top of the capitals */
  uint8_t count;
  const uint8_t *table;
  const uint8_t *bits; /* 2 bits per pixel coverage, rows of (w + 3) / 4 bytes */
} BFont;

extern const uint8_t ra_data[];

void res_pic_info(int i, Pic *out);
const uint8_t *res_pic_pal_bytes(int i);
const uint8_t *res_pic_pixels(int i);
uint16_t res_pal_color(const uint8_t *pal_bytes, unsigned idx);

void res_font(int size, BFont *out); /* 0 .. FONT_COUNT - 1, smallest first */
void res_glyph(const BFont *f, char c, BFontGlyph *out);
#endif
