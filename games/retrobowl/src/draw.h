/* Drawing in Retro Bowl's own pictures, fonts and colours, one strip at a time. */
#ifndef RB_DRAW_H
#define RB_DRAW_H
#include <stdbool.h>
#include <stdint.h>
#include "data.h"
#include "gfx.h"

#define RGB(r, g, b) ((color_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define C_BACK RGB(44, 104, 255)  /* c_background */
#define C_YELLOW RGB(210, 210, 10) /* c_primary */
#define C_BLACK 0
#define C_WHITE 0xFFFF
#define C_GREY RGB(125, 125, 125)
#define C_DARK RGB(54, 54, 54)
#define C_ROUTE RGB(86, 216, 86)
#define C_ROUTE_RB RGB(116, 164, 255)
#define C_OFF RGB(92, 200, 255)
#define C_DEF RGB(255, 64, 64)
#define C_ST RGB(228, 92, 16)
#define C_RED RGB(255, 0, 0)

enum { F_SMALL = 0, F_TECMO, F_BIG };

void dr_spr(int id, int x, int y, bool flip, const uint16_t *team, int scale);
int dr_text(int f, int x, int y, const char *s, color_t c);
int dr_text_w(int f, const char *s);
void dr_text_c(int f, int cx, int y, const char *s, color_t c);
void dr_text_r(int f, int rx, int y, const char *s, color_t c);
int dr_line_h(int f);
void dr_box(int x, int y, int w, int h, color_t fill);
void dr_button(int x, int y, int w, int h, const char *label, bool focus, bool active);
void dr_button_font(const char *const *labels, int n, int w); /* the next n buttons in a font all fit */
void dr_keyline(const char *s); /* "OK=Snap|Shift=Hand-off" */
void dr_stars(int x, int y, int half);
void dr_bar(int x, int y, int w, int h, int v, int max, color_t c);
void dr_line(int x0, int y0, int x1, int y1, color_t c);
void dr_team_pal(uint16_t *p, int team, int skin);
void draw_match(void);
void draw_match_strip(void); /* the match in the strip being drawn */
#endif
