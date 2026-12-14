/* Strip-based RGB565 pixel renderer for Zombie Tsunami (320x240). */
#ifndef ZT_DRAW_H
#define ZT_DRAW_H
#include <stdbool.h>
#include <stdint.h>
#include "data.h"
#include "gfx.h"

extern int draw_clip_x0; /* draw_spr leaves the columns left of it */
void draw_spr(int spr, int x, int y, bool flip_x);
void draw_font(int fidx, int x, int y, const char *s, color_t col);
void draw_font_shadow(int fidx, int x, int y, const char *s, color_t col);
void draw_font_center(int fidx, int cx, int y, const char *s, color_t col);
void draw_font_center_shadow(int fidx, int cx, int y, const char *s, color_t col);
int  draw_font_width(int fidx, const char *s);
void draw_box(int x, int y, int w, int h, color_t fill, color_t border);
void draw_world(bool show_hud);
#endif
