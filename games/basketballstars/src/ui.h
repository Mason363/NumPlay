#ifndef BSTAR_UI_H
#define BSTAR_UI_H

#include <stdint.h>

void ui_fill_band(uint16_t *band, int by, int bh, int x, int y, int w, int h, uint16_t col);
void ui_rect_band(uint16_t *band, int by, int bh, int x, int y, int w, int h, uint16_t col);
void ui_dim_band(uint16_t *band, int by, int bh, int x, int y, int w, int h, int keep_q8);
/* Text in the game's fonts; y is the top of the line, align -1 left, 0 centre, 1 right. */
void ui_text(uint16_t *band, int by, int bh, int font, int x, int y, const char *s, uint16_t col, int align);
/* Text with an outline of the given thickness, as the original's stroked labels. */
void ui_text_stroke(uint16_t *band, int by, int bh, int font, int x, int y, const char *s, uint16_t col,
                    uint16_t stroke, int thick, int align);

#endif
