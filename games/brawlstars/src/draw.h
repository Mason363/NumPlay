#ifndef BS_DRAW_H
#define BS_DRAW_H
#include <stdbool.h>
#include "gfx.h"

void draw_spr(int spr, int x, int y);
int draw_bsfont_width(int fidx, const char *s);
void draw_bsfont(int fidx, int x, int y, const char *s, color_t col);
void draw_bsfont_outline(int fidx, int x, int y, const char *s, color_t col, color_t out_col);
void draw_bsfont_center(int fidx, int cx, int y, const char *s, color_t col, color_t out_col);
void draw_battle(void);
#endif
