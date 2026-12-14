#include "draw.h"
#include "plat.h"
#include "res.h"
#include "ui.h"
#include <stdio.h>

#define BAND_H 24
static uint16_t s_band[SCR_W * BAND_H];

static uint16_t rgb(int r, int g, int b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static void draw_cube_sprite(uint16_t *band, int by, int bh, int cx, int cy, uint8_t skin, uint8_t angle, bool crowned) {
  int si = skin % PIO_SKIN_COUNT;
  int dir = ((int)angle + 16) >> 5;
  dir &= 7;
  res_blit_band(band, by, bh, SPR_CUBE_0_0 + si * 8 + dir, cx, cy);
  if (crowned) {
    res_blit_band(band, by, bh, SPR_CROWN, cx, cy - 12);
  }
}

static void draw_arena_band(const Game *g, int by, int bh) {
  const uint16_t col_void  = rgb(45, 51, 49);    /* official #2d3331 */
  const uint16_t col_paper = rgb(242, 250, 247); /* crisp bright paper */
  const uint16_t col_grid  = rgb(218, 232, 227); /* subtle gridline */
  const uint16_t col_edge  = rgb(215, 70, 75);   /* red arena border lip */

  /* Fast zero-division cell-span rendering into the 24-px band! */
  int wy0 = g->cam_y + by;
  for (int row = 0; row < bh; row++) {
    int wy = wy0 + row;
    uint16_t *dst = s_band + row * SCR_W;
    if (wy < 0 || wy >= PIO_WORLD_PX) {
      for (int sx = 0; sx < SCR_W; sx++) dst[sx] = col_void;
      continue;
    }
    int gy = wy / PIO_CELL_PX;
    int cy_in = wy - gy * PIO_CELL_PX;
    int row_base = gy * PIO_GRID_N;
    int below_base = (gy + 1 < PIO_GRID_N) ? (gy + 1) * PIO_GRID_N : row_base;
    bool is_lip_row = (cy_in >= PIO_CELL_PX - 2);
    bool is_grid_row = (cy_in == 0);

    int sx = 0;
    int wx = g->cam_x;
    if (wx < 0) {
      int n = -wx;
      if (n > SCR_W) n = SCR_W;
      for (; sx < n; sx++) dst[sx] = col_void;
      wx = 0;
    }
    int gx = wx / PIO_CELL_PX;
    int cx_in = wx - gx * PIO_CELL_PX;
    while (sx < SCR_W && gx < PIO_GRID_N) {
      int span = PIO_CELL_PX - cx_in;
      if (sx + span > SCR_W) span = SCR_W - sx;
      int ci = row_base + gx;
      uint8_t ow = g->owner[ci];
      if (ow == 255) {
        uint16_t c = (gy > 0 && cy_in < 3 && g->owner[ci - PIO_GRID_N] != 255) ? col_edge : col_void;
        for (int k = 0; k < span; k++) dst[sx + k] = c;
      } else {
        uint8_t tr = g->trail[ci];
        if (tr >= 1 && tr <= PIO_MAX_PLAYERS) {
          uint16_t c = PIO_SKINS[g->pl[tr - 1].skin].trail;
          for (int k = 0; k < span; k++) dst[sx + k] = c;
        } else if (ow >= 1 && ow <= PIO_MAX_PLAYERS) {
          const SkinPalette *sp = &PIO_SKINS[g->pl[ow - 1].skin];
          uint16_t c = (is_lip_row && g->owner[below_base + gx] != ow) ? sp->side : sp->top;
          for (int k = 0; k < span; k++) dst[sx + k] = c;
        } else if (is_grid_row) {
          for (int k = 0; k < span; k++) dst[sx + k] = col_grid;
        } else {
          if (cx_in == 0) {
            dst[sx] = col_grid;
            for (int k = 1; k < span; k++) dst[sx + k] = col_paper;
          } else {
            for (int k = 0; k < span; k++) dst[sx + k] = col_paper;
          }
        }
      }
      sx += span;
      gx++;
      cx_in = 0;
    }
    for (; sx < SCR_W; sx++) dst[sx] = col_void;
  }

  /* Confetti bursts */
  for (int i = 0; i < PIO_MAX_CONF; i++) {
    if (g->conf[i].life > 0) {
      int sx = (g->conf[i].x >> 8) - g->cam_x;
      int sy = (g->conf[i].y >> 8) - g->cam_y;
      ui_fill_band(s_band, by, bh, sx, sy, 3, 3, g->conf[i].col);
    }
  }

  /* Draw alive 3D block runners */
  for (int i = PIO_MAX_PLAYERS - 1; i >= 0; i--) {
    const Runner *r = &g->pl[i];
    if (!r->alive) continue;
    int sx = (r->x >> 8) - g->cam_x;
    int sy = (r->y >> 8) - g->cam_y;
    if (sx < -20 || sx > SCR_W + 20 || sy < by - 24 || sy > by + bh + 20) continue;
    draw_cube_sprite(s_band, by, bh, sx, sy, r->skin, r->angle, i == g->crown_idx);
  }
}

static uint16_t contrast_ink(uint16_t bg) {
  int r = ((bg >> 11) & 31) << 3;
  int g = ((bg >> 5) & 63) << 2;
  int b = (bg & 31) << 3;
  int lum = (r * 299 + g * 587 + b * 114) / 1000;
  return (lum > 128) ? rgb(18, 22, 28) : 0xFFFF;
}

static void draw_hud_band(const Game *g, int by, int bh) {
  const Runner *p = &g->pl[0];
  const SkinPalette *psp = &PIO_SKINS[p->skin];

  /* Top-left: colored % badge with 3D bottom lip */
  if (by < 40) {
    ui_pill_band(s_band, by, bh, 6, 8, 92, 26, psp->side, psp->side);
    ui_pill_band(s_band, by, bh, 6, 5, 92, 26, psp->top, 0xFFFF);
    char pct[16];
    snprintf(pct, sizeof(pct), "%u.%u%%", p->pct10 / 10, p->pct10 % 10);
    ui_text_center(s_band, by, bh, 52, 11, pct, contrast_ink(psp->top), 2);
    if (p->kills > 0) {
      char kl[14];
      snprintf(kl, sizeof(kl), "KILLS:%u", p->kills);
      ui_pill_band(s_band, by, bh, 102, 8, 56, 16, rgb(34, 40, 44), psp->top);
      ui_text_center(s_band, by, bh, 130, 13, kl, rgb(255, 235, 70), 1);
    }
  }

  /* Top-right: stacked colored player pills with contrast-aware ink */
  if (by < 78) {
    for (int i = 0; i < g->leader_count; i++) {
      const Runner *lr = &g->pl[g->leader_order[i]];
      const SkinPalette *lsp = &PIO_SKINS[lr->skin];
      int ry = 6 + i * 13;
      ui_pill_band(s_band, by, bh, 218, ry, 96, 11, lsp->top, lr->is_player ? 0xFFFF : lsp->side);
      char row[20];
      snprintf(row, sizeof(row), "%-4s %3u.%u%%", lr->name, lr->pct10 / 10, lr->pct10 % 10);
      ui_text_band(s_band, by, bh, 223, ry + 2, row, contrast_ink(lsp->top), 1);
    }
  }

  /* Kill / Event Banner */
  if (g->banner_t > 0 && by < 84) {
    int bw = ui_text_w(g->banner_txt, 1) + 22;
    ui_pill_band(s_band, by, bh, 160 - bw / 2, 46, bw, 18, rgb(30, 36, 40), g->banner_col);
    ui_text_center(s_band, by, bh, 160, 52, g->banner_txt, g->banner_col, 1);
  }

  /* Bottom-right: High-contrast Circular Territory Minimap */
  int my0 = 174;
  if (by + bh > my0 - 4) {
    int mx0 = 270, msz = 44;
    int rcx = mx0 + msz / 2, rcy = my0 + msz / 2;
    int r_in2 = (msz / 2) * (msz / 2);
    int r_out2 = (msz / 2 + 2) * (msz / 2 + 2);
    int y0 = (my0 - 2) < by ? by : (my0 - 2);
    int y1 = my0 + msz + 2;
    if (y1 > by + bh) y1 = by + bh;
    for (int sy = y0; sy < y1; sy++) {
      int dy = sy - rcy, dy2 = dy * dy;
      int gy = ((sy - my0) * PIO_GRID_N) / msz;
      uint16_t *dst = s_band + (sy - by) * SCR_W;
      for (int dx = -2; dx < msz + 2; dx++) {
        int sx = mx0 + dx;
        if (sx < 0 || sx >= SCR_W) continue;
        int ddx = sx - rcx;
        int d2 = ddx * ddx + dy2;
        if (d2 > r_out2) continue;
        if (d2 >= r_in2) { dst[sx] = rgb(28, 34, 38); continue; }
        if (dx >= 0 && dx < msz && gy >= 0 && gy < PIO_GRID_N) {
          int gx = (dx * PIO_GRID_N) / msz;
          uint8_t ow = g->owner[gy * PIO_GRID_N + gx];
          if (ow >= 1 && ow <= PIO_MAX_PLAYERS) dst[sx] = PIO_SKINS[g->pl[ow - 1].skin].top;
          else if (ow != 255) dst[sx] = rgb(252, 255, 254);
          else dst[sx] = rgb(195, 210, 206);
        }
      }
    }
    int px = mx0 + (((p->x >> 8) * msz) / PIO_WORLD_PX);
    int py = my0 + (((p->y >> 8) * msz) / PIO_WORLD_PX);
    ui_fill_band(s_band, by, bh, px - 2, py - 2, 5, 5, rgb(18, 22, 26));
    ui_fill_band(s_band, by, bh, px - 1, py - 1, 3, 3, 0xFFFF);
  }

  /* Always-visible Controls Key Line */
  if (by + bh > 224) {
    ui_pill_band(s_band, by, bh, 12, 224, 296, 13, rgb(34, 40, 44), psp->top);
    ui_text_center(s_band, by, bh, 160, 227, "ARROWS / 8462 STEER   CLOSE LOOPS   BACK PAUSE", rgb(235, 248, 242), 1);
  }
}

static void draw_title_band(const Game *g, int by, int bh) {
  draw_arena_band(g, by, bh);

  /* Paper.io 2 Logo + Mascot Cube directly on bright paper grid */
  res_blit_band(s_band, by, bh, SPR_LOGO, 160, 42);
  res_blit_band(s_band, by, bh, SPR_MASCOT, 44, 146);

  /* Selected skin mini-preview on right flank */
  ui_pill_band(s_band, by, bh, 248, 120, 58, 54, rgb(255, 255, 255), PIO_SKINS[g->skin_cur].top);
  draw_cube_sprite(s_band, by, bh, 277, 142, g->skin_cur, (uint8_t)(g->tick * 2), true);
  ui_text_center(s_band, by, bh, 277, 162, PIO_SKINS[g->skin_cur].name, rgb(42, 48, 52), 1);

  static const char *ITEMS[4] = {
    "PLAY", "SKINS", "HOW TO PLAY", "CREDITS"
  };
  for (int i = 0; i < 4; i++) {
    int y = 94 + i * 26;
    bool sel = (g->menu_cur == i);
    uint16_t shadow = sel ? rgb(195, 185, 45) : rgb(180, 195, 190);
    uint16_t fill   = sel ? rgb(250, 252, 91) : rgb(255, 255, 255);
    uint16_t border = sel ? rgb(86, 161, 48)  : rgb(140, 165, 155);
    uint16_t txt    = sel ? rgb(56, 98, 28)   : rgb(45, 55, 52);
    ui_pill_band(s_band, by, bh, 88, y + 2, 144, 21, shadow, border);
    ui_pill_band(s_band, by, bh, 88, y,     144, 21, fill, border);
    ui_text_center(s_band, by, bh, 160, y + 7, ITEMS[i], txt, 1);
  }

  char stats[48];
  snprintf(stats, sizeof(stats), "BEST: %lu.%lu%%   WINS: %lu   KILLS: %lu",
           (unsigned long)(g->save.best_pct10 / 10), (unsigned long)(g->save.best_pct10 % 10),
           (unsigned long)g->save.victories, (unsigned long)g->save.total_kills);
  ui_pill_band(s_band, by, bh, 34, 202, 252, 16, rgb(255, 255, 255), rgb(125, 200, 105));
  ui_text_center(s_band, by, bh, 160, 207, stats, rgb(45, 75, 42), 1);

  ui_fill_band(s_band, by, bh, 0, 224, SCR_W, 16, rgb(34, 40, 44));
  ui_text_center(s_band, by, bh, 160, 229, "ARROWS PICK   OK SELECT   HOME QUIT", rgb(215, 235, 225), 1);
}

static void draw_skins_band(const Game *g, int by, int bh) {
  ui_fill_band(s_band, by, bh, 0, 0, SCR_W, SCR_H, rgb(240, 248, 245));
  ui_fill_band(s_band, by, bh, 0, 0, SCR_W, 24, rgb(34, 40, 44));
  ui_text_center(s_band, by, bh, 160, 8, "PAPER.IO 2 SKINS", rgb(255, 230, 60), 1);

  for (int i = 0; i < PIO_SKIN_COUNT; i++) {
    int col = i & 3;
    int row = i >> 2;
    int x = 14 + col * 74;
    int y = 42 + row * 78;
    bool sel = (g->skin_cur == i);
    if (sel) {
      ui_pill_band(s_band, by, bh, x - 3, y - 3, 74, 72, rgb(46, 155, 38), rgb(250, 235, 60));
    }
    ui_pill_band(s_band, by, bh, x, y, 68, 66,
                 sel ? rgb(255, 252, 185) : rgb(255, 255, 255),
                 sel ? rgb(46, 155, 38) : rgb(185, 200, 195));
    /* Mini territory swatch + 3D cube avatar */
    ui_fill_band(s_band, by, bh, x + 10, y + 10, 48, 30, PIO_SKINS[i].trail);
    draw_cube_sprite(s_band, by, bh, x + 34, y + 28, (uint8_t)i, (uint8_t)(sel ? (g->tick * 2) : 32), sel);
    ui_text_center(s_band, by, bh, x + 34, y + 50, PIO_SKINS[i].name, rgb(34, 40, 44), 1);
  }

  ui_fill_band(s_band, by, bh, 0, 214, SCR_W, 26, rgb(34, 40, 44));
  ui_text_center(s_band, by, bh, 160, 223, "ARROWS PICK SKIN   OK EQUIP & BACK", rgb(215, 230, 225), 1);
}

static void draw_pause_band(const Game *g, int by, int bh) {
  draw_arena_band(g, by, bh);
  ui_pill_band(s_band, by, bh, 76, 46, 168, 140, rgb(34, 40, 44), rgb(250, 224, 52));
  ui_text_center(s_band, by, bh, 160, 56, "PAUSED", rgb(250, 224, 52), 2);
  static const char *opts[4] = { "RESUME", "HOW TO PLAY", "CREDITS", "MAIN MENU" };
  for (int i = 0; i < 4; i++) {
    bool sel = (g->pause_cur == i);
    ui_pill_band(s_band, by, bh, 96, 82 + i * 24, 128, 19,
                 sel ? rgb(250, 224, 52) : rgb(55, 65, 70), rgb(255, 255, 255));
    ui_text_center(s_band, by, bh, 160, 88 + i * 24, opts[i], sel ? rgb(30, 45, 22) : rgb(245, 250, 248), 1);
  }
  ui_fill_band(s_band, by, bh, 0, 220, SCR_W, 20, rgb(34, 40, 44));
  ui_text_center(s_band, by, bh, 160, 226, "ARROWS PICK  OK SELECT  BACK RESUME", rgb(225, 238, 232), 1);
}

static void draw_confirm_quit_band(const Game *g, int by, int bh) {
  draw_arena_band(g, by, bh);
  ui_pill_band(s_band, by, bh, 66, 78, 188, 84, rgb(34, 40, 44), rgb(235, 80, 85));
  ui_text_center(s_band, by, bh, 160, 92, "QUIT THIS ROUND?", 0xFFFF, 1);
  static const char *opts[2] = { "CANCEL", "QUIT" };
  for (int i = 0; i < 2; i++) {
    bool sel = (g->confirm_cur == i);
    int bx = (i == 0) ? 84 : 168;
    ui_pill_band(s_band, by, bh, bx, 122, 68, 22,
                 sel ? (i == 1 ? rgb(225, 70, 75) : rgb(250, 224, 52)) : rgb(55, 65, 70),
                 0xFFFF);
    ui_text_center(s_band, by, bh, bx + 34, 129, opts[i], sel ? rgb(26, 36, 22) : 0xFFFF, 1);
  }
  ui_fill_band(s_band, by, bh, 0, 220, SCR_W, 20, rgb(34, 40, 44));
  ui_text_center(s_band, by, bh, 160, 226, "ARROWS PICK  OK SELECT  BACK CANCEL", rgb(225, 238, 232), 1);
}

static void draw_end_band(const Game *g, int by, int bh, bool victory) {
  draw_arena_band(g, by, bh);
  ui_pill_band(s_band, by, bh, 38, 24, 244, 186, rgb(34, 40, 44), victory ? rgb(255, 224, 40) : rgb(235, 80, 85));
  if (victory) res_blit_band(s_band, by, bh, SPR_CROWN, 160, 42);
  ui_text_center(s_band, by, bh, 160, 54, victory ? "100% VICTORY!" : "GAME OVER",
                 victory ? rgb(255, 230, 60) : rgb(255, 105, 105), 2);

  char line1[32], line2[36], line3[36], line4[36];
  snprintf(line1, sizeof(line1), victory ? "ARENA CONQUERED!" : "BY %s", g->killed_by);
  snprintf(line2, sizeof(line2), "CLAIMED: %u.%u%%   KILLS: %u", g->final_pct10 / 10, g->final_pct10 % 10, g->final_kills);
  snprintf(line3, sizeof(line3), "TIME: %02lu:%02lu", (unsigned long)(g->final_secs / 60u), (unsigned long)(g->final_secs % 60u));
  snprintf(line4, sizeof(line4), "BEST: %lu.%lu%%   WINS: %lu",
           (unsigned long)(g->save.best_pct10 / 10), (unsigned long)(g->save.best_pct10 % 10),
           (unsigned long)g->save.victories);
  ui_text_center(s_band, by, bh, 160, 82, line1, rgb(255, 200, 110), 1);
  ui_text_center(s_band, by, bh, 160, 102, line2, rgb(120, 245, 155), 1);
  ui_text_center(s_band, by, bh, 160, 118, line3, rgb(140, 225, 255), 1);
  ui_text_center(s_band, by, bh, 160, 134, line4, rgb(255, 230, 70), 1);

  ui_pill_band(s_band, by, bh, 82, 164, 156, 22, rgb(250, 224, 52), rgb(70, 180, 50));
  ui_text_center(s_band, by, bh, 160, 171, "OK PLAY AGAIN  BACK MENU", rgb(30, 45, 22), 1);
}

static void draw_howto_band(const Game *g, int by, int bh) {
  (void)g;
  ui_fill_band(s_band, by, bh, 0, 0, SCR_W, SCR_H, rgb(240, 248, 245));
  ui_pill_band(s_band, by, bh, 18, 16, 284, 206, rgb(34, 40, 44), rgb(80, 210, 95));
  ui_text_center(s_band, by, bh, 160, 26, "HOW TO PLAY", rgb(255, 230, 60), 2);
  ui_text_band(s_band, by, bh, 26, 56, "ARROWS/8462 : CURVE SMOOTHLY 360 DEG", rgb(245, 250, 248), 1);
  ui_text_band(s_band, by, bh, 26, 74, "LEAVE HOME  : DRAW YOUR PAPER TRAIL", rgb(130, 245, 160), 1);
  ui_text_band(s_band, by, bh, 26, 92, "RETURN HOME : FLOOD-FILL & CLAIM TURF", rgb(255, 230, 70), 1);
  ui_text_band(s_band, by, bh, 26, 110, "CUT RIVALS  : CROSS ENEMY TRAILS TO KO", rgb(110, 230, 255), 1);
  ui_text_band(s_band, by, bh, 26, 128, "PROTECT TAIL: DON'T LET FOES CUT YOURS", rgb(255, 130, 130), 1);
  ui_text_band(s_band, by, bh, 26, 146, "GOAL        : CONQUER 100% OF THE MAP!", rgb(255, 220, 60), 1);
  ui_text_center(s_band, by, bh, 160, 194, "PRESS OK OR BACK TO RETURN", rgb(255, 230, 60), 1);
}

static void draw_credits_band(const Game *g, int by, int bh) {
  (void)g;
  ui_fill_band(s_band, by, bh, 0, 0, SCR_W, SCR_H, rgb(240, 248, 245));
  ui_pill_band(s_band, by, bh, 18, 22, 284, 194, rgb(34, 40, 44), rgb(250, 224, 52));
  ui_text_center(s_band, by, bh, 160, 34, "CREDITS", rgb(250, 224, 52), 2);
  ui_text_center(s_band, by, bh, 160, 68, "INSPIRED BY PAPER.IO 2 BY VOODOO.", rgb(245, 250, 248), 1);
  ui_text_center(s_band, by, bh, 160, 84, "NOT AFFILIATED WITH THEM.", rgb(200, 215, 210), 1);
  ui_text_center(s_band, by, bh, 160, 110, "LOGO, MASCOT AND CROWN FROM", rgb(175, 200, 190), 1);
  ui_text_center(s_band, by, bh, 160, 124, "PAPER.IO 2 WEB ASSETS.", rgb(175, 200, 190), 1);
  ui_text_center(s_band, by, bh, 160, 154, "MADE AS PART OF NUMPLAY", rgb(130, 245, 160), 1);
  ui_text_center(s_band, by, bh, 160, 190, "PRESS OK OR BACK TO RETURN", rgb(250, 224, 52), 1);
}

void draw_frame(const Game *g) {
  for (int by = 0; by < SCR_H; by += BAND_H) {
    switch (g->screen) {
      case SCR_TITLE:        draw_title_band(g, by, BAND_H); break;
      case SCR_SKINS:        draw_skins_band(g, by, BAND_H); break;
      case SCR_PLAY:         draw_arena_band(g, by, BAND_H); draw_hud_band(g, by, BAND_H); break;
      case SCR_PAUSE:        draw_pause_band(g, by, BAND_H); break;
      case SCR_CONFIRM_QUIT: draw_confirm_quit_band(g, by, BAND_H); break;
      case SCR_GAMEOVER:     draw_end_band(g, by, BAND_H, false); break;
      case SCR_VICTORY:      draw_end_band(g, by, BAND_H, true); break;
      case SCR_HOWTO:        draw_howto_band(g, by, BAND_H); break;
      case SCR_CREDITS:      draw_credits_band(g, by, BAND_H); break;
    }
    plat_push_rect(0, by, SCR_W, BAND_H, s_band);
  }
}
