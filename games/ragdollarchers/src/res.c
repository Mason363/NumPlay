/* Endian-safe reader for src/data.bin (sprites and Boncegro fonts). */
#include "res.h"

static inline uint32_t rd_u32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline uint16_t rd_u16(const uint8_t *p) {
  return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static inline int16_t rd_i16(const uint8_t *p) {
  return (int16_t)rd_u16(p);
}

static const uint8_t *pic_ptr(int i) {
  if (i < 0 || i >= PIC_COUNT) i = 0;
  return ra_data + rd_u32(ra_data + 16 + 4 * (FONT_COUNT + i));
}

void res_pic_info(int i, Pic *out) {
  const uint8_t *p = pic_ptr(i);
  out->w = rd_u16(p + 0);
  out->h = rd_u16(p + 2);
  out->px4 = rd_i16(p + 4);
  out->py4 = rd_i16(p + 6);
  out->ncol = p[8];
  out->flags = p[9];
}

const uint8_t *res_pic_pal_bytes(int i) {
  return pic_ptr(i) + 10;
}

const uint8_t *res_pic_pixels(int i) {
  const uint8_t *p = pic_ptr(i);
  return p + 10 + 2 * p[8];
}

uint16_t res_pal_color(const uint8_t *pal_bytes, unsigned idx) {
  return rd_u16(pal_bytes + idx * 2);
}

void res_font(int size, BFont *out) {
  if (size < 0 || size >= FONT_COUNT) size = 0;
  const uint8_t *p = ra_data + rd_u32(ra_data + 16 + 4 * size);
  out->cap_h = p[0];
  out->count = p[1];
  out->table = p + 4;
  out->bits = p + 4 + 6 * out->count;
}

void res_glyph(const BFont *f, char c, BFontGlyph *out) {
  if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
  int idx = (int)(unsigned char)c - 32;
  if (idx < 0 || idx >= f->count) idx = 0;
  const uint8_t *e = f->table + 6 * idx;
  out->w = e[0];
  out->h = e[1];
  out->yoff = (int8_t)e[2];
  out->adv = e[3];
  out->off = rd_u16(e + 4);
}
