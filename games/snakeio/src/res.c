#include "res.h"
#include "plat.h"

extern const uint8_t snakeio_data_bin[];

static uint32_t s_nspr;
static const uint8_t *s_offs;
static uint16_t s_tile_cache[32 * 32];

static uint32_t rd32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint16_t rd16(const uint8_t *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

bool res_init(void) {
  const uint8_t *b = snakeio_data_bin;
  if (b[0] != 'S' || b[1] != 'N' || b[2] != 'K' || b[3] != 'D') return false;
  s_nspr = rd32(b + 4);
  s_offs = b + rd32(b + 8);
  if (s_nspr != SPR_COUNT) return false;

  /* Decode 32x32 background tile once into fast RAM cache */
  Sprite bg;
  if (res_sprite(SPR_BG_TILE, &bg) && bg.w == 32 && bg.h == 32) {
    for (int i = 0; i < 32 * 32; i++) {
      uint8_t byte = bg.px[i >> 1];
      uint8_t idx = (i & 1) ? (byte >> 4) : (byte & 15);
      s_tile_cache[i] = rd16(bg.pal + idx * 2);
    }
  }
  return true;
}

bool res_sprite(int id, Sprite *out) {
  if (id < 0 || (uint32_t)id >= s_nspr) return false;
  const uint8_t *p = snakeio_data_bin + rd32(s_offs + (uint32_t)id * 4u);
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

void res_tile_bg_band(uint16_t *band, int by, int bh, int cam_x, int cam_y) {
  for (int row = 0; row < bh; row++) {
    int ty = (by + row + cam_y) & 31;
    const uint16_t *trow = s_tile_cache + ty * 32;
    uint16_t *dst = band + row * SCR_W;
    int tx = cam_x & 31;
    for (int x = 0; x < SCR_W; x++) {
      dst[x] = trow[tx];
      tx = (tx + 1) & 31;
    }
  }
}

void res_blit_band(uint16_t *band, int by, int bh, int spr_id, int x, int y) {
  Sprite s;
  if (!res_sprite(spr_id, &s)) return;
  int dx0 = x + s.ox;
  int dy0 = y + s.oy;
  int y0 = dy0 < by ? by : dy0;
  int y1 = dy0 + (int)s.h;
  if (y1 > by + bh) y1 = by + bh;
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
    uint16_t *dst = band + (sy - by) * SCR_W;
    int base = ry * w;
    if (wide) {
      const uint8_t *r = s.px + base;
      for (int sx = x0; sx < x1; sx++) {
        uint8_t idx = r[sx - dx0];
        if (opaque || idx) dst[sx] = rd16(s.pal + idx * 2);
      }
    } else {
      for (int sx = x0; sx < x1; sx++) {
        int pi = base + (sx - dx0);
        uint8_t byte = s.px[pi >> 1];
        uint8_t idx = (pi & 1) ? (byte >> 4) : (byte & 15);
        if (opaque || idx) dst[sx] = rd16(s.pal + idx * 2);
      }
    }
  }
}

static inline uint16_t brighten565(uint16_t c) {
  int r = ((c >> 11) & 31) + 7; if (r > 31) r = 31;
  int g = ((c >> 5)  & 63) + 12; if (g > 63) g = 63;
  int b = (c & 31) + 7; if (b > 31) b = 31;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

void res_blit_band_glow(uint16_t *band, int by, int bh, int spr_id, int x, int y, uint16_t tint_add) {
  (void)tint_add;
  Sprite s;
  if (!res_sprite(spr_id, &s)) return;
  int dx0 = x + s.ox;
  int dy0 = y + s.oy;
  int y0 = dy0 < by ? by : dy0;
  int y1 = dy0 + (int)s.h;
  if (y1 > by + bh) y1 = by + bh;
  if (y0 >= y1) return;
  int x0 = dx0 < 0 ? 0 : dx0;
  int x1 = dx0 + (int)s.w;
  if (x1 > SCR_W) x1 = SCR_W;
  if (x0 >= x1) return;

  int w = (int)s.w;
  for (int sy = y0; sy < y1; sy++) {
    int ry = sy - dy0;
    uint16_t *dst = band + (sy - by) * SCR_W;
    int base = ry * w;
    for (int sx = x0; sx < x1; sx++) {
      int pi = base + (sx - dx0);
      uint8_t byte = s.px[pi >> 1];
      uint8_t idx = (pi & 1) ? (byte >> 4) : (byte & 15);
      if (idx) dst[sx] = brighten565(rd16(s.pal + idx * 2));
    }
  }
}

void res_blit_band_scaled(uint16_t *band, int by, int bh, int spr_id, int cx, int cy, int scale_q8, bool glow) {
  if (scale_q8 <= 260) {
    if (glow) res_blit_band_glow(band, by, bh, spr_id, cx, cy, 0);
    else res_blit_band(band, by, bh, spr_id, cx, cy);
    return;
  }
  Sprite s;
  if (!res_sprite(spr_id, &s)) return;
  int dw = ((int)s.w * scale_q8 + 128) >> 8;
  int dh = ((int)s.h * scale_q8 + 128) >> 8;
  if (dw < 1 || dh < 1) return;
  int dx0 = cx - (dw >> 1);
  int dy0 = cy - (dh >> 1);
  int y0 = dy0 < by ? by : dy0;
  int y1 = dy0 + dh;
  if (y1 > by + bh) y1 = by + bh;
  if (y0 >= y1) return;
  int x0 = dx0 < 0 ? 0 : dx0;
  int x1 = dx0 + dw;
  if (x1 > SCR_W) x1 = SCR_W;
  if (x0 >= x1) return;

  int sw = (int)s.w;
  int sh = (int)s.h;
  for (int sy = y0; sy < y1; sy++) {
    int ry = ((sy - dy0) * sh) / dh;
    uint16_t *dst = band + (sy - by) * SCR_W;
    int base = ry * sw;
    for (int sx = x0; sx < x1; sx++) {
      int rx = ((sx - dx0) * sw) / dw;
      int pi = base + rx;
      uint8_t byte = s.px[pi >> 1];
      uint8_t idx = (pi & 1) ? (byte >> 4) : (byte & 15);
      if (idx) {
        uint16_t c = rd16(s.pal + idx * 2);
        dst[sx] = glow ? brighten565(c) : c;
      }
    }
  }
}
