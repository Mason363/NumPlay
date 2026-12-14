#include "res.h"
#include "plat.h"

extern const uint8_t bstar_data_bin[];

static uint32_t s_nspr, s_nfont;
static const uint8_t *s_offs, *s_foffs;

static uint32_t rd32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint16_t rd16(const uint8_t *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

bool res_init(void) {
  const uint8_t *b = bstar_data_bin;
  if (b[0] != 'B' || b[1] != 'S' || b[2] != 'T' || b[3] != 'D') return false;
  s_nspr = rd32(b + 4);
  uint32_t tbl_off = rd32(b + 8);
  s_offs = b + tbl_off;
  s_nfont = rd32(b + 12);
  s_foffs = b + rd32(b + 16);
  return s_nspr == SPR_COUNT && s_nfont == FONT_COUNT;
}

bool res_sprite(int id, Sprite *out) {
  if (id < 0 || (uint32_t)id >= s_nspr) return false;
  const uint8_t *p = bstar_data_bin + rd32(s_offs + (uint32_t)id * 4u);
  out->w = rd16(p + 0);
  out->h = rd16(p + 2);
  out->ox = (int16_t)rd16(p + 4);
  out->oy = (int16_t)rd16(p + 6);
  out->ncolors = p[8];
  out->flags = p[9];
  out->pal = p + 10;
  out->px = p + 10 + (uint32_t)out->ncolors * 2u;
  return true;
}

void res_blit_band(uint16_t *band, int band_y, int band_h, int spr_id, int x, int y, bool flip_x) {
  Sprite s;
  if (!res_sprite(spr_id, &s)) return;
  int dx0 = x + (flip_x ? -(s.ox + (int)s.w) : s.ox);
  int dy0 = y + s.oy;
  int y0 = dy0 < band_y ? band_y : dy0;
  int y1 = dy0 + (int)s.h;
  if (y1 > band_y + band_h) y1 = band_y + band_h;
  if (y0 >= y1) return;

  int x0 = dx0 < 0 ? 0 : dx0;
  int x1 = dx0 + (int)s.w;
  if (x1 > SCR_W) x1 = SCR_W;
  if (x0 >= x1) return;

  bool opaque = (s.flags & 1) != 0;
  bool wide   = (s.flags & 2) != 0;
  int w = (int)s.w;

  for (int sy = y0; sy < y1; sy++) {
    int ry = sy - dy0;
    uint16_t *dst = band + (sy - band_y) * SCR_W;
    if (wide) {
      const uint8_t *row = s.px + ry * w;
      if (opaque && !flip_x) {
        for (int sx = x0; sx < x1; sx++) dst[sx] = rd16(s.pal + (uint32_t)row[sx - dx0] * 2u);
      } else {
        for (int sx = x0; sx < x1; sx++) {
          int rx = flip_x ? (w - 1 - (sx - dx0)) : (sx - dx0);
          uint8_t idx = row[rx];
          if (opaque || idx) dst[sx] = rd16(s.pal + (uint32_t)idx * 2u);
        }
      }
    } else {
      int base = ry * w;
      for (int sx = x0; sx < x1; sx++) {
        int rx = flip_x ? (w - 1 - (sx - dx0)) : (sx - dx0);
        int pi = base + rx;
        uint8_t byte = s.px[pi >> 1];
        uint8_t idx = (pi & 1) ? (byte >> 4) : (byte & 15);
        if (opaque || idx) dst[sx] = rd16(s.pal + (uint32_t)idx * 2u);
      }
    }
  }
}

void res_blit_band_scaled(uint16_t *band, int band_y, int band_h, int spr_id, int cx, int cy, int scale_q8, bool flip_x) {
  Sprite s;
  if (!res_sprite(spr_id, &s) || scale_q8 <= 0) return;
  int dw = ((int)s.w * scale_q8) >> 8;
  int dh = ((int)s.h * scale_q8) >> 8;
  if (dw < 1 || dh < 1) return;
  int dx0 = cx - dw / 2;
  int dy0 = cy - dh / 2;
  int y0 = dy0 < band_y ? band_y : dy0;
  int y1 = dy0 + dh;
  if (y1 > band_y + band_h) y1 = band_y + band_h;
  if (y0 >= y1) return;
  int x0 = dx0 < 0 ? 0 : dx0;
  int x1 = dx0 + dw;
  if (x1 > SCR_W) x1 = SCR_W;
  if (x0 >= x1) return;

  bool opaque = (s.flags & 1) != 0;
  bool wide   = (s.flags & 2) != 0;
  int w = (int)s.w, h = (int)s.h;

  for (int sy = y0; sy < y1; sy++) {
    int ry = ((sy - dy0) * h) / dh;
    uint16_t *dst = band + (sy - band_y) * SCR_W;
    int base = ry * w;
    for (int sx = x0; sx < x1; sx++) {
      int rx = ((sx - dx0) * w) / dw;
      if (flip_x) rx = w - 1 - rx;
      uint8_t idx;
      if (wide) {
        idx = s.px[base + rx];
      } else {
        int pi = base + rx;
        uint8_t byte = s.px[pi >> 1];
        idx = (pi & 1) ? (byte >> 4) : (byte & 15);
      }
      if (opaque || idx) dst[sx] = rd16(s.pal + (uint32_t)idx * 2u);
    }
  }
}

static const uint8_t *font_at(int font) {
  if (font < 0 || (uint32_t)font >= s_nfont) font = 0;
  return bstar_data_bin + rd32(s_foffs + (uint32_t)font * 4u);
}

int res_font_ascent(int font) { return font_at(font)[3]; }

int res_text_w(int font, const char *s) {
  const uint8_t *f = font_at(font);
  int w = 0;
  for (; *s; s++) {
    int c = (uint8_t)*s - f[0];
    if (c < 0 || c >= f[1]) continue;
    w += f[4 + c * 12 + 4];
  }
  return w;
}

static uint16_t blend(uint16_t d, uint16_t c, int a) {
  int r = ((d >> 11) * (15 - a) + (c >> 11) * a) / 15;
  int g = (((d >> 5) & 63) * (15 - a) + ((c >> 5) & 63) * a) / 15;
  int b = ((d & 31) * (15 - a) + (c & 31) * a) / 15;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

/* y is the top of the line; letters sit on y + ascent. */
void res_text_band(uint16_t *band, int band_y, int band_h, int font, int x, int y, const char *s, uint16_t col) {
  const uint8_t *f = font_at(font);
  int base = y + f[3];
  if (y >= band_y + band_h || y + f[2] + 4 <= band_y) return;
  const uint8_t *bits = f + 4 + f[1] * 12;
  for (; *s; s++) {
    int c = (uint8_t)*s - f[0];
    if (c < 0 || c >= f[1]) continue;
    const uint8_t *gl = f + 4 + c * 12;
    int w = gl[0], h = gl[1];
    int gx = x + (int8_t)gl[2], gy = base + (int8_t)gl[3];
    const uint8_t *px = bits + rd32(gl + 8);
    for (int ry = 0; ry < h; ry++) {
      int sy = gy + ry;
      if (sy < band_y || sy >= band_y + band_h) continue;
      uint16_t *dst = band + (sy - band_y) * SCR_W;
      for (int rx = 0; rx < w; rx++) {
        int sx = gx + rx;
        if (sx < 0 || sx >= SCR_W) continue;
        int i = ry * w + rx;
        int a = (i & 1) ? (px[i >> 1] & 15) : (px[i >> 1] >> 4);
        if (a == 15) dst[sx] = col;
        else if (a) dst[sx] = blend(dst[sx], col, a);
      }
    }
    x += gl[4];
  }
}
