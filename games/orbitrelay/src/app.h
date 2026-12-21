#ifndef ORBIT_RELAY_APP_H
#define ORBIT_RELAY_APP_H
#include "game.h"
#include "../../../launcher/src/gfx.h"
enum { SH_UI_TITLE,SH_UI_LEVELS,SH_UI_GAME,SH_UI_PAUSE,SH_UI_RECORDS,SH_UI_HELP,SH_UI_CREDITS,SH_UI_CONFIRM,SH_UI_SAVE_ERROR };
typedef struct { int16_t x[4],y[4];color_t color;uint8_t count; } SHPoly;
#define SH_POLYS 192
typedef struct {
 SHProfile profile;
 SHRun run;
 uint32_t ui_time;
 int screen,selected,return_to,save_return,confirm;
 bool dirty,quit,exit_after_save;
 uint16_t poly_count;
 SHPoly polys[SH_POLYS];
 color_t fg,bg1,bg2;
 float zoom,tilt,pan;
 uint16_t view_rotation;
} SHApp;
#define sh_font_small np_font_small
#define sh_font_body np_font_body
#define sh_font_title np_font_title
#define sh_font_big np_font_title
void sh_prepare(SHApp *a);
void sh_draw(void *ctx);
#endif
