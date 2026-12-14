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

static int head_spr_for(uint8_t skin, uint8_t angle) {
  int dir = ((int)((angle + 16) & 255)) >> 5; /* 0..7 */
  return SPR_HEAD_0_0 + (int)skin * 8 + dir;
}

static void draw_arena_band(const Game *g, int by, int bh) {
  /* 1. Official Snake.io dark tiled background */
  res_tile_bg_band(s_band, by, bh, g->cam_x, g->cam_y);

  /* 2. Glowing red circular arena boundary wall (only draw band rows near edge) */
  int wcx = -g->cam_x;
  int wcy = -g->cam_y;
  int r_out = SIO_ARENA_R;
  int r_in  = SIO_ARENA_R - 7;
  int32_t r_out2 = (int32_t)r_out * r_out;
  int32_t r_in2  = (int32_t)r_in * r_in;
  uint16_t wall_col = ((g->tick >> 3) & 1) ? rgb(255, 50, 50) : rgb(210, 30, 40);
  uint16_t out_col  = rgb(32, 12, 18);

  /* Fast bounding check: skip boundary math completely if whole band is well inside circle */
  int max_dx = (wcx > SCR_W - wcx) ? wcx : (SCR_W - wcx);
  int y_far0 = by - wcy;
  int y_far1 = (by + bh - 1) - wcy;
  int max_dy = (y_far0 < 0 ? -y_far0 : y_far0);
  int ay1 = (y_far1 < 0 ? -y_far1 : y_far1);
  if (ay1 > max_dy) max_dy = ay1;
  if ((int32_t)max_dx * max_dx + (int32_t)max_dy * max_dy >= r_in2) {
    for (int sy = by; sy < by + bh; sy++) {
      int32_t dy = sy - wcy;
      int32_t dy2 = dy * dy;
      uint16_t *row = s_band + (sy - by) * SCR_W;
      for (int sx = 0; sx < SCR_W; sx++) {
        int32_t dx = sx - wcx;
        int32_t d2 = dx * dx + dy2;
        if (d2 >= r_out2) row[sx] = out_col;
        else if (d2 >= r_in2) row[sx] = wall_col;
      }
    }
  }

  /* 3. Glowing pellets & roaming golden stars */
  for (int i = 0; i < SIO_MAX_PELLETS; i++) {
    const Pellet *p = &g->pellets[i];
    if (!p->active) continue;
    int sx = p->x - g->cam_x;
    int sy = p->y - g->cam_y;
    if (sx < -14 || sx > SCR_W + 14 || sy < by - 14 || sy > by + bh + 14) continue;

    if (p->kind == PEL_NORMAL) {
      res_blit_band(s_band, by, bh, SPR_PEL_SM_0 + p->col * 2, sx, sy);
    } else if (p->kind == PEL_FEAST) {
      res_blit_band(s_band, by, bh, SPR_PEL_LG_0 + p->col * 2, sx, sy);
    } else if (p->kind == PEL_ROAM) {
      res_blit_band(s_band, by, bh, SPR_ROAM_PEL, sx, sy);
    }
  }

  /* 3b. Official Snake.io Boss Reaper charging zone crosshair */
  if (g->snakes[SIO_MAX_SNAKES - 1].alive) {
    int zx = g->charge_x - g->cam_x;
    int zy = g->charge_y - g->cam_y;
    if (zx >= -40 && zx <= SCR_W + 40 && zy >= by - 40 && zy <= by + bh + 40) {
      res_blit_band(s_band, by, bh, SPR_CHARGE_ZONE, zx, zy);
      if (g->charge_pct > 0) {
        int fill_r = (g->charge_pct * 28) / 100;
        if (fill_r > 2) ui_ring_band(s_band, by, bh, zx, zy, fill_r, rgb(255, 230, 80));
      }
    }
  }

  /* 4. Snakes (tail to head; both body and head scale continuously with length) */
  for (int i = SIO_MAX_SNAKES - 1; i >= 0; i--) {
    const Snake *s = &g->snakes[i];
    if (!s->alive) continue;
    bool glow_all = (s->invuln_t > 0 && ((g->tick >> 2) & 1));
    int scale_q8;
    if (s->is_boss) {
      scale_q8 = 420;
    } else {
      uint32_t sc = s->score > 20 ? (s->score - 20) : 0;
      uint32_t add = (sc * 140u) / 3000u;
      if (add > 140u) add = 140u;
      scale_q8 = 256 + (int)add;
    }
    int body_spr = (scale_q8 >= 330 ? SPR_BODY_LG_0 : SPR_BODY_0) + s->skin;
    int body_q8 = (scale_q8 >= 330) ? ((scale_q8 * 14 + 10) / 20) : scale_q8;

    for (int k = s->seg_count - 1; k >= 1; k--) {
      int ti = (int)(((uint32_t)s->trail_head - (uint32_t)(k * 3)) & SIO_TRAIL_MASK);
      int sx = s->trail[ti].x - g->cam_x;
      int sy = s->trail[ti].y - g->cam_y;
      if (sx < -22 || sx > SCR_W + 22 || sy < by - 22 || sy > by + bh + 22) continue;
      bool gl = glow_all || (s->boosting && ((k + (int)(g->tick >> 1)) & 1));
      res_blit_band_scaled(s_band, by, bh, body_spr, sx, sy, body_q8, gl);
    }

    int hx = (s->x >> 8) - g->cam_x;
    int hy = (s->y >> 8) - g->cam_y;
    if (hx >= -26 && hx <= SCR_W + 26 && hy >= by - 28 && hy <= by + bh + 26) {
      if (s->is_boss && g->bolt_t > 0) ui_circle_band(s_band, by, bh, hx, hy, 16, 0xFFFF);
      res_blit_band_scaled(s_band, by, bh, head_spr_for(s->skin, s->angle), hx, hy, scale_q8, glow_all);
      int crown_off = ((14 * scale_q8) >> 8);
      if (i == g->crown_idx) {
        res_blit_band(s_band, by, bh, SPR_CROWN, hx, hy - crown_off);
      } else if (s->is_boss) {
        res_blit_band(s_band, by, bh, SPR_SKULL, hx, hy - crown_off - 4);
      }
    }
  }
}

static void draw_sh_text(uint16_t *band, int by, int bh, int x, int y, const char *s, uint16_t col, int scale) {
  ui_text_band(band, by, bh, x + 1, y + 1, s, rgb(12, 12, 18), scale);
  ui_text_band(band, by, bh, x, y, s, col, scale);
}

static void draw_hud_band(const Game *g, int by, int bh) {
  const Snake *p = &g->snakes[0];

  /* Top-left: Clean borderless Snake.io Score + Kill Skull + Flame Boost */
  if (by < 56) {
    char sc[20], kl[16];
    snprintf(sc, sizeof(sc), "LEN %lu", (unsigned long)p->score);
    snprintf(kl, sizeof(kl), "%u", p->kills);
    draw_sh_text(s_band, by, bh, 8, 7, sc, rgb(255, 235, 85), 1);
    res_blit_band(s_band, by, bh, SPR_SKULL, 16, 26);
    draw_sh_text(s_band, by, bh, 27, 22, kl, rgb(255, 115, 115), 1);
    if (p->boosting) {
      res_blit_band(s_band, by, bh, SPR_FLAME, 56, 24);
    }
    if (g->snakes[SIO_MAX_SNAKES - 1].alive) {
      char bhp[18];
      snprintf(bhp, sizeof(bhp), "REAPER %u/3", g->boss_hp);
      res_blit_band(s_band, by, bh, SPR_REAPER_BAR, 48, 45);
      ui_text_center(s_band, by, bh, 48, 42, bhp, rgb(255, 240, 210), 1);
    }
  }

  /* Top-right: Clean borderless Snake.io Top-5 Leaderboard */
  if (by < 64) {
    for (int i = 0; i < g->leader_count; i++) {
      const Snake *ls = &g->snakes[g->leader_order[i]];
      int ry = 7 + i * 10;
      uint16_t tc = ls->is_player ? rgb(255, 235, 65) : (ls->is_boss ? rgb(255, 95, 95) : rgb(225, 235, 245));
      char row[20];
      snprintf(row, sizeof(row), "%d.%-6s %4lu", i + 1, ls->name, (unsigned long)(ls->score > 9999 ? 9999 : ls->score));
      draw_sh_text(s_band, by, bh, 214, ry, row, tc, 1);
    }
  }

  /* Event / Boss Alert Banner (positioned below top-right leaderboard row 5) */
  if (g->banner_t > 0 && by < 100) {
    bool warn = (g->snakes[SIO_MAX_SNAKES - 1].alive && g->banner_txt[0] == 'B');
    int tw = ui_text_w(g->banner_txt, 1);
    int bw = tw + (warn ? 46 : 24);
    int bx0 = 160 - bw / 2;
    ui_pill_band(s_band, by, bh, bx0, 66, bw, 20, rgb(22, 18, 36), g->banner_col);
    if (warn) {
      res_blit_band(s_band, by, bh, SPR_WARN, bx0 + 14, 76);
      ui_text_band(s_band, by, bh, bx0 + 30, 73, g->banner_txt, g->banner_col, 1);
    } else {
      ui_text_center(s_band, by, bh, 160, 73, g->banner_txt, g->banner_col, 1);
    }
  }

  /* Bottom-right Circular Radar Minimap */
  int rcy = 198;
  if (by + bh > 170) {
    int rcx = 286, rr = 24;
    ui_circle_band(s_band, by, bh, rcx, rcy, rr, rgb(18, 22, 34));
    ui_ring_band(s_band, by, bh, rcx, rcy, rr, rgb(100, 130, 175));
    if (g->snakes[SIO_MAX_SNAKES - 1].alive) {
      int zx = rcx + ((g->charge_x * (rr - 3)) / SIO_ARENA_R);
      int zy = rcy + ((g->charge_y * (rr - 3)) / SIO_ARENA_R);
      ui_fill_band(s_band, by, bh, zx - 2, zy - 2, 4, 4, rgb(90, 245, 255));
    }
    for (int i = 0; i < SIO_MAX_SNAKES; i++) {
      const Snake *s = &g->snakes[i];
      if (!s->alive) continue;
      int mx = rcx + (((s->x >> 8) * (rr - 3)) / SIO_ARENA_R);
      int my = rcy + (((s->y >> 8) * (rr - 3)) / SIO_ARENA_R);
      if (s->is_player) {
        ui_fill_band(s_band, by, bh, mx - 2, my - 2, 4, 4, rgb(80, 255, 130));
      } else if (s->is_boss) {
        ui_fill_band(s_band, by, bh, mx - 2, my - 2, 4, 4, rgb(255, 50, 50));
      } else if (i == g->crown_idx) {
        ui_fill_band(s_band, by, bh, mx - 2, my - 2, 4, 4, rgb(255, 225, 40));
      } else {
        ui_fill_band(s_band, by, bh, mx, my, 2, 2, rgb(140, 160, 195));
      }
    }
  }

  /* Always-visible Controls Key Line */
  if (by + bh > 224) {
    ui_pill_band(s_band, by, bh, 12, 224, 296, 13, rgb(18, 22, 36), rgb(80, 220, 140));
    ui_text_center(s_band, by, bh, 160, 227, "ARROWS STEER  OK/SHIFT BOOST  BACK PAUSE", rgb(210, 235, 220), 1);
  }
}

static void draw_title_band(const Game *g, int by, int bh) {
  draw_arena_band(g, by, bh);

  res_blit_band(s_band, by, bh, SPR_LOGO, 160, 34);

  /* Live slithering preview of player's selected skin */
  int sx0 = 152;
  for (int k = 5; k >= 1; k--) {
    int wy = 78 + ((sin256((uint8_t)(g->tick * 5 + k * 24)) * 5) >> 8);
    res_blit_band(s_band, by, bh, SPR_BODY_0 + g->skin_cur, sx0 - k * 9, wy);
  }
  res_blit_band(s_band, by, bh, head_spr_for(g->skin_cur, 0), sx0, 78);
  res_blit_band(s_band, by, bh, SPR_CROWN, sx0, 64);
  draw_sh_text(s_band, by, bh, 172, 74, SIO_SKIN_NAMES[g->skin_cur], rgb(255, 230, 70), 1);

  /* Official Kooapps glossy trapezoid buttons */
  static const char *ITEMS[4] = {
    "PLAY", "SKINS (16)", "HOW TO PLAY", "CREDITS"
  };
  for (int i = 0; i < 4; i++) {
    int yc = 110 + i * 26;
    bool sel = (g->menu_cur == i);
    res_blit_band(s_band, by, bh, sel ? SPR_BTN_GREEN : SPR_BTN_BLUE, 160, yc);
    ui_text_center(s_band, by, bh, 160, yc - 3, ITEMS[i], 0xFFFF, 1);
  }

  char stats[48];
  snprintf(stats, sizeof(stats), "BEST:%lu  KILLS:%lu  REAPERS:%lu",
           (unsigned long)g->save.best_score, (unsigned long)g->save.total_kills, (unsigned long)g->save.bosses_slain);
  draw_sh_text(s_band, by, bh, 160 - ui_text_w(stats, 1) / 2, 212, stats, rgb(255, 230, 80), 1);
  draw_sh_text(s_band, by, bh, 160 - ui_text_w("ARROWS PICK  OK GO  HOME QUIT", 1) / 2, 226,
               "ARROWS PICK  OK GO  HOME QUIT", rgb(180, 200, 225), 1);
}

static void draw_skins_band(const Game *g, int by, int bh) {
  res_tile_bg_band(s_band, by, bh, (int)g->tick, 0);
  ui_fill_band(s_band, by, bh, 0, 0, SCR_W, 24, rgb(18, 22, 38));
  ui_text_center(s_band, by, bh, 160, 8, "SNAKE.IO SKINS (16)", rgb(80, 235, 255), 1);

  /* 4x4 grid of all 16 official v3.0.14 skins */
  for (int i = 0; i < SIO_SKIN_COUNT; i++) {
    int col = i & 3;
    int row = i >> 2;
    int x = 14 + col * 74;
    int y = 30 + row * 45;
    bool sel = (g->skin_cur == i);
    ui_pill_band(s_band, by, bh, x, y, 68, 40,
                 sel ? rgb(42, 62, 102) : rgb(22, 26, 42),
                 sel ? rgb(255, 220, 50) : rgb(75, 95, 135));
    /* Mini 3-segment preview */
    res_blit_band(s_band, by, bh, SPR_BODY_0 + i, x + 22, y + 16);
    res_blit_band(s_band, by, bh, SPR_BODY_0 + i, x + 31, y + 16);
    res_blit_band(s_band, by, bh, head_spr_for((uint8_t)i, 0), x + 42, y + 16);
    ui_text_center(s_band, by, bh, x + 34, y + 29, SIO_SKIN_NAMES[i], sel ? rgb(255, 235, 80) : rgb(210, 220, 240), 1);
  }

  ui_fill_band(s_band, by, bh, 0, 216, SCR_W, 24, rgb(14, 16, 28));
  ui_text_center(s_band, by, bh, 160, 224, "ARROWS PICK  OK EQUIP  BACK MENU", rgb(200, 215, 235), 1);
}

static void draw_pause_band(const Game *g, int by, int bh) {
  draw_arena_band(g, by, bh);
  ui_pill_band(s_band, by, bh, 76, 46, 168, 140, rgb(18, 22, 42), rgb(80, 235, 255));
  ui_text_center(s_band, by, bh, 160, 56, "PAUSED", rgb(80, 235, 255), 2);
  static const char *opts[4] = { "RESUME", "HOW TO PLAY", "CREDITS", "MAIN MENU" };
  for (int i = 0; i < 4; i++) {
    bool sel = (g->pause_cur == i);
    ui_pill_band(s_band, by, bh, 96, 82 + i * 24, 128, 19,
                 sel ? rgb(70, 215, 110) : rgb(34, 42, 72), rgb(255, 255, 255));
    ui_text_center(s_band, by, bh, 160, 88 + i * 24, opts[i], sel ? rgb(14, 24, 18) : rgb(245, 245, 255), 1);
  }
  ui_fill_band(s_band, by, bh, 0, 220, SCR_W, 20, rgb(14, 16, 28));
  ui_text_center(s_band, by, bh, 160, 226, "ARROWS PICK  OK SELECT  BACK RESUME", rgb(200, 215, 235), 1);
}

static void draw_confirm_quit_band(const Game *g, int by, int bh) {
  draw_arena_band(g, by, bh);
  ui_pill_band(s_band, by, bh, 66, 78, 188, 84, rgb(18, 22, 42), rgb(255, 95, 95));
  ui_text_center(s_band, by, bh, 160, 92, "QUIT THIS GAME?", 0xFFFF, 1);
  static const char *opts[2] = { "CANCEL", "QUIT" };
  for (int i = 0; i < 2; i++) {
    bool sel = (g->confirm_cur == i);
    int bx = (i == 0) ? 84 : 168;
    ui_pill_band(s_band, by, bh, bx, 122, 68, 22,
                 sel ? (i == 1 ? rgb(230, 70, 80) : rgb(70, 215, 110)) : rgb(34, 42, 72),
                 0xFFFF);
    ui_text_center(s_band, by, bh, bx + 34, 129, opts[i], sel ? rgb(14, 24, 18) : 0xFFFF, 1);
  }
  ui_fill_band(s_band, by, bh, 0, 220, SCR_W, 20, rgb(14, 16, 28));
  ui_text_center(s_band, by, bh, 160, 226, "ARROWS PICK  OK SELECT  BACK CANCEL", rgb(200, 215, 235), 1);
}

static void draw_gameover_band(const Game *g, int by, int bh) {
  draw_arena_band(g, by, bh);
  ui_pill_band(s_band, by, bh, 38, 28, 244, 178, rgb(18, 22, 40), rgb(255, 90, 90));
  res_blit_band(s_band, by, bh, SPR_SKULL, 160, 50);
  ui_text_center(s_band, by, bh, 160, 64, "ELIMINATED!", rgb(255, 100, 100), 2);

  char by_s[32], sc_s[36], rk_s[36];
  snprintf(by_s, sizeof(by_s), "BY %s", g->killed_by);
  snprintf(sc_s, sizeof(sc_s), "LENGTH: %lu   KILLS: %u", (unsigned long)g->final_score, g->final_kills);
  snprintf(rk_s, sizeof(rk_s), "RANK: #%u   BEST: %lu", g->final_rank, (unsigned long)g->save.best_score);
  ui_text_center(s_band, by, bh, 160, 90, by_s, rgb(255, 190, 110), 1);
  ui_text_center(s_band, by, bh, 160, 112, sc_s, rgb(255, 235, 80), 1);
  ui_text_center(s_band, by, bh, 160, 130, rk_s, rgb(100, 235, 255), 1);

  ui_pill_band(s_band, by, bh, 82, 160, 156, 22, rgb(70, 215, 110), rgb(255, 255, 255));
  ui_text_center(s_band, by, bh, 160, 167, "OK PLAY AGAIN  BACK MENU", rgb(14, 24, 18), 1);
}

static void draw_howto_band(const Game *g, int by, int bh) {
  res_tile_bg_band(s_band, by, bh, (int)g->tick, 0);
  ui_pill_band(s_band, by, bh, 18, 16, 284, 206, rgb(18, 22, 40), rgb(80, 235, 255));
  ui_text_center(s_band, by, bh, 160, 26, "HOW TO PLAY", rgb(80, 235, 255), 2);
  ui_text_band(s_band, by, bh, 26, 56, "ARROWS/8462 : STEER SMOOTHLY 360 DEG", rgb(240, 245, 255), 1);
  ui_text_band(s_band, by, bh, 26, 74, "HOLD OK/SHIFT: SPEED BOOST (COSTS MASS)", rgb(255, 225, 70), 1);
  ui_text_band(s_band, by, bh, 26, 92, "CUT OFF FOES: MAKE THEM HIT YOUR BODY!", rgb(100, 255, 140), 1);
  ui_text_band(s_band, by, bh, 26, 110, "ROAMING STAR: GOLDEN +50 BONUS ORB", rgb(255, 215, 60), 1);
  ui_text_band(s_band, by, bh, 26, 128, "BOSS REAPER : CHARGE ZONES FIRE BOLTS", rgb(100, 230, 255), 1);
  ui_text_band(s_band, by, bh, 26, 146, "AVOID RED ARENA WALL & ENEMY BODIES!", rgb(255, 140, 140), 1);
  ui_text_center(s_band, by, bh, 160, 196, "PRESS OK OR BACK TO RETURN", rgb(255, 225, 70), 1);
}

static void draw_credits_band(const Game *g, int by, int bh) {
  res_tile_bg_band(s_band, by, bh, (int)g->tick, 0);
  ui_pill_band(s_band, by, bh, 18, 22, 284, 194, rgb(18, 22, 40), rgb(80, 235, 255));
  ui_text_center(s_band, by, bh, 160, 34, "CREDITS", rgb(80, 235, 255), 2);
  ui_text_center(s_band, by, bh, 160, 68, "INSPIRED BY SNAKE.IO BY KOOAPPS.", rgb(245, 250, 255), 1);
  ui_text_center(s_band, by, bh, 160, 84, "NOT AFFILIATED WITH THEM.", rgb(200, 215, 235), 1);
  ui_text_center(s_band, by, bh, 160, 110, "SNAKE SKINS, PELLETS AND UI BUTTONS", rgb(175, 195, 220), 1);
  ui_text_center(s_band, by, bh, 160, 124, "FROM SNAKE.IO V3.0.14 ASSETS.", rgb(175, 195, 220), 1);
  ui_text_center(s_band, by, bh, 160, 154, "MADE AS PART OF NUMPLAY", rgb(100, 255, 140), 1);
  ui_text_center(s_band, by, bh, 160, 190, "PRESS OK OR BACK TO RETURN", rgb(255, 225, 70), 1);
}

void draw_frame(const Game *g) {
  for (int by = 0; by < SCR_H; by += BAND_H) {
    switch (g->screen) {
      case SCR_TITLE:        draw_title_band(g, by, BAND_H); break;
      case SCR_SKINS:        draw_skins_band(g, by, BAND_H); break;
      case SCR_PLAY:         draw_arena_band(g, by, BAND_H); draw_hud_band(g, by, BAND_H); break;
      case SCR_PAUSE:        draw_pause_band(g, by, BAND_H); break;
      case SCR_CONFIRM_QUIT: draw_confirm_quit_band(g, by, BAND_H); break;
      case SCR_GAMEOVER:     draw_gameover_band(g, by, BAND_H); break;
      case SCR_HOWTO:        draw_howto_band(g, by, BAND_H); break;
      case SCR_CREDITS:      draw_credits_band(g, by, BAND_H); break;
    }
    plat_push_rect(0, by, SCR_W, BAND_H, s_band);
  }
}
