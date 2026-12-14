/* Authentic Zombie Tsunami strip renderer (320x240 RGB565). */
#include <stdio.h>
#include <string.h>
#include "draw.h"
#include "game.h"
#include "res.h"

int draw_clip_x0 = 0;

void draw_spr(int spr, int x, int y, bool flip_x) {
  SprInfo si;
  res_spr_info(spr, &si);
  int dx = x + si.ox, dy = y + si.oy;
  int y0 = dy > gfx_y0 ? dy : gfx_y0;
  int y1 = dy + si.h < gfx_y1 ? dy + si.h : gfx_y1;
  int x0 = dx > draw_clip_x0 ? dx : draw_clip_x0;
  int x1 = dx + si.w < SCREEN_W ? dx + si.w : SCREEN_W;
  if (y0 >= y1 || x0 >= x1) return;

  const uint8_t *pal_raw = res_spr_pal(spr);
  const uint8_t *px = res_spr_px(spr);
  bool opaque = (si.flags & 1) != 0;
  bool wide = (si.flags & 2) != 0;
  uint16_t pal[256];
  int nc = si.ncol;
  for (int i = 0; i < nc; i++) pal[i] = res_u16(pal_raw + i * 2);

  if (opaque && !flip_x) {
    if (wide) {
      for (int yy = y0; yy < y1; yy++) {
        const uint8_t *src = px + (uint32_t)(yy - dy) * si.w + (x0 - dx);
        color_t *d = gfx_buf + (yy - gfx_y0) * SCREEN_W + x0;
        int cnt = x1 - x0;
        for (int i = 0; i < cnt; i++) d[i] = pal[src[i]];
      }
    } else {
      for (int yy = y0; yy < y1; yy++) {
        uint32_t row = (uint32_t)(yy - dy) * si.w;
        color_t *d = gfx_buf + (yy - gfx_y0) * SCREEN_W;
        for (int xx = x0; xx < x1; xx++) {
          uint32_t at = row + (uint32_t)(xx - dx);
          unsigned k = (px[at >> 1] >> ((at & 1) * 4)) & 15u;
          d[xx] = pal[k];
        }
      }
    }
    return;
  }

  for (int yy = y0; yy < y1; yy++) {
    uint32_t row = (uint32_t)(yy - dy) * si.w;
    color_t *d = gfx_buf + (yy - gfx_y0) * SCREEN_W;
    for (int xx = x0; xx < x1; xx++) {
      int sx = flip_x ? (si.w - 1 - (xx - dx)) : (xx - dx);
      uint32_t at = row + (uint32_t)sx;
      unsigned k = wide ? px[at] : ((px[at >> 1] >> ((at & 1) * 4)) & 15u);
      if (k || opaque) d[xx] = pal[k];
    }
  }
}

int draw_font_width(int fidx, const char *s) {
  ZTFont f;
  res_font(fidx, &f);
  int w = 0;
  for (; *s; s++) {
    ZTFontGlyph gl;
    res_glyph(&f, *s, &gl);
    w += gl.adv;
  }
  return w;
}

void draw_font(int fidx, int x, int y, const char *s, color_t col) {
  ZTFont f;
  res_font(fidx, &f);
  if (y + f.line_h <= gfx_y0 || y >= gfx_y1) return;
  for (; *s; s++) {
    ZTFontGlyph gl;
    res_glyph(&f, *s, &gl);
    if (gl.w > 0 && gl.h > 0) {
      int gy = y + gl.yoff;
      int bpr = (gl.w + 7) >> 3;
      const uint8_t *bits = f.bits + gl.off;
      int r0 = gy > gfx_y0 ? gy : gfx_y0;
      int r1 = gy + gl.h < gfx_y1 ? gy + gl.h : gfx_y1;
      for (int yy = r0; yy < r1; yy++) {
        const uint8_t *row = bits + (yy - gy) * bpr;
        color_t *d = gfx_buf + (yy - gfx_y0) * SCREEN_W;
        for (int xx = 0; xx < gl.w; xx++) {
          int sx = x + xx;
          if (sx >= 0 && sx < SCREEN_W && (row[xx >> 3] & (1u << (xx & 7)))) d[sx] = col;
        }
      }
    }
    x += gl.adv;
  }
}

void draw_font_shadow(int fidx, int x, int y, const char *s, color_t col) {
  draw_font(fidx, x + 1, y + 1, s, 0x0000);
  draw_font(fidx, x, y, s, col);
}

void draw_font_center(int fidx, int cx, int y, const char *s, color_t col) {
  draw_font(fidx, cx - draw_font_width(fidx, s) / 2, y, s, col);
}

void draw_font_center_shadow(int fidx, int cx, int y, const char *s, color_t col) {
  int w = draw_font_width(fidx, s);
  draw_font(fidx, cx - w / 2 + 1, y + 1, s, 0x0000);
  draw_font(fidx, cx - w / 2, y, s, col);
}

void draw_box(int x, int y, int w, int h, color_t fill, color_t border) {
  gfx_fill(x, y, w, h, fill);
  gfx_fill(x, y, w, 2, border);
  gfx_fill(x, y + h - 2, w, 2, border);
  gfx_fill(x, y, 2, h, border);
  gfx_fill(x + w - 2, y, 2, h, border);
}

/* ------------------------------------------------------------------ World Rendering */
static inline color_t rgb24_to_565(int r, int g, int b) {
  return (color_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

/* A sprite repeated left to right across the screen, scrolled by scroll pixels */
static void draw_tiled(int spr, int scroll, int y) {
  SprInfo si;
  res_spr_info(spr, &si);
  if (si.w <= 0 || y >= gfx_y1 || y + si.h <= gfx_y0) return;
  int x = -(scroll % si.w);
  if (x > 0) x -= si.w;
  for (; x < SCREEN_W; x += si.w) draw_spr(spr, x, y, false);
}

static void draw_sky_and_backdrop(int shx, int shy) {
  int bg_idx = g.in_tunnel ? BG_TUNNEL_IDX : (g.world_id % BG_WORLD_COUNT);
  uint32_t c0 = BG_SKY_TOP[bg_idx];
  uint32_t c1 = BG_SKY_LOW[bg_idx];
  int r0 = (int)((c0 >> 16) & 255), g0 = (int)((c0 >> 8) & 255), b0 = (int)(c0 & 255);
  int r1 = (int)((c1 >> 16) & 255), g1 = (int)((c1 >> 8) & 255), b1 = (int)(c1 & 255);

  /* The original's sky: its first colour at the top, its second from 40% of the screen height down */
  if (gfx_y0 < GROUND_Y) {
    int y1 = gfx_y1 < GROUND_Y ? gfx_y1 : GROUND_Y;
    for (int y = gfx_y0; y < y1; y++) {
      int t = y < 144 ? y : 144;
      color_t c = rgb24_to_565(r0 + ((r1 - r0) * t) / 144, g0 + ((g1 - g0) * t) / 144, b0 + ((b1 - b0) * t) / 144);
      color_t *d = gfx_buf + (y - gfx_y0) * SCREEN_W;
      for (int x = 0; x < SCREEN_W; x++) d[x] = c;
    }
  }

  SprInfo si;
  int bg_spr = SPR_BG_PARIS + bg_idx;
  res_spr_info(bg_spr, &si);
  int ground = GROUND_Y + shy;
  int bg_y = ground - si.h;
  int sky_scroll = FX2I(g.world_x) / 10 + shx;
  if (!g.in_tunnel && bg_idx == 0) {
    draw_tiled(SPR_SKY_PARIS, sky_scroll, 0);
  } else if (!g.in_tunnel && bg_idx == 8) {
    SprInfo sk;
    res_spr_info(SPR_SKY_LA, &sk);
    draw_tiled(SPR_SKY_LA, sky_scroll, bg_y - sk.h);
    draw_spr(SPR_MOON_LA, 36, 6 + shy, false);
  }

  /* The world's backdrop tile, standing on the road, repeating as the horde runs */
  int scroll = FX2I(g.world_x) * (g.in_tunnel ? 11 : 7) / 20 + shx;
  if (scroll < 0) scroll = scroll % si.w + si.w;
  draw_tiled(bg_spr, scroll, bg_y);
  /* Pit chasm dark void below GROUND_Y */
  if (gfx_y1 > GROUND_Y - 2) {
    int y0 = gfx_y0 > GROUND_Y - 2 ? gfx_y0 : GROUND_Y - 2;
    color_t abyss = (g.world_id == 1 && !g.in_tunnel) ? 0x4944 : 0x1083;
    gfx_fill(0, y0, SCREEN_W, gfx_y1 - y0, abyss);
  }
}

static void draw_road_and_plats(int shx, int shy) {
  int ry = GROUND_Y + shy;
  if (gfx_y1 > ry && gfx_y0 < ry + 48) {
    int road_off = (FX2I(g.world_x)) & 63;
    for (int i = 0; i < MAX_SEGS; i++) {
      if (g.segs[i].x1 <= g.segs[i].x0) continue;
      int sx0 = FX2I(g.segs[i].x0) + shx;
      int sx1 = FX2I(g.segs[i].x1) + shx;
      if (sx1 <= 0 || sx0 >= SCREEN_W) continue;
      int start_x = sx0 - ((sx0 + road_off) & 63);
      for (int tx = start_x; tx < sx1; tx += 64) {
        draw_spr(SPR_ROAD, tx, ry, false);
      }
      /* Crisp curb edge clips at chasm boundaries */
      if (sx0 > 0) gfx_fill(sx0 - 64, ry, 64, 44, (g.world_id == 1) ? 0x4944 : 0x18C4);
      if (sx1 < SCREEN_W) gfx_fill(sx1, ry, 64, 44, (g.world_id == 1) ? 0x4944 : 0x18C4);
      if (sx0 > 0 && sx0 < SCREEN_W) gfx_fill(sx0, ry, 3, 44, 0x39E7);
      if (sx1 > 2 && sx1 <= SCREEN_W) gfx_fill(sx1 - 3, ry, 3, 44, 0x39E7);
    }
  }

  /* Elevated rooftop platforms */
  for (int i = 0; i < MAX_PLATS; i++) {
    Platform *p = &g.plats[i];
    if (p->w <= 0) continue;
    int px = FX2I(p->x) + shx;
    int py = FX2I(p->y) + shy;
    int pw = FX2I(p->w);
    if (px + pw <= 0 || px >= SCREEN_W) continue;
    if (py + 16 <= gfx_y0 || py >= gfx_y1) continue;
    for (int tx = px; tx < px + pw; tx += 48) {
      draw_spr(SPR_PLAT, tx, py, false);
    }
    /* Trim overhang past pw */
    int over = ((pw + 47) / 48) * 48 - pw;
    if (over > 0 && px + pw < SCREEN_W) {
      /* Redraw clean edge cap */
      gfx_fill(px + pw - 2, py, 2, 14, 0x2945);
    }
  }
}

static void draw_vehicles(int shx, int shy) {
  for (int i = 0; i < MAX_VEHICLES; i++) {
    Vehicle *v = &g.vehs[i];
    if (!v->active) continue;
    if (v->warn_t > 0) {
      /* Flashing '!' oncoming car warning on right edge! */
      if (((v->warn_t >> 2) & 1) == 0) {
        draw_spr(SPR_WARN, SCREEN_W - 18, GROUND_Y - 22 + shy, false);
      }
      continue;
    }
    int vx = FX2I(v->x) + shx;
    int vy = FX2I(v->y) + shy;
    if (vx < -96 || vx > SCREEN_W + 96) continue;
    int spr = SPR_CAR_TAXI;
    bool flip = false;
    switch (v->kind) {
      case VEH_CAR:
        spr = (v->sub_spr == 0) ? SPR_CAR_TAXI : (v->sub_spr == 1 ? SPR_CAR_WHITE : SPR_CAR_POLICE);
        break;
      case VEH_ONCOMING:
        spr = (v->sub_spr == 0) ? SPR_CAR_TAXI : (v->sub_spr == 1 ? SPR_CAR_POLICE : SPR_CAR_WHITE);
        flip = true; /* Drive headlights-first right-to-left! */
        break;
      case VEH_BUS:   spr = SPR_BUS; break;
      case VEH_TANK:  spr = SPR_TANK; break;
      case VEH_PLANE: spr = SPR_PLANE; break;
      case VEH_HELI:  spr = SPR_HELI; break;
    }
    draw_spr(spr, vx, vy, flip);

    /* Push-threshold badge above unflipped static vehicles (never on oncoming or flying heli) */
    if (!v->flipped && v->kind != VEH_ONCOMING && v->kind != VEH_HELI && !g.demo_mode) {
      int by = vy - v->h - 14;
      if (by + 14 > gfx_y0 && by < gfx_y1) {
        bool ok = (g.horde_count >= v->req) || (g.pwr != PWR_NONE && g.pwr != PWR_UFO && g.pwr != PWR_BALLOON);
        color_t bgc = ok ? 0x1D84 : 0xB800;
        draw_box(vx - 11, by, 22, 13, bgc, 0xFFFF);
        char nb[8];
        snprintf(nb, sizeof nb, "%d", v->req);
        draw_font_center(0, vx, by + 1, nb, 0xFFFF);
      }
    }
  }
}

static void draw_horde(int shx, int shy) {
  int frame4 = (int)((g.tick >> 2) & 3);
  int frame2 = (int)((g.tick >> 3) & 1);

  /* Powerup backdrop layer: Tsunami giant wave behind/under surfing zombies */
  if (g.pwr == PWR_TSUNAMI) {
    int ws = SPR_TSUNAMI_0 + ((g.tick >> 2) % 3);
    int wy = FX2I(g.wave_y) + shy + 4;
    draw_spr(ws, 92 + shx, wy, false);
    draw_spr(ws, 46 + shx, wy + 4, false);
  }

  /* Powerup: GiantZ merges horde into one towering multi-eyed laser zombie! */
  if (g.pwr == PWR_GIANTZ) {
    int gy = GROUND_Y + shy;
    for (int i = 0; i < MAX_ZOMBIES; i++) {
      if (g.z[i].alive) { gy = FX2I(g.z[i].y) + shy; break; }
    }
    /* Crackling purple laser beam shooting forward across the street! */
    int ly = gy - 30 + ((g.tick & 2) ? 1 : -1);
    for (int lx = 128 + shx; lx < SCREEN_W + 24; lx += 44) {
      draw_spr(SPR_LASER, lx, ly, false);
    }
    draw_spr(SPR_GIANTZ_0 + frame2, 88 + shx, gy, false);
    return;
  }

  /* Powerup: Chinese Dragon (scaly body segments + dragon head leading!) */
  if (g.pwr == PWR_DRAGON) {
    int segs = g.horde_count > 10 ? 10 : g.horde_count;
    if (segs < 2) segs = 2;
    for (int s = segs - 1; s >= 1; s--) {
      int dx = 104 - s * 11 + shx;
      int dy = FX2I(g.dragon_y) + ((s & 1) ? 4 : -4) + (((g.tick + s * 4) & 8) ? 3 : -3) + shy;
      draw_spr(SPR_DRAGON_BODY, dx, dy, false);
    }
    draw_spr(SPR_DRAGON_HEAD, 108 + shx, FX2I(g.dragon_y) + shy, false);
    return;
  }

  /* Draw individual zombies back-to-front */
  for (int i = MAX_ZOMBIES - 1; i >= 0; i--) {
    Zombie *z = &g.z[i];
    if (!z->alive) continue;
    int zx = FX2I(z->x) + shx;
    int zy = FX2I(z->y) + shy;
    int spr;
    if (g.pwr == PWR_NINJA) {
      spr = SPR_NINJA_0 + (((g.tick + z->anim) >> 3) & 1);
    } else if (g.pwr == PWR_QUARTERBACK) {
      spr = SPR_QB_0 + (((g.tick + z->anim) >> 3) & 1);
    } else if (g.pwr == PWR_GOLD) {
      spr = SPR_GOLD_0 + (((g.tick + z->anim) >> 3) & 1);
    } else if (g.pwr == PWR_BALLOON) {
      spr = SPR_BALLOON_0 + (((g.tick + z->anim) >> 4) & 1);
      zy -= 12;
    } else if (z->bite_t > 0) {
      spr = SPR_ZOMBIE_BITE;
    } else if (!z->on_ground && g.pwr != PWR_TSUNAMI) {
      spr = SPR_ZOMBIE_JUMP;
    } else {
      int rf = (int)(((g.tick + z->anim) >> 2) & 3);
      spr = (z->variant ? SPR_ZOMBIE2_RUN_0 : SPR_ZOMBIE_RUN_0) + rf;
    }
    draw_spr(spr, zx, zy, false);
  }

  /* UFO flying saucer hovering above horde + packed SPR_UFO_BEAM sprite */
  if (g.pwr == PWR_UFO) {
    int ux = 92 + shx;
    int uy = 46 + (((g.tick >> 3) & 1) ? 2 : 0) + shy;
    if (g.ufo_beam_t > 0) {
      draw_spr(SPR_UFO_BEAM, ux, uy + 66, false);
    }
    draw_spr(SPR_UFO_0 + frame2, ux, uy, false);
  }
  (void)frame4;
}

static void draw_hud(void) {
  if (gfx_y0 < 40) {
    /* Top semi-compact dark HUD bar */
    gfx_fill(0, 0, SCREEN_W, 24, 0x1083);
    gfx_fill(0, 24, SCREEN_W, 2, 0x39E7);

    /* Horde counter (left) */
    draw_spr(SPR_ZHEAD_HUD, 12, 12, false);
    char buf[32];
    snprintf(buf, sizeof buf, "x%d", g.horde_count);
    draw_font_shadow(1, 24, 5, buf, 0x87E0);

    /* Brain tank counter */
    draw_spr(SPR_BRAIN, 72, 12, false);
    int tank = ((g.prof ? g.prof->brains_tank : 0) + g.run_brains) % 100;
    snprintf(buf, sizeof buf, "%d/100", tank);
    draw_font_shadow(0, 84, 7, buf, 0xC7E8);

    /* Coins & Distance (right) */
    draw_spr(SPR_COIN_0, 174, 12, false);
    snprintf(buf, sizeof buf, "%d", g.run_coins);
    draw_font_shadow(1, 184, 5, buf, 0xFFE0);

    snprintf(buf, sizeof buf, "%dm", FX2I(g.dist_m));
    int dw = draw_font_width(1, buf);
    draw_font_shadow(1, SCREEN_W - dw - 6, 5, buf, 0xFFFF);
  }

  /* Active powerup countdown bar (y = 26..42) */
  if (g.pwr != PWR_NONE && g.pwr_max > 0 && gfx_y0 < 46 && gfx_y1 > 24) {
    int bx = 80, by = 26, bw = 160, bh = 16;
    draw_box(bx, by, bw, bh, 0x1083, 0xFFFF);
    int fill = (int)((uint32_t)(bw - 4) * g.pwr_t / g.pwr_max);
    if (fill > 0) gfx_fill(bx + 2, by + 2, fill, bh - 4, 0x05BF);
    draw_font_center_shadow(0, 160, by + 3, pwr_name(g.pwr), 0xFFFF);
  }

  /* Toast Banner (Mission Complete / World / Earthquake) */
  if (g.banner_t > 0 && (g.pwr == PWR_NONE || strcmp(g.banner, pwr_name(g.pwr)) != 0) && gfx_y0 < 68 && gfx_y1 > 44) {
    int bw = draw_font_width(1, g.banner) + 18;
    if (bw < 110) bw = 110;
    if (bw > 290) bw = 290;
    draw_box(160 - bw / 2, 46, bw, 18, 0x18C4, g.banner_col);
    draw_font_center_shadow(1, 160, 48, g.banner, g.banner_col);
  }

  /* Always-visible subtle Controls Bar in play */
  if (!g.demo_mode && gfx_y1 > SCREEN_H - 16) {
    gfx_fill_alpha(24, SCREEN_H - 14, SCREEN_W - 48, 13, 0x1083, 195);
    draw_font_center_shadow(0, 160, SCREEN_H - 12, "OK/UP JUMP  HOLD GLIDE  BACK PAUSE", 0xFFFF);
  }
}

void draw_world(bool show_hud) {
  int shx = 0, shy = 0;
  if (g.shake_t > 0 || g.quake_t > 0) {
    int amp = g.shake_t > 0 ? 3 : 2;
    shx = ((int)(g.tick * 7) % (amp * 2 + 1)) - amp;
    shy = ((int)(g.tick * 5) % (amp * 2 + 1)) - amp;
  }

  draw_sky_and_backdrop(shx, shy);
  draw_road_and_plats(shx, shy);

  /* Traffic lights on steel poles along city streets */
  for (int i = 0; i < MAX_LIGHTS; i++) {
    TrafficLight *tl = &g.lights[i];
    if (!tl->active) continue;
    int tx = FX2I(tl->x) + shx;
    int ty = FX2I(tl->y) + shy;
    if (tx < -16 || tx > SCREEN_W + 16) continue;
    gfx_fill(tx - 1, ty, 3, GROUND_Y + shy - ty, 0x4228);
    draw_spr(tl->green ? SPR_TRAFFIC_GRN : SPR_TRAFFIC_RED, tx, ty + 2, false);
  }

  /* Coins */
  int cf = (int)((g.tick >> 2) & 3);
  for (int i = 0; i < MAX_COINS; i++) {
    if (!g.coins[i].active) continue;
    int cx = FX2I(g.coins[i].x) + shx;
    int cy = FX2I(g.coins[i].y) + shy;
    if (cx > -12 && cx < SCREEN_W + 12) draw_spr(SPR_COIN_0 + cf, cx, cy, false);
  }

  /* Spinning rainbow '?' Z-Boxes */
  int zf = (int)((g.tick >> 2) & 3);
  for (int i = 0; i < MAX_ZBOXES; i++) {
    if (!g.zboxes[i].active) continue;
    int bx = FX2I(g.zboxes[i].x) + shx;
    int by = FX2I(g.zboxes[i].y) + shy + (((g.tick >> 3) & 1) ? -2 : 2);
    if (bx > -20 && bx < SCREEN_W + 20) draw_spr(SPR_ZBOX_0 + zf, bx, by, false);
  }

  /* Civilians + HELP! callout */
  for (int i = 0; i < MAX_CIVS; i++) {
    Civilian *c = &g.civs[i];
    if (!c->active) continue;
    int cx = FX2I(c->x) + shx;
    int cy = FX2I(c->y) + shy;
    if (cx < -24 || cx > SCREEN_W + 24) continue;
    int hop = ((c->panic_t >> 2) & 1) ? -2 : 0;
    draw_spr(SPR_CIV_0 + (c->variant & 3), cx, cy + hop, false);
    if ((c->panic_t & 31) < 16 && cx > 120 && cx < 300) {
      draw_spr(SPR_HELP, cx + 8, cy - 24, false);
    }
  }

  /* Vehicles */
  draw_vehicles(shx, shy);

  /* Bombs */
  int bf = (int)((g.tick >> 3) & 1);
  for (int i = 0; i < MAX_BOMBS; i++) {
    Bomb *b = &g.bombs[i];
    if (!b->active) continue;
    int bx = FX2I(b->x) + shx;
    int by = FX2I(b->y) + shy;
    if (bx < -24 || bx > SCREEN_W + 24) continue;
    draw_spr(b->parachute ? SPR_PBOMB : (SPR_BOMB_0 + bf), bx, by, false);
  }

  /* Zombie Horde & Active Powerup Visuals */
  draw_horde(shx, shy);

  /* Explosions, Katana Slashes, Pop Text */
  for (int i = 0; i < MAX_FX; i++) {
    Fx *f = &g.fx[i];
    if (!f->active) continue;
    int fx = FX2I(f->x) + shx;
    int fy = FX2I(f->y) + shy;
    if (f->kind == 0) {
      draw_spr(f->t > f->max_t / 2 ? SPR_EXPLODE_0 : SPR_EXPLODE_1, fx, fy, false);
    } else if (f->kind == 1) {
      draw_spr(SPR_SLASH, fx, fy, false);
    } else if (f->kind == 2 && f->text[0]) {
      draw_font_center_shadow(0, fx, fy, f->text, 0xFFE0);
    }
  }

  if (show_hud) draw_hud();
}
