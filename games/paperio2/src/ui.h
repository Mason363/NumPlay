#ifndef PAPERIO2_UI_H
#define PAPERIO2_UI_H

#include <stdint.h>

void ui_fill_band(uint16_t *band, int by, int bh, int x, int y, int w, int h, uint16_t col);
void ui_rect_band(uint16_t *band, int by, int bh, int x, int y, int w, int h, uint16_t col);
void ui_pill_band(uint16_t *band, int by, int bh, int x, int y, int w, int h, uint16_t fill, uint16_t border);
void ui_text_band(uint16_t *band, int by, int bh, int x, int y, const char *s, uint16_t col, int scale);
void ui_text_center(uint16_t *band, int by, int bh, int cx, int y, const char *s, uint16_t col, int scale);
int  ui_text_w(const char *s, int scale);

#endif
