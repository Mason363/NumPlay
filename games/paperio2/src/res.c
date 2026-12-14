#include "res.h"
#include "plat.h"

extern const uint8_t paperio2_data_bin[];

static uint32_t s_nspr;
static const uint8_t *s_offs;

static uint32_t rd32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint16_t rd16(const uint8_t *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

bool res_init(void) {
  const uint8_t *b = paperio2_data_bin;
  if (b[0] != 'P' || b[1] != 'I' || b[2] != 'O' || b[3] != '2') return false;
  s_nspr = rd32(b + 4);
  s_offs = b + rd32(b + 8);
  return s_nspr == SPR_COUNT;
}

bool res_sprite(int id, Sprite *out) {
  if (id < 0 || (uint32_t)id >= s_nspr) return false;
  const uint8_t *p = paperio2_data_bin + rd32(s_offs + (uint32_t)id * 4u);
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
