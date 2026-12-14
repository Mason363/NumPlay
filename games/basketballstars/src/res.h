#ifndef BSTAR_RES_H
#define BSTAR_RES_H

#include <stdbool.h>
#include <stdint.h>
#include "data.h"

typedef struct {
  uint16_t w, h;
  int16_t  ox, oy;
  uint8_t  ncolors;
  uint8_t  flags; /* bit0: opaque, bit1: 8-bit indices */
  const uint8_t  *pal;
  const uint8_t  *px;
} Sprite;

bool res_init(void);
bool res_sprite(int id, Sprite *out);

/* Band buffer rendering helpers */
void res_blit_band(uint16_t *band, int band_y, int band_h, int spr_id, int x, int y, bool flip_x);
void res_blit_band_scaled(uint16_t *band, int band_y, int band_h, int spr_id, int cx, int cy, int scale_q8, bool flip_x);

/* Baked fonts: text drawn with 4-bit coverage, blended over the band. */
int  res_text_w(int font, const char *s);
int  res_font_ascent(int font);
void res_text_band(uint16_t *band, int band_y, int band_h, int font, int x, int y, const char *s, uint16_t col);

#endif
