#include "res.h"
#include "plat.h"

extern const uint8_t slither_data_bin[];

static uint32_t s_nspr;
static const uint8_t *s_offs;
static uint16_t s_hex_cache[64 * 64];

static uint32_t rd32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint16_t rd16(const uint8_t *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

bool res_init(void) {
  const uint8_t *b = slither_data_bin;
  if (b[0] != 'S' || b[1] != 'L' || b[2] != 'T' || b[3] != 'H') return false;
  s_nspr = rd32(b + 4);
  s_offs = b + rd32(b + 8);
  if (s_nspr != SPR_COUNT) return false;

  /* Pre-decode 64x64 official bg45.jpg honeycomb tile into fast RAM */
  Sprite hx;
  if (res_sprite(SPR_HEX_TILE, &hx) && hx.w == 64 && hx.h == 64) {
    for (int i = 0; i < 64 * 64; i++) {
      uint8_t byte = hx.px[i >> 1];
      uint8_t idx = (i & 1) ? (byte >> 4) : (byte & 15);
      s_hex_cache[i] = rd16(hx.pal + idx * 2);
    }
  }
  return true;
}

bool res_sprite(int id, Sprite *out) {
  if (id < 0 || (uint32_t)id >= s_nspr) return false;
  const uint8_t *p = slither_data_bin + rd32(s_offs + (uint32_t)id * 4u);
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

void res_tile_hex_band(uint16_t *band, int by, int bh, int cam_x, int cam_y) {
  for (int row = 0; row < bh; row++) {
    int ty = (by + row + cam_y) & 63;
    const uint16_t *trow = s_hex_cache + ty * 64;
    uint16_t *dst = band + row * SCR_W;
    int tx = cam_x & 63;
    for (int x = 0; x < SCR_W; x++) {
      dst[x] = trow[tx];
      tx = (tx + 1) & 63;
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

static inline uint16_t glow565(uint16_t c, int add) {
  int r = ((c >> 11) & 31) + add;     if (r > 31) r = 31;
  int g = ((c >> 5)  & 63) + add * 2; if (g > 63) g = 63;
  int b = (c & 31) + add;             if (b > 31) b = 31;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

void res_blit_band_boost(uint16_t *band, int by, int bh, int spr_id, int x, int y, int glow_lv) {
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
      if (idx) dst[sx] = glow565(rd16(s.pal + idx * 2), glow_lv);
    }
  }
}
