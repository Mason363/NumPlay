#include "ui.h"
#include "plat.h"
#include "res.h"
#ifdef HOST
#include <assert.h>
#define FITS(w) assert((w) <= SCR_W - 2)
#else
#define FITS(w)
#endif

void ui_fill_band(uint16_t *band, int by, int bh, int x, int y, int w, int h, uint16_t col) {
  int y0 = y < by ? by : y;
  int y1 = y + h;
  if (y1 > by + bh) y1 = by + bh;
  if (y0 >= y1) return;
  int x0 = x < 0 ? 0 : x;
  int x1 = x + w;
  if (x1 > SCR_W) x1 = SCR_W;
  if (x0 >= x1) return;
  for (int sy = y0; sy < y1; sy++) {
    uint16_t *row = band + (sy - by) * SCR_W;
    for (int sx = x0; sx < x1; sx++) row[sx] = col;
  }
}

void ui_rect_band(uint16_t *band, int by, int bh, int x, int y, int w, int h, uint16_t col) {
  ui_fill_band(band, by, bh, x, y, w, 1, col);
  ui_fill_band(band, by, bh, x, y + h - 1, w, 1, col);
  ui_fill_band(band, by, bh, x, y, 1, h, col);
  ui_fill_band(band, by, bh, x + w - 1, y, 1, h, col);
}

void ui_dim_band(uint16_t *band, int by, int bh, int x, int y, int w, int h, int keep_q8) {
  int y0 = y < by ? by : y;
  int y1 = y + h;
  if (y1 > by + bh) y1 = by + bh;
  int x0 = x < 0 ? 0 : x;
  int x1 = x + w;
  if (x1 > SCR_W) x1 = SCR_W;
  if (keep_q8 >= 256) return;
  if (keep_q8 < 0) keep_q8 = 0;
  for (int sy = y0; sy < y1; sy++) {
    uint16_t *row = band + (sy - by) * SCR_W;
    for (int sx = x0; sx < x1; sx++) {
      uint16_t c = row[sx];
      int r = ((c >> 11) * keep_q8) >> 8, g = (((c >> 5) & 63) * keep_q8) >> 8, b = ((c & 31) * keep_q8) >> 8;
      row[sx] = (uint16_t)((r << 11) | (g << 5) | b);
    }
  }
}

void ui_text(uint16_t *band, int by, int bh, int font, int x, int y, const char *s, uint16_t col, int align) {
  FITS(res_text_w(font, s));
  if (align == 0) x -= res_text_w(font, s) / 2;
  else if (align > 0) x -= res_text_w(font, s);
  res_text_band(band, by, bh, font, x, y, s, col);
}

void ui_text_stroke(uint16_t *band, int by, int bh, int font, int x, int y, const char *s, uint16_t col,
                    uint16_t stroke, int thick, int align) {
  FITS(res_text_w(font, s));
  if (align == 0) x -= res_text_w(font, s) / 2;
  else if (align > 0) x -= res_text_w(font, s);
  for (int dy = -thick; dy <= thick; dy++)
    for (int dx = -thick; dx <= thick; dx++)
      if ((dx || dy) && dx * dx + dy * dy <= thick * thick + 1) res_text_band(band, by, bh, font, x + dx, y + dy, s, stroke);
  res_text_band(band, by, bh, font, x, y, s, col);
}
