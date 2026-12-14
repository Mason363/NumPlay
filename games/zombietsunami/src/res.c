/* Endian-safe reader for Zombie Tsunami's packed data.bin. */
#include "res.h"

static inline uint32_t rd_u32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
uint16_t res_u16(const uint8_t *p) {
  return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static inline int16_t rd_i16(const uint8_t *p) { return (int16_t)res_u16(p); }

static const uint8_t *spr_ptr(int i) {
  if (i < 0 || i >= SPR_COUNT) i = 0;
  return zt_data + rd_u32(zt_data + 20 + 4 * i);
}

void res_spr_info(int i, SprInfo *out) {
  const uint8_t *p = spr_ptr(i);
  out->w = res_u16(p + 0);
  out->h = res_u16(p + 2);
  out->ox = rd_i16(p + 4);
  out->oy = rd_i16(p + 6);
  out->ncol = p[8];
  out->flags = p[9];
}

const uint8_t *res_spr_pal(int i) { return spr_ptr(i) + 10; }
const uint8_t *res_spr_px(int i) {
  const uint8_t *p = spr_ptr(i);
  return p + 10 + 2 * p[8];
}

void res_font(int idx, ZTFont *out) {
  if (idx < 0 || idx > 2) idx = 1;
  uint32_t off = rd_u32(zt_data + 8 + 4 * idx);
  const uint8_t *p = zt_data + off;
  out->line_h = p[0];
  out->count = p[1];
  out->table = p + 4;
  out->bits = p + 4 + 6 * out->count;
}

void res_glyph(const ZTFont *f, char c, ZTFontGlyph *out) {
  int idx = (int)(unsigned char)c - 32;
  if (idx < 0 || idx >= f->count) idx = 0;
  const uint8_t *e = f->table + 6 * idx;
  out->w = e[0];
  out->h = e[1];
  out->yoff = (int8_t)e[2];
  out->adv = e[3];
  out->off = res_u16(e + 4);
}
