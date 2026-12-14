/* Packed asset reader for Zombie Tsunami. */
#ifndef ZT_RES_H
#define ZT_RES_H
#include <stdint.h>
#include "data.h"

extern const uint8_t zt_data[];

typedef struct {
  uint16_t w, h;
  int16_t ox, oy;
  uint8_t ncol, flags;
} SprInfo;

typedef struct {
  uint8_t line_h, count;
  const uint8_t *table;
  const uint8_t *bits;
} ZTFont;

typedef struct {
  uint8_t w, h;
  int8_t yoff;
  uint8_t adv;
  uint16_t off;
} ZTFontGlyph;

uint16_t res_u16(const uint8_t *p);
void res_spr_info(int i, SprInfo *out);
const uint8_t *res_spr_pal(int i);
const uint8_t *res_spr_px(int i);
void res_font(int idx, ZTFont *out);
void res_glyph(const ZTFont *f, char c, ZTFontGlyph *out);
#endif
