#include "res.h"

uint16_t res_u16(const uint8_t *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

uint32_t res_u32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

int res_spr_count(void) { return (int)res_u32(bs_data_bin + 4); }

static const uint8_t *spr_ptr(int idx) {
  int n = res_spr_count();
  if (idx < 0 || idx >= n) idx = 0;
  return bs_data_bin + res_u32(bs_data_bin + 20 + idx * 4);
}

void res_spr_info(int idx, SprInfo *out) {
  const uint8_t *p = spr_ptr(idx);
  out->w = res_u16(p);
  out->h = res_u16(p + 2);
  out->ox = (int16_t)res_u16(p + 4);
  out->oy = (int16_t)res_u16(p + 6);
  out->ncolors = p[8];
  out->flags = p[9];
}

const uint8_t *res_spr_pal(int idx) { return spr_ptr(idx) + 10; }
const uint8_t *res_spr_px(int idx) {
  const uint8_t *p = spr_ptr(idx);
  return p + 10 + (uint32_t)p[8] * 2u;
}

void res_font(int fidx, BSFont *out) {
  if (fidx < 0 || fidx > 2) fidx = 0;
  uint32_t off = res_u32(bs_data_bin + 8 + fidx * 4);
  const uint8_t *p = bs_data_bin + off;
  out->line_h = p[0];
  out->count = p[1];
  out->tbl = p + 4;
  out->bits = p + 4 + (uint32_t)out->count * 6u;
}

void res_glyph(const BSFont *f, char c, BSFontGlyph *out) {
  if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
  int idx = (int)(unsigned char)c - 32;
  if (idx < 0 || idx >= f->count) idx = 0;
  const uint8_t *p = f->tbl + idx * 6;
  out->w = p[0];
  out->h = p[1];
  out->yoff = (int8_t)p[2];
  out->adv = p[3];
  out->off = res_u16(p + 4);
}
