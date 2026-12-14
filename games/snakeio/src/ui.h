#ifndef SNAKEIO_UI_H
#define SNAKEIO_UI_H

#include <stdint.h>

void ui_fill_band(uint16_t *band, int by, int bh, int x, int y, int w, int h, uint16_t col);
void ui_rect_band(uint16_t *band, int by, int bh, int x, int y, int w, int h, uint16_t col);
void ui_pill_band(uint16_t *band, int by, int bh, int x, int y, int w, int h, uint16_t fill, uint16_t border);
void ui_circle_band(uint16_t *band, int by, int bh, int cx, int cy, int r, uint16_t col);
void ui_ring_band(uint16_t *band, int by, int bh, int cx, int cy, int r, uint16_t col);
void ui_text_band(uint16_t *band, int by, int bh, int x, int y, const char *s, uint16_t col, int scale);
void ui_text_center(uint16_t *band, int by, int bh, int cx, int y, const char *s, uint16_t col, int scale);
int  ui_text_w(const char *s, int scale);

#endif
