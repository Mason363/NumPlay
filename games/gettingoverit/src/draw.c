/* Getting Over It 2x strip renderer: live RLE mountain tiles, dynamic sky/space, pot, cat head, and hammer. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "data.h"
#include "draw.h"
#include "game.h"
#include "res.h"

static void draw_thick_line(int x0, int y0, int x1, int y1, int rad, color_t col) {
  int dx = x1 - x0, dy = y1 - y0;
  int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
  int steps = adx > ady ? adx : ady;
  if (steps == 0) {
    gfx_fill(x0 - rad, y0 - rad, rad * 2 + 1, rad * 2 + 1, col);
    return;
  }
  if (steps > 200) steps = 200;
  for (int i = 0; i <= steps; i++) {
    int px = x0 + (dx * i) / steps;
    int py = y0 + (dy * i) / steps;
    if (py + rad >= gfx_y0 && py - rad < gfx_y1) {
      gfx_fill(px - rad, py - rad, rad * 2 + 1, rad * 2 + 1, col);
    }
  }
}

void draw_spr(int spr, int x, int y) {
  SprInfo si;
  res_spr_info(spr, &si);
  int dx = x + si.ox, dy = y + si.oy;
  int y0 = dy > gfx_y0 ? dy : gfx_y0;
  int y1 = dy + si.h < gfx_y1 ? dy + si.h : gfx_y1;
  int x0 = dx > 0 ? dx : 0;
  int x1 = dx + si.w < SCREEN_W ? dx + si.w : SCREEN_W;
  if (y0 >= y1 || x0 >= x1) return;
  const uint8_t *pal = res_spr_pal(spr);
  const uint8_t *px = res_spr_px(spr);
  bool opaque = (si.flags & 1) != 0;
  bool wide = (si.flags & 2) != 0;
  for (int yy = y0; yy < y1; yy++) {
    uint32_t row = (uint32_t)(yy - dy) * si.w;
    color_t *d = gfx_buf + (yy - gfx_y0) * SCREEN_W;
    for (int xx = x0; xx < x1; xx++) {
      uint32_t at = row + (uint32_t)(xx - dx);
      unsigned k = wide ? px[at] : ((px[at >> 1] >> ((at & 1) * 4)) & 15u);
      if (k || opaque) d[xx] = res_u16(pal + k * 2);
    }
  }
}

/* Rotate a small sprite (Hammer steel head) cleanly into the strip buffer */
static void draw_spr_rot(int spr, int cx, int cy, float ang) {
  SprInfo si;
  res_spr_info(spr, &si);
  float c = cosf(ang), s = sinf(ang);
  int rad = (si.w > si.h ? si.w : si.h) + 2;
  int y0 = cy - rad > gfx_y0 ? cy - rad : gfx_y0;
  int y1 = cy + rad < gfx_y1 ? cy + rad : gfx_y1;
  int x0 = cx - rad > 0 ? cx - rad : 0;
  int x1 = cx + rad < SCREEN_W ? cx + rad : SCREEN_W;
  if (y0 >= y1 || x0 >= x1) return;
  const uint8_t *pal = res_spr_pal(spr);
  const uint8_t *px = res_spr_px(spr);
  float hw = si.w * 0.5f, hh = si.h * 0.5f;
  for (int yy = y0; yy < y1; yy++) {
    float dy = (float)(yy - cy);
    color_t *d = gfx_buf + (yy - gfx_y0) * SCREEN_W;
    for (int xx = x0; xx < x1; xx++) {
      float dx = (float)(xx - cx);
      int sx = (int)floorf(dx * c + dy * s + hw);
      int sy = (int)floorf(-dx * s + dy * c + hh);
      if ((unsigned)sx < si.w && (unsigned)sy < si.h) {
        uint32_t at = (uint32_t)sy * si.w + (uint32_t)sx;
        unsigned k = (px[at >> 1] >> ((at & 1) * 4)) & 15u;
        if (k) d[xx] = res_u16(pal + k * 2);
      }
    }
  }
}

/* Decode one RLE mountain tile (116x86) straight into the strip buffer at 2x scale (232x172)! */
static void draw_rle_tile_2x(int tid, int sx0, int sy0) {
  int tw2 = GOI_TILE_W * 2;
  int th2 = GOI_TILE_H * 2;
  if (sx0 + tw2 <= 0 || sx0 >= SCREEN_W || sy0 + th2 <= gfx_y0 || sy0 >= gfx_y1) return;

  const uint8_t *tp = res_tile_ptr(tid);
  if (!tp) return;
  uint16_t pal[16];
  for (int i = 0; i < 16; i++) pal[i] = res_u16(tp + i * 2);
  const uint8_t *row_tbl = tp + 32 + GOI_MASK_BPR * GOI_TILE_H;
  const uint8_t *rle = row_tbl + GOI_TILE_H * 2;

  int y0 = sy0 > gfx_y0 ? sy0 : gfx_y0;
  int y1 = sy0 + th2 < gfx_y1 ? sy0 + th2 : gfx_y1;

  for (int yy = y0; yy < y1; yy++) {
    int py = (yy - sy0) >> 1;
    const uint8_t *p = rle + res_u16(row_tbl + py * 2);
    color_t *d = gfx_buf + (yy - gfx_y0) * SCREEN_W;
    int tx = 0;
    while (tx < GOI_TILE_W) {
      uint8_t b = *p++;
      int run = (b >> 4) + 1;
      uint8_t k = b & 15;
      if (k) {
        color_t col = pal[k];
        int dx0 = sx0 + tx * 2;
        int dx1 = dx0 + run * 2;
        if (dx0 < 0) dx0 = 0;
        if (dx1 > SCREEN_W) dx1 = SCREEN_W;
        for (int xx = dx0; xx < dx1; xx++) d[xx] = col;
      }
      tx += run;
    }
  }
}

static void draw_sky(void) {
  /* Exact Scratch stage fade: (250,250,250) until camY = 9450, then darkens to black by 12450
     (brightness = 315 - camY / 30), with no blue tint. */
  float sy_sc = goi.cam_y * 4.0f;
  float bright = 1.0f;
  if (sy_sc > 9450.0f) {
    bright = 1.0f - (sy_sc - 9450.0f) / 3000.0f;
    if (bright < 0.0f) bright = 0.0f;
  }
  int v = (int)(250.0f * bright);
  color_t sky = (color_t)(((v & 0xF8) << 8) | ((v & 0xFC) << 3) | (v >> 3));
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, sky);

  /* Overlay original transparent Scratch star parallax once darkened near space */
  if (sy_sc > 10600.0f) {
    int bg_spr = (sy_sc > 12000.0f) ? SPR_BG_3 : SPR_BG_2;
    SprInfo si;
    res_spr_info(bg_spr, &si);
    const uint8_t *pal_b = res_spr_pal(bg_spr);
    const uint8_t *px = res_spr_px(bg_spr);
    color_t pal[32];
    int nc = si.ncolors < 32 ? si.ncolors : 32;
    for (int i = 0; i < nc; i++) pal[i] = res_u16(pal_b + i * 2);
    int ox = ((int)floorf(goi.cam_x * 0.15f) % si.w + si.w) % si.w;
    int oy = ((int)floorf(-goi.cam_y * 0.15f) % si.h + si.h) % si.h;
    for (int y = gfx_y0; y < gfx_y1; y++) {
      int sy = ((y >> 1) + oy) % si.h;
      const uint8_t *src = px + sy * si.w;
      color_t *dst = gfx_buf + (y - gfx_y0) * SCREEN_W;
      for (int x = 0; x < si.w && x * 2 + 1 < SCREEN_W; x++) {
        uint8_t cidx = src[(x + ox) % si.w];
        if (cidx == 0) continue;
        color_t c = pal[cidx];
        dst[x * 2] = c;
        dst[x * 2 + 1] = c;
      }
    }
  }
}

void draw_world(bool show_hud) {
  draw_sky();

  /* World-to-screen mapping (2x scale: 1 tile px = 2 screen px, Y flipped upward -> downward) */
  int cam_sx = (int)roundf(goi.cam_x * 2.0f) - SCREEN_W / 2;
  int cam_sy = (int)roundf(goi.cam_y * 2.0f) + SCREEN_H / 2;

  /* Base water line under mountain foot (y <= 8) so base never sits in an empty white void */
  int water_sy = cam_sy - 16;
  if (water_sy < SCREEN_H) {
    gfx_fill(0, water_sy, SCREEN_W, SCREEN_H - water_sy, 0x3C3B);
    gfx_fill(0, water_sy, SCREEN_W, 2, 0x7E9F);
  }

  /* 1. Draw all visible RLE mountain tiles (at most 3x3 tiles on screen!) */
  int gx0 = (int)floorf((goi.cam_x - 84.0f) / (float)GOI_TILE_W);
  int gx1 = (int)floorf((goi.cam_x + 84.0f) / (float)GOI_TILE_W);
  int gy0 = (int)floorf((goi.cam_y - 64.0f) / (float)GOI_TILE_H);
  int gy1 = (int)floorf((goi.cam_y + 64.0f) / (float)GOI_TILE_H);
  for (int gy = gy0; gy <= gy1; gy++) {
    for (int gx = gx0; gx <= gx1; gx++) {
      int tid = res_grid_tile(gx, gy);
      if (tid < 0) continue;
      int sx = gx * GOI_TILE_W * 2 - cam_sx;
      int sy = cam_sy - (gy + 1) * GOI_TILE_H * 2;
      draw_rle_tile_2x(tid, sx, sy);
    }
  }

  /* 2. Draw Player (Pot + Cat Head + Dynamic Arms + Sledgehammer!) */
  int psx = (int)roundf(goi.px * 2.0f) - cam_sx;
  int psy = cam_sy - (int)roundf(goi.py * 2.0f);
  int hsx = (int)roundf(goi.hx * 2.0f) - cam_sx;
  int hsy = cam_sy - (int)roundf(goi.hy * 2.0f);

  /* Pot & body */
  draw_spr(SPR_POT, psx, psy + 3);
  /* Cat head (changes expression when gripping/straining) */
  int hspr = goi.facing_left ? SPR_HEAD_L : (goi.gripped ? SPR_HEAD_R2 : SPR_HEAD_R);
  draw_spr(hspr, psx, psy - 10);

  /* Hammer shaft (grip point partway from pot to hammer head) */
  int gx_s = psx + (hsx - psx) / 5;
  int gy_s = psy - 6 + (hsy - (psy - 6)) / 5;
  /* Cat arms holding hammer handle */
  draw_thick_line(psx - 5, psy - 8, gx_s, gy_s, 1, 0xFC80);
  draw_thick_line(psx + 5, psy - 8, gx_s + (hsx - gx_s) / 4, gy_s + (hsy - gy_s) / 4, 1, 0xFC80);
  /* Hammer wooden shaft with dark outline */
  draw_thick_line(gx_s, gy_s, hsx, hsy, 2, 0x2945);
  draw_thick_line(gx_s, gy_s, hsx, hsy, 1, 0xFEE0);
  /* Rotated original steel hammer head */
  float disp_ang = atan2f((float)(hsy - gy_s), (float)(hsx - gx_s));
  draw_spr_rot(SPR_HAMMER_HEAD, hsx, hsy, disp_ang);

  /* 3. Rock contact sparks */
  for (int i = 0; i < 12; i++) {
    if (goi.sparks[i].ttl > 0) {
      int spx = (int)roundf(goi.sparks[i].x * 2.0f) - cam_sx;
      int spy = cam_sy - (int)roundf(goi.sparks[i].y * 2.0f);
      gfx_fill(spx - 1, spy - 1, 3, 3, (goi.sparks[i].ttl & 2) ? 0xFFFF : 0xFFE0);
    }
  }

  if (!show_hud) return;

  /* 4. Top HUD Bar: Speedrun Clock + Altitude % + Falls */
  if (gfx_y0 < 20) {
    gfx_fill_alpha(0, 0, SCREEN_W, 18, 0x1082, 200);
    uint32_t sec = goi.run_ms / 1000u;
    uint32_t tenth = (goi.run_ms / 100u) % 10u;
    char buf[32];
    snprintf(buf, sizeof buf, "%02u:%02u.%u", (unsigned)(sec / 60u), (unsigned)(sec % 60u), (unsigned)tenth);
    gfx_text(&np_font_small, 8, 13, buf, 0xFFFF, 256);

    int pct = game_altitude_pct();
    gfx_rrect(86, 5, 108, 8, 3, 0x2945, 256);
    if (pct > 0) gfx_fill(87, 6, (pct * 106) / 100, 6, goi.won ? 0xFFE0 : 0x3FE6);
    snprintf(buf, sizeof buf, "%d%%", pct);
    gfx_text(&np_font_small, 200, 13, buf, 0xFFE0, 256);

    snprintf(buf, sizeof buf, "FALLS %u", (unsigned)goi.falls);
    gfx_text_right(&np_font_small, SCREEN_W - 8, 13, buf, 0xCE79, 256);
  }

  /* 5. Always-visible unabbreviated Controls Bar */
  if (gfx_y1 > SCREEN_H - 15) {
    gfx_fill_alpha(0, SCREEN_H - 13, SCREEN_W, 13, 0x1082, 215);
    gfx_text_center(&np_font_small, SCREEN_W / 2, SCREEN_H - 2,
                    "L/R swing  U/D reach  Shift slow  Back pause", 0xCE79, 256);
  }
}
