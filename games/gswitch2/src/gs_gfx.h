/* G-Switch 2: 320x240 RGB565 Banded Software Renderer (15.4 KB RAM) */
#ifndef GS_GFX_H
#define GS_GFX_H

#include "gswitch2_types.h"
#include "assets/gs_font_data.h"

#define GS_RGB565(r, g, b) \
    ((uint16_t)((((r) & 0xF8u) << 8) | (((g) & 0xFCu) << 3) | ((b) >> 3)))

typedef enum {
    GS_ALIGN_LEFT = 0,
    GS_ALIGN_CENTER,
    GS_ALIGN_RIGHT
} GsTextAlign;

typedef struct {
    int       y0;
    int       y1;
    uint16_t *pixels;
} GsBand;

/* Band frame orchestration */
void gs_gfx_begin_band(GsBand *band, int y0);
void gs_gfx_end_band(const GsBand *band);

/* Primitives */
void gs_gfx_clear(const GsBand *b, uint16_t color);
void gs_gfx_fill_rect(const GsBand *b, int x, int y, int w, int h, uint16_t color);
void gs_gfx_fill_rect_alpha(const GsBand *b, int x, int y, int w, int h, uint16_t color, uint8_t alpha32);
void gs_gfx_draw_rect_outline(const GsBand *b, int x, int y, int w, int h, uint16_t color);
void gs_gfx_fill_slanted_rect(const GsBand *b, int x, int y, int w, int h, int slant_left, int slant_right,
                              uint16_t fill_col, uint16_t border_col, uint8_t alpha32);
void gs_gfx_apply_tint(const GsBand *b, uint16_t color, uint8_t alpha32);

/* Sprites (direct from Flash) */
void gs_gfx_draw_rle(const GsBand *b, const GsRleSprite *spr, int dst_x, int dst_y);
void gs_gfx_draw_alpha_rle(const GsBand *b, const GsAlphaRleSprite *spr, int dst_x, int dst_y, uint8_t mul_alpha32);
void gs_gfx_draw_rle_rot(const GsBand *b, const GsRleSprite *spr, int dst_x, int dst_y, uint16_t angle_deg);
void gs_gfx_draw_tile_18(const GsBand *b, int frame_idx, int dst_x, int dst_y, uint16_t angle_deg, uint8_t alpha32);
void gs_gfx_draw_player(const GsBand *b, uint8_t char_id, uint8_t frame_idx,
                        int dst_x, int dst_y, float angle_deg, bool flip_y, uint8_t alpha32);

/* Procedural title wheel matching floor.png */
void gs_gfx_draw_menu_wheel(const GsBand *b, float wheel_angle_deg, int cx, int cy, int r_outer, int r_inner);

/* Bitmap text rendering (supports '\n' multiline) */
int  gs_gfx_text_width(const GsFont *font, const char *text);
void gs_gfx_draw_text(const GsBand *b, const GsFont *font, const char *text,
                      int x, int y, int max_w, GsTextAlign align,
                      uint16_t color, bool shadow, uint16_t shadow_col);

/* Number formatting helpers (zero stdio) */
void gs_fmt_int(char *buf, int val);
void gs_fmt_float2(char *buf, float val);
void gs_fmt_time(char *buf, float seconds);
/* tmpl with its first %s filled by a, the second by b, into out (size bytes) */
void gs_fmt_fill(char *out, int size, const char *tmpl, const char *a, const char *b);

#endif /* GS_GFX_H */
