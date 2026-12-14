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

static void draw_googly_eyes(uint16_t *band, int by, int bh, int hx, int hy,
                             uint8_t angle, uint8_t target_ang, int tier) {
  /* Crisp smooth round Slither.io eyes with subtle outline, centered pupils and specular glint */
  int er = (tier >= 2) ? 5 : ((tier == 1) ? 4 : 3);
  int pr = (tier >= 1) ? 2 : 1;
  int dist = (tier >= 2) ? 7 : ((tier == 1) ? 5 : 4);
  int fwd  = (tier >= 1) ? 2 : 1;
  uint8_t a1 = (uint8_t)(angle - 40);
  uint8_t a2 = (uint8_t)(angle + 40);
  int fx = (cos256(angle) * fwd) >> 8;
  int fy = (sin256(angle) * fwd) >> 8;
  int e1x = hx + fx + ((cos256(a1) * dist) >> 8);
  int e1y = hy + fy + ((sin256(a1) * dist) >> 8);
  int e2x = hx + fx + ((cos256(a2) * dist) >> 8);
  int e2y = hy + fy + ((sin256(a2) * dist) >> 8);

  int pdx = (cos256(target_ang) * (er - pr)) >> 8;
  int pdy = (sin256(target_ang) * (er - pr)) >> 8;

  /* Crisp dark outline ring, pure white sclera, dark pupil */
  ui_circle_band(band, by, bh, e1x, e1y, er + 1, rgb(24, 28, 38));
  ui_circle_band(band, by, bh, e2x, e2y, er + 1, rgb(24, 28, 38));
  ui_circle_band(band, by, bh, e1x, e1y, er, 0xFFFF);
  ui_circle_band(band, by, bh, e2x, e2y, er, 0xFFFF);
  ui_circle_band(band, by, bh, e1x + pdx, e1y + pdy, pr, 0x0000);
  ui_circle_band(band, by, bh, e2x + pdx, e2y + pdy, pr, 0x0000);
}

static void draw_cosmetic(uint16_t *band, int by, int bh, uint8_t cos_id, int hx, int hy, uint8_t angle) {
  if (cos_id == 0 || cos_id >= SLTH_COS_COUNT) return;
  int dir = ((int)((angle + 16) & 255)) >> 5; /* 0..7 */
  int spr = SPR_COS_0_0 + (int)(cos_id - 1) * 8 + dir;
  /* Slight forward/rear offset matching real slither.io accessory mount points */
  int off = (cos_id == 4) ? 6 : ((cos_id == 1 || cos_id == 5 || cos_id == 6 || cos_id == 7) ? -4 : 0);
  int cx = hx + ((cos256(angle) * off) >> 8);
  int cy = hy + ((sin256(angle) * off) >> 8);
  res_blit_band(band, by, bh, spr, cx, cy);
}

static void draw_arena_band(const Game *g, int by, int bh) {
  /* 1. Official bg45.jpg hexagonal honeycomb tile */
  res_tile_hex_band(s_band, by, bh, g->cam_x, g->cam_y);

  /* 2. Glowing red circular arena boundary & dark crimson void */
  int wcx = -g->cam_x, wcy = -g->cam_y;
  int32_t r_out2 = (int32_t)SLTH_ARENA_R * SLTH_ARENA_R;
  int32_t r_in2  = (int32_t)(SLTH_ARENA_R - 7) * (SLTH_ARENA_R - 7);
  int max_dx = (wcx > SCR_W - wcx) ? wcx : (SCR_W - wcx);
  int dy0 = by - wcy, dy1 = (by + bh - 1) - wcy;
  int max_dy = (dy0 < 0 ? -dy0 : dy0);
  int ady1 = (dy1 < 0 ? -dy1 : dy1);
  if (ady1 > max_dy) max_dy = ady1;
  if ((int32_t)max_dx * max_dx + (int32_t)max_dy * max_dy >= r_in2) {
    uint16_t wall = rgb(225, 36, 42);
    uint16_t void_c = rgb(38, 12, 16);
    for (int sy = by; sy < by + bh; sy++) {
      int32_t dy = sy - wcy, dy2 = dy * dy;
      uint16_t *row = s_band + (sy - by) * SCR_W;
      for (int sx = 0; sx < SCR_W; sx++) {
        int32_t dx = sx - wcx;
        int32_t d2 = dx * dx + dy2;
        if (d2 >= r_out2) row[sx] = void_c;
        else if (d2 >= r_in2) row[sx] = wall;
      }
    }
  }

  /* 3. Luminous gently wiggling & pulsing food orbs */
  for (int i = 0; i < SLTH_MAX_FOOD; i++) {
    const FoodOrb *f = &g->food[i];
    if (!f->active) continue;
    int wob = (sin256((uint8_t)(g->tick * 3 + f->phase)) * 2) >> 8;
    int sx = f->x - g->cam_x + wob;
    int sy = f->y - g->cam_y;
    if (sx < -12 || sx > SCR_W + 12 || sy < by - 12 || sy > by + bh + 12) continue;
    int spr = (f->big ? SPR_ORB_L_0 : SPR_ORB_S_0) + f->col * 2;
    if (f->big && ((g->tick + f->phase) & 16)) {
      res_blit_band_boost(s_band, by, bh, spr, sx, sy, 4);
    } else {
      res_blit_band(s_band, by, bh, spr, sx, sy);
    }
  }

  /* 4. Slither snakes (tail to head, 4 size tiers, two-pass outer silhouette + glowing spheres) */
  for (int i = SLTH_MAX_SNAKES - 1; i >= 0; i--) {
    const Slither *s = &g->snakes[i];
    if (!s->alive) continue;
    int tier = (s->length >= 600) ? 3 : ((s->length >= 300) ? 2 : ((s->length >= 120) ? 1 : 0));
    int seg_base = (tier >= 1) ? SPR_SEG_L_0 : SPR_SEG_M_0;
    int halo_r = (tier == 3) ? 14 : ((tier == 2) ? 11 : 0);
    bool spawn_glow = (s->invuln_t > 0 && ((g->tick >> 2) & 1));

    if (halo_r > 0) {
      for (int k = s->seg_count - 1; k >= 0; k--) {
        int ti = (int)(((uint32_t)s->trail_head - (uint32_t)(k * 3)) & SLTH_TRAIL_MASK);
        int sx = s->trail[ti].x - g->cam_x;
        int sy = s->trail[ti].y - g->cam_y;
        if (sx < -22 || sx > SCR_W + 22 || sy < by - 22 || sy > by + bh + 22) continue;
        ui_circle_band(s_band, by, bh, sx, sy, halo_r, rgb(32, 42, 58));
      }
    }
    for (int k = s->seg_count - 1; k >= 0; k--) {
      int ti = (int)(((uint32_t)s->trail_head - (uint32_t)(k * 3)) & SLTH_TRAIL_MASK);
      int sx = s->trail[ti].x - g->cam_x;
      int sy = s->trail[ti].y - g->cam_y;
      if (sx < -22 || sx > SCR_W + 22 || sy < by - 22 || sy > by + bh + 22) continue;
      uint8_t ci = skin_seg_color(s->skin, k);
      int spr = seg_base + (int)ci * 2;
      if (spawn_glow) {
        res_blit_band_boost(s_band, by, bh, spr, sx, sy, 6);
      } else if (s->boosting) {
        int wave = (k - (int)(g->tick >> 1)) & 7;
        int lv = (wave == 0) ? 10 : ((wave == 1 || wave == 7) ? 5 : 2);
        res_blit_band_boost(s_band, by, bh, spr, sx, sy, lv);
      } else {
        res_blit_band(s_band, by, bh, spr, sx, sy);
      }
    }

    int hx = (s->x >> 8) - g->cam_x;
    int hy = (s->y >> 8) - g->cam_y;
    if (hx >= -24 && hx <= SCR_W + 24 && hy >= by - 24 && hy <= by + bh + 24) {
      draw_googly_eyes(s_band, by, bh, hx, hy, s->angle, s->target_ang, tier >= 2 ? 2 : tier);
      draw_cosmetic(s_band, by, bh, s->cosmetic, hx, hy, s->angle);
    }
  }
}

static void draw_shadow_text(uint16_t *band, int by, int bh, int x, int y, const char *s, uint16_t col, int scale) {
  ui_text_band(band, by, bh, x + 1, y + 1, s, rgb(10, 12, 18), scale);
  ui_text_band(band, by, bh, x, y, s, col, scale);
}

static void draw_hud_band(const Game *g, int by, int bh) {
  const Slither *p = &g->snakes[0];

  /* Top-right: Authentic borderless Slither.io Leaderboard directly over hex floor */
  if (by < 74) {
    draw_shadow_text(s_band, by, bh, 224, 6, "LEADERBOARD", rgb(155, 225, 175), 1);
    for (int i = 0; i < g->leader_count; i++) {
      const Slither *ls = &g->snakes[g->leader_order[i]];
      int ry = 17 + i * 10;
      uint16_t tc = ls->is_player ? rgb(255, 255, 255) : rgb(185, 200, 220);
      char row[20];
      snprintf(row, sizeof(row), "#%d %-7s %4lu", i + 1, ls->name, (unsigned long)(ls->length > 9999 ? 9999 : ls->length));
      draw_shadow_text(s_band, by, bh, 208, ry, row, tc, 1);
    }
  }

  /* Bottom-left: Authentic borderless Slither.io "Your length / Your rank" */
  int ly_base = 202;
  if (by + bh > 198) {
    char l1[26], l2[26];
    snprintf(l1, sizeof(l1), "YOUR LENGTH: %lu", (unsigned long)p->length);
    snprintf(l2, sizeof(l2), "YOUR RANK: %u OF %u", g->player_rank, g->alive_count);
    draw_shadow_text(s_band, by, bh, 8, ly_base, l1, rgb(240, 245, 250), 1);
    draw_shadow_text(s_band, by, bh, 8, ly_base + 11, l2, rgb(160, 185, 210), 1);
  }

  /* Bottom-right: Iconic Dark Circular Slither.io Radar Map */
  int rcy = 198;
  if (by + bh > 170) {
    int rcx = 288, rr = 24;
    ui_circle_band(s_band, by, bh, rcx, rcy, rr, rgb(24, 30, 42));
    ui_ring_band(s_band, by, bh, rcx, rcy, rr, rgb(195, 210, 225));
    for (int i = 0; i < SLTH_MAX_SNAKES; i++) {
      const Slither *s = &g->snakes[i];
      if (!s->alive) continue;
      int mx = rcx + (((s->x >> 8) * (rr - 3)) / SLTH_ARENA_R);
      int my = rcy + (((s->y >> 8) * (rr - 3)) / SLTH_ARENA_R);
      if (s->is_player) {
        ui_fill_band(s_band, by, bh, mx - 2, my - 2, 4, 4, 0xFFFF);
      } else if (i == g->top_idx) {
        ui_fill_band(s_band, by, bh, mx - 1, my - 1, 3, 3, rgb(135, 255, 165));
      } else {
        ui_fill_band(s_band, by, bh, mx, my, 2, 2, rgb(110, 130, 160));
      }
    }
  }

  /* Always-visible compact controls key line */
  if (by + bh > 224) {
    ui_pill_band(s_band, by, bh, 12, 224, 296, 13, rgb(16, 20, 30), rgb(85, 125, 110));
    ui_text_center(s_band, by, bh, 160, 227, "ARROWS STEER  OK/SHIFT BOOST  BACK PAUSE", rgb(195, 225, 205), 1);
  }
}

static void draw_title_band(const Game *g, int by, int bh) {
  /* Scroll dark hex grid + ambient glowing orbs (no snakes crossing behind title buttons/text) */
  res_tile_hex_band(s_band, by, bh, (int)(g->tick >> 1), (int)(g->tick >> 2));
  for (int i = 0; i < SLTH_MAX_FOOD; i++) {
    const FoodOrb *f = &g->food[i];
    if (!f->active) continue;
    int sx = f->x - g->cam_x;
    int sy = f->y - g->cam_y;
    if (sx < -10 || sx > SCR_W + 10 || sy < by - 10 || sy > by + bh + 10) continue;
    int spr = (f->big ? SPR_ORB_L_0 : SPR_ORB_S_0) + (int)(f->col % 9) * 2;
    res_blit_band(s_band, by, bh, spr, sx, sy);
  }

  /* Official slither.io mint-green/lavender logo + orange snake! */
  res_blit_band(s_band, by, bh, SPR_LOGO, 160, 56);

  /* Official slither.io glossy rounded mint-green PLAY capsule */
  bool sel_play = (g->menu_cur == 0);
  ui_pill_band(s_band, by, bh, 102, 116, 116, 28,
               sel_play ? rgb(86, 214, 134) : rgb(52, 132, 86),
               sel_play ? rgb(225, 255, 235) : rgb(86, 175, 120));
  if (sel_play) {
    ui_fill_band(s_band, by, bh, 108, 118, 104, 4, rgb(140, 245, 178));
  }
  ui_text_center(s_band, by, bh, 160, 123, "PLAY", sel_play ? rgb(255, 255, 255) : rgb(210, 240, 220), 2);

  /* Official Change Skin (bottom-left) & Select Cosmetic (bottom-right) buttons! */
  if (g->menu_cur == 1) {
    ui_pill_band(s_band, by, bh, 10, 146, 80, 72, rgb(32, 26, 56), rgb(135, 255, 165));
  }
  res_blit_band(s_band, by, bh, SPR_BTN_SKIN, 50, 182);

  if (g->menu_cur == 2) {
    ui_pill_band(s_band, by, bh, 228, 146, 82, 72, rgb(32, 26, 56), rgb(195, 135, 255));
  }
  res_blit_band(s_band, by, bh, SPR_BTN_COS, 269, 182);

  /* Reachable HOW TO PLAY & CREDITS pills centered between skin and cosmetic buttons */
  bool sel_htp = (g->menu_cur == 3);
  bool sel_crd = (g->menu_cur == 4);
  ui_pill_band(s_band, by, bh, 106, 152, 108, 18,
               sel_htp ? rgb(66, 175, 112) : rgb(24, 30, 46),
               sel_htp ? rgb(225, 255, 235) : rgb(90, 110, 145));
  ui_text_center(s_band, by, bh, 160, 158, "HOW TO PLAY", 0xFFFF, 1);

  ui_pill_band(s_band, by, bh, 106, 174, 108, 18,
               sel_crd ? rgb(118, 76, 185) : rgb(24, 30, 46),
               sel_crd ? rgb(235, 200, 255) : rgb(90, 110, 145));
  ui_text_center(s_band, by, bh, 160, 180, "CREDITS", 0xFFFF, 1);

  char stats[36];
  snprintf(stats, sizeof(stats), "BEST: %lu  KILLS: %lu",
           (unsigned long)g->save.best_length, (unsigned long)g->save.total_kills);
  draw_shadow_text(s_band, by, bh, 160 - ui_text_w(stats, 1) / 2, 200, stats, rgb(165, 150, 220), 1);
  draw_shadow_text(s_band, by, bh, 160 - ui_text_w("ARROWS PICK  OK GO  HOME QUIT", 1) / 2, 226,
                   "ARROWS PICK  OK GO  HOME QUIT", rgb(150, 175, 195), 1);
}

static void draw_skins_band(const Game *g, int by, int bh) {
  res_tile_hex_band(s_band, by, bh, (int)g->tick, 0);
  draw_shadow_text(s_band, by, bh, 160 - ui_text_w("CHANGE SKIN & COSMETIC", 1) / 2, 10, "CHANGE SKIN & COSMETIC", rgb(155, 245, 185), 1);

  /* Live slithering preview flanked by official prev3.png / next3.png green arrows! */
  int head_x = 212;
  int head_y = 84 + ((sin256((uint8_t)(g->tick * 4)) * 10) >> 8);
  for (int k = 13; k >= 0; k--) {
    int sx = head_x - k * 10;
    int sy = 84 + ((sin256((uint8_t)(g->tick * 4 - k * 18)) * 10) >> 8);
    uint8_t ci = skin_seg_color(g->skin_cur, k);
    res_blit_band(s_band, by, bh, SPR_SEG_L_0 + (int)ci * 2, sx, sy);
  }
  draw_googly_eyes(s_band, by, bh, head_x, head_y, 0, 0, 1);
  draw_cosmetic(s_band, by, bh, g->cos_cur, head_x, head_y, 0);
  res_blit_band(s_band, by, bh, SPR_PREV, 22, 84);
  res_blit_band(s_band, by, bh, SPR_NEXT, 298, 84);

  /* Selector rows: Skin (0..15) and Cosmetic (0..7) */
  char srow[36], crow[36];
  snprintf(srow, sizeof(srow), "SKIN (%u/16): %s", g->skin_cur + 1, SLTH_SKINS[g->skin_cur].name);
  snprintf(crow, sizeof(crow), "HAT (%u/8): %s", g->cos_cur + 1, SLTH_COS_NAMES[g->cos_cur]);

  ui_pill_band(s_band, by, bh, 46, 136, 228, 24,
               g->skin_tab == 0 ? rgb(56, 148, 92) : rgb(24, 30, 44),
               g->skin_tab == 0 ? rgb(155, 255, 185) : rgb(80, 95, 130));
  ui_text_center(s_band, by, bh, 160, 144, srow, rgb(255, 255, 255), 1);

  ui_pill_band(s_band, by, bh, 46, 168, 228, 24,
               g->skin_tab == 1 ? rgb(98, 62, 165) : rgb(24, 30, 44),
               g->skin_tab == 1 ? rgb(215, 165, 255) : rgb(80, 95, 130));
  ui_text_center(s_band, by, bh, 160, 176, crow, rgb(255, 255, 255), 1);

  draw_shadow_text(s_band, by, bh, 160 - ui_text_w("UP/DOWN ROW  LEFT/RIGHT PICK  OK SAVE", 1) / 2, 218,
                   "UP/DOWN ROW  LEFT/RIGHT PICK  OK SAVE", rgb(185, 210, 225), 1);
}

static void draw_pause_band(const Game *g, int by, int bh) {
  draw_arena_band(g, by, bh);
  ui_pill_band(s_band, by, bh, 76, 46, 168, 140, rgb(20, 26, 40), rgb(135, 245, 170));
  ui_text_center(s_band, by, bh, 160, 56, "PAUSED", rgb(135, 245, 170), 2);
  static const char *opts[4] = { "RESUME", "HOW TO PLAY", "CREDITS", "MAIN MENU" };
  for (int i = 0; i < 4; i++) {
    bool sel = (g->pause_cur == i);
    ui_pill_band(s_band, by, bh, 96, 82 + i * 24, 128, 19,
                 sel ? rgb(90, 225, 130) : rgb(34, 42, 68), rgb(255, 255, 255));
    ui_text_center(s_band, by, bh, 160, 88 + i * 24, opts[i], sel ? rgb(14, 30, 20) : rgb(245, 245, 255), 1);
  }
  ui_fill_band(s_band, by, bh, 0, 220, SCR_W, 20, rgb(14, 18, 28));
  ui_text_center(s_band, by, bh, 160, 226, "ARROWS PICK  OK SELECT  BACK RESUME", rgb(200, 220, 230), 1);
}

static void draw_confirm_quit_band(const Game *g, int by, int bh) {
  draw_arena_band(g, by, bh);
  ui_pill_band(s_band, by, bh, 66, 78, 188, 84, rgb(20, 26, 40), rgb(255, 130, 130));
  ui_text_center(s_band, by, bh, 160, 92, "QUIT THIS GAME?", rgb(255, 255, 255), 1);
  static const char *opts[2] = { "CANCEL", "QUIT" };
  for (int i = 0; i < 2; i++) {
    bool sel = (g->confirm_cur == i);
    int bx = (i == 0) ? 84 : 168;
    ui_pill_band(s_band, by, bh, bx, 122, 68, 22,
                 sel ? (i == 1 ? rgb(230, 75, 85) : rgb(90, 225, 130)) : rgb(34, 42, 68),
                 0xFFFF);
    ui_text_center(s_band, by, bh, bx + 34, 129, opts[i], sel ? rgb(14, 24, 20) : 0xFFFF, 1);
  }
  ui_fill_band(s_band, by, bh, 0, 220, SCR_W, 20, rgb(14, 18, 28));
  ui_text_center(s_band, by, bh, 160, 226, "ARROWS PICK  OK SELECT  BACK CANCEL", rgb(200, 220, 230), 1);
}

static void draw_credits_band(const Game *g, int by, int bh) {
  res_tile_hex_band(s_band, by, bh, (int)g->tick, 0);
  ui_pill_band(s_band, by, bh, 18, 22, 284, 194, rgb(20, 26, 40), rgb(195, 135, 255));
  ui_text_center(s_band, by, bh, 160, 34, "CREDITS", rgb(195, 135, 255), 2);
  ui_text_center(s_band, by, bh, 160, 68, "INSPIRED BY SLITHER.IO", rgb(245, 250, 255), 1);
  ui_text_center(s_band, by, bh, 160, 82, "BY STEVE HOWSE (LOWTECH STUDIOS)", rgb(245, 250, 255), 1);
  ui_text_center(s_band, by, bh, 160, 98, "NOT AFFILIATED WITH THEM.", rgb(200, 215, 235), 1);
  ui_text_center(s_band, by, bh, 160, 120, "ART, PATTERNS AND COSMETICS FROM", rgb(165, 185, 210), 1);
  ui_text_center(s_band, by, bh, 160, 134, "SLITHER.IO WEB ASSETS.", rgb(165, 185, 210), 1);
  ui_text_center(s_band, by, bh, 160, 160, "MADE AS PART OF NUMPLAY", rgb(135, 255, 165), 1);
  ui_text_center(s_band, by, bh, 160, 192, "PRESS OK OR BACK TO RETURN", rgb(195, 135, 255), 1);
}

static void draw_gameover_band(const Game *g, int by, int bh) {
  draw_arena_band(g, by, bh);
  ui_pill_band(s_band, by, bh, 38, 32, 244, 172, rgb(20, 26, 40), rgb(195, 125, 255));
  ui_text_center(s_band, by, bh, 160, 46, "YOUR FINAL LENGTH", rgb(170, 195, 220), 1);

  char len_s[16], rk_s[38], by_s[32];
  snprintf(len_s, sizeof(len_s), "%lu", (unsigned long)g->final_len);
  snprintf(by_s, sizeof(by_s), "STOPPED BY %s", g->killed_by);
  snprintf(rk_s, sizeof(rk_s), "RANK: #%u   KILLS: %u   BEST: %lu",
           g->final_rank, g->final_kills, (unsigned long)g->save.best_length);
  ui_text_center(s_band, by, bh, 160, 64, len_s, rgb(135, 255, 165), 3);
  ui_text_center(s_band, by, bh, 160, 102, by_s, rgb(255, 165, 125), 1);
  ui_text_center(s_band, by, bh, 160, 122, rk_s, rgb(210, 185, 255), 1);

  ui_pill_band(s_band, by, bh, 78, 154, 164, 24, rgb(90, 225, 130), rgb(255, 255, 255));
  ui_text_center(s_band, by, bh, 160, 162, "OK PLAY AGAIN  BACK MENU", rgb(14, 30, 20), 1);
}

static void draw_howto_band(const Game *g, int by, int bh) {
  res_tile_hex_band(s_band, by, bh, (int)g->tick, 0);
  ui_pill_band(s_band, by, bh, 18, 18, 284, 202, rgb(20, 26, 40), rgb(135, 245, 170));
  ui_text_center(s_band, by, bh, 160, 28, "HOW TO PLAY", rgb(135, 245, 170), 2);
  ui_text_band(s_band, by, bh, 30, 58, "ARROWS      : STEER SMOOTHLY 360 DEG", rgb(240, 245, 255), 1);
  ui_text_band(s_band, by, bh, 26, 76, "HOLD OK/SHIFT: BOOST SPEED (COSTS LEN)", rgb(255, 230, 90), 1);
  ui_text_band(s_band, by, bh, 30, 94, "EAT ORBS    : GROW LONGER & THICKER!", rgb(135, 255, 165), 1);
  ui_text_band(s_band, by, bh, 30, 112, "CUT OFF FOES: MAKE THEM HIT YOUR BODY", rgb(180, 155, 255), 1);
  ui_text_band(s_band, by, bh, 30, 130, "FEAST ORBS  : DEAD SNAKES DROP BIG ORBS", rgb(255, 175, 110), 1);
  ui_text_band(s_band, by, bh, 30, 148, "SELF-CROSS  : SAFE! AVOID RED WALL.", rgb(255, 125, 125), 1);
  ui_text_center(s_band, by, bh, 160, 192, "PRESS OK OR BACK TO RETURN", rgb(135, 245, 170), 1);
}

void draw_frame(const Game *g) {
  for (int by = 0; by < SCR_H; by += BAND_H) {
    switch (g->screen) {
      case SCR_TITLE:    draw_title_band(g, by, BAND_H); break;
      case SCR_SKINS:    draw_skins_band(g, by, BAND_H); break;
      case SCR_PLAY:     draw_arena_band(g, by, BAND_H); draw_hud_band(g, by, BAND_H); break;
      case SCR_PAUSE:        draw_pause_band(g, by, BAND_H); break;
      case SCR_CONFIRM_QUIT: draw_confirm_quit_band(g, by, BAND_H); break;
      case SCR_GAMEOVER:     draw_gameover_band(g, by, BAND_H); break;
      case SCR_HOWTO:        draw_howto_band(g, by, BAND_H); break;
      case SCR_CREDITS:      draw_credits_band(g, by, BAND_H); break;
    }
    plat_push_rect(0, by, SCR_W, BAND_H, s_band);
  }
}
