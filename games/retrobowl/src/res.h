/* Reads src/data.bin (tools/pack.py): sprites, the field, fonts, schedules and names. */
#ifndef RB_RES_H
#define RB_RES_H
#include <stdint.h>
#include "data.h"

enum { KIND_PAL4 = 0, KIND_PAL8, KIND_TEAM, KIND_OPAQUE8 };

typedef struct {
  uint16_t w, h;
  int16_t ox, oy;
  uint8_t kind, ncol;
  const uint8_t *pal; /* ncol RGB565, little-endian */
  const uint8_t *px;
} Spr;

typedef struct {
  uint8_t w, h;
  int8_t xo, yo;
  uint8_t adv;
  uint16_t off;
} Glyph;

typedef struct {
  uint8_t line, count;
  const uint8_t *table, *bits;
} Font;

extern const uint8_t rb_data[];

uint16_t rd16(const uint8_t *p);
uint32_t rd32(const uint8_t *p);
void res_spr(int i, Spr *s);
const uint8_t *res_section(int i);
void res_font(int i, Font *f);
void res_glyph(const Font *f, char c, Glyph *g);
const char *res_first_name(int i);
const char *res_last_name(int i);
#endif
