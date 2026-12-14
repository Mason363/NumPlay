/* Reads src/data.bin byte by byte, so it works on big-endian targets too. */
#include "res.h"

uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

void res_spr(int i, Spr *s) {
  if (i < 0 || i >= SPR_COUNT) i = 0;
  const uint8_t *p = rb_data + rd32(rb_data + 12 + 4 * i);
  s->w = rd16(p);
  s->h = rd16(p + 2);
  s->ox = (int16_t)rd16(p + 4);
  s->oy = (int16_t)rd16(p + 6);
  s->kind = p[8];
  s->ncol = p[9];
  s->pal = p + 10;
  s->px = p + 10 + 2 * s->ncol;
}

const uint8_t *res_section(int i) {
  uint32_t ns = rd32(rb_data + 4);
  return rb_data + rd32(rb_data + 12 + 4 * (ns + (uint32_t)i));
}

void res_font(int i, Font *f) {
  const uint8_t *p = res_section(SEC_FONT_SMALL + (i < 0 || i > 2 ? 0 : i));
  f->line = p[0];
  f->count = p[1];
  f->table = p + 2;
  f->bits = p + 2 + 8 * f->count;
}

void res_glyph(const Font *f, char c, Glyph *g) {
  int k = (unsigned char)c - 32;
  if (k < 0 || k >= f->count) k = 0;
  const uint8_t *e = f->table + 8 * k;
  g->w = e[0];
  g->h = e[1];
  g->xo = (int8_t)e[2];
  g->yo = (int8_t)e[3];
  g->adv = e[4];
  g->off = rd16(e + 6);
}

static const char *name_at(int k) {
  const uint8_t *p = res_section(SEC_NAMES);
  return (const char *)p + 4 + 2 * (NAMES_FIRST + NAMES_LAST) + rd16(p + 4 + 2 * k);
}
const char *res_first_name(int i) { return name_at((i % NAMES_FIRST + NAMES_FIRST) % NAMES_FIRST); }
const char *res_last_name(int i) { return name_at(NAMES_FIRST + (i % NAMES_LAST + NAMES_LAST) % NAMES_LAST); }
