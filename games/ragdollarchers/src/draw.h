/* Strip renderer for Ragdoll Archers (320x240 RGB565): the original's sprites, colours and Boncegro font. */
#ifndef RA_DRAW_H
#define RA_DRAW_H
#include <stdbool.h>
#include <stdint.h>
#include "gfx.h"

/* Boncegro sizes in data.bin */
enum { F8 = 0, F10, F12, F15, F21 };

/* The original's colours */
#define C_BG       0x4208 /* #404040 */
#define C_PANEL    0x39C7 /* #393939 control area */
#define C_LIGHT    0xE73C /* #E5E5E5 buttons and cards */
#define C_LOCKED   0xA534 /* #A6A6A6 locked arrow card */
#define C_SELECTED 0xC72F /* #C3E67E equipped arrow card */
#define C_INK      0x4A69 /* #4D4D4D text on light buttons */
#define C_RED      0xFACA /* #FF5A51 */
#define C_BLUE     0x653F /* #67A5FF */
#define C_ORANGE   0xFDE9 /* #FDBC4D */
#define C_YELLOW   0xFE45 /* #FFCA2C */
#define C_GREEN    0xAF09 /* #AEE04C */
#define C_WHITE    0xFFFF
#define C_MUTED    0x8C51 /* #898989 */

enum {
  HUD_TOWER = 1 << 0, /* health, stamina and JUMP on the tower, bot bars */
  HUD_TOP   = 1 << 1, /* skulls and SCORE */
  HUD_KEYS  = 1 << 2, /* the game's key line */
};

void draw_pic(int pic, int x, int y);
void draw_pic_at(int pic, float sx, float sy, float scale, float sn, float cs, bool flip);

int text_w(int font, const char *s);
void text(int font, int x, int y, const char *s, color_t c); /* y: top of the capitals */
void text_c(int font, int cx, int y, const char *s, color_t c);
void text_r(int font, int rx, int y, const char *s, color_t c);
int text_h(int font);

void key_line(const char *s);
void draw_world(unsigned hud);
#endif
