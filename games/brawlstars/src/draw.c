/* Arena drawing: tiles, Brawlers, effects, HUD. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "data.h"
#include "draw.h"
#include "game.h"
#include "res.h"

static inline void plot(int x, int y, color_t c) {
  if (y >= gfx_y0 && y < gfx_y1 && x >= 0 && x < SCREEN_W)
    gfx_buf[(y - gfx_y0) * SCREEN_W + x] = c;
}

static void draw_ring(int cx, int cy, int r, color_t c) {
  /* Crisp elliptical Brawl Stars ground ring (1.0 x 0.65 perspective) */
  for (int deg = 0; deg < 360; deg += 15) {
    float a = (float)deg * 0.017453f;
    int px = cx + (int)roundf(cosf(a) * (float)r);
    int py = cy + (int)roundf(sinf(a) * (float)r * 0.62f);
    plot(px, py, c);
    plot(px + 1, py, c);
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

static inline color_t blend565(color_t dst, color_t src, int alpha) {
  if (alpha >= 256) return src;
  if (alpha <= 0) return dst;
  int ia = 256 - alpha;
  int r = (((src >> 11) & 31) * alpha + ((dst >> 11) & 31) * ia) >> 8;
  int g = (((src >> 5) & 63) * alpha + ((dst >> 5) & 63) * ia) >> 8;
  int b = ((src & 31) * alpha + (dst & 31) * ia) >> 8;
  return (color_t)((r << 11) | (g << 5) | b);
}

static void draw_spr_alpha(int spr, int x, int y, int alpha) {
  if (alpha >= 256) { draw_spr(spr, x, y); return; }
  if (alpha <= 0) return;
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
      if (k || opaque) d[xx] = blend565(d[xx], res_u16(pal + k * 2), alpha);
    }
  }
}

int draw_bsfont_width(int fidx, const char *s) {
  BSFont f;
  res_font(fidx, &f);
  int w = 0;
  for (; *s; s++) {
    BSFontGlyph g;
    res_glyph(&f, *s, &g);
    w += g.adv;
  }
  return w;
}

void draw_bsfont(int fidx, int x, int y, const char *s, color_t col) {
  BSFont f;
  res_font(fidx, &f);
  if (y + f.line_h + 4 <= gfx_y0 || y - 4 >= gfx_y1) return;
  for (; *s; s++) {
    BSFontGlyph gl;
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

void draw_bsfont_outline(int fidx, int x, int y, const char *s, color_t col, color_t out_col) {
  draw_bsfont(fidx, x - 1, y, s, out_col);
  draw_bsfont(fidx, x + 1, y, s, out_col);
  draw_bsfont(fidx, x, y - 1, s, out_col);
  draw_bsfont(fidx, x, y + 1, s, out_col);
  draw_bsfont(fidx, x, y + 2, s, out_col);
  draw_bsfont(fidx, x, y, s, col);
}

void draw_bsfont_center(int fidx, int cx, int y, const char *s, color_t col, color_t out_col) {
  draw_bsfont_outline(fidx, cx - draw_bsfont_width(fidx, s) / 2, y, s, col, out_col);
}

/* Sprite for a Brawler's facing (8 ways from its aim) and pose (idle, or 4 walk frames) */
static int body_sprite(const Fighter *f) {
  int d = (int)floorf(f->aim_a * (float)BODY_DIRS / 6.2831853f + 0.5f);
  d = ((d % BODY_DIRS) + BODY_DIRS) % BODY_DIRS;
  int fr = 0;
  if (bs.tick - f->walk_tick <= 2u) {
    int ms = (int)(f->walk_t * 1000.0f) % BS_WALK_MS[f->brawler];
    fr = 1 + ms * (BODY_FRAMES - 1) / BS_WALK_MS[f->brawler];
  }
  int red = f->team != bs.f[0].team ? BS_BODY_RED[f->brawler] : -1;
  int base = red >= 0 ? SPR_BODY_RED_0 + red * BODY_DIRS * BODY_FRAMES : SPR_BODY_0 + f->brawler * BODY_DIRS * BODY_FRAMES;
  return base + d * BODY_FRAMES + fr;
}

static void draw_fighter_unit(const Fighter *f, int camx, int camy) {
  if (!f->active || !f->alive) return;
  if (!f->is_player && game_is_hidden(f, bs.f[0].team, bs.f[0].x, bs.f[0].y)) return;

  int sx = (int)f->x - camx;
  int sy = (int)f->y - camy;
  if (sx < -24 || sx > SCREEN_W + 24 || sy < -28 || sy > SCREEN_H + 24) return;

  /* Smooth bush fade: enemies fade 256 -> 0 over 0.35s when entering bushes at range;
     friendly brawlers smoothly dim to translucent (140) while hidden in bushes. */
  int alpha = 256;
  if (f->bush_t > 0.0f) {
    float u = f->bush_t / 0.35f;
    if (u > 1.0f) u = 1.0f;
    if (f->team != bs.f[0].team) {
      float dx = f->x - bs.f[0].x, dy = f->y - bs.f[0].y;
      if (dx * dx + dy * dy > 34.0f * 34.0f) {
        alpha = (int)((1.0f - u) * 256.0f);
        if (alpha <= 4) return;
      }
    } else {
      alpha = 256 - (int)(u * 116.0f);
    }
  }

  /* Ground rings: Super glow + team indicator */
  if (alpha > 96) {
    if (f->super_pct >= 100.0f) {
      draw_ring(sx, sy + 5, 12 + (int)((bs.tick / 8) & 1), 0xFFE0);
    }
    color_t rcol_ring = f->is_player ? 0x37FF : (f->team == bs.f[0].team ? 0x3C9F : 0xF945);
    draw_ring(sx, sy + 5, 9, rcol_ring);
  }

  /* Live player aim pointer */
  if (f->is_player) {
    int ax = sx + (int)roundf(cosf(f->aim_a) * 14.0f);
    int ay = sy + (int)roundf(sinf(f->aim_a) * 12.0f);
    gfx_fill(ax - 2, ay - 2, 4, 4, 0xFFFF);
  }

  /* Leap height offset */
  int lift = 0;
  if (f->dash_t > 0.0f && f->dash_leap) {
    float u = f->dash_t / 0.45f;
    lift = (int)(24.0f * 4.0f * u * (1.0f - u));
  }

  /* The Brawler's model, facing its aim, walking while it moves (flickers while Leon is invisible) */
  int body = body_sprite(f);
  SprInfo bi;
  res_spr_info(body, &bi);
  int top = sy + 5 - lift + bi.oy;
  if (f->invis_t <= 0.0f || (bs.tick & 2)) {
    draw_spr_alpha(body, sx, sy + 5 - lift, alpha);
  }
  if (f->hurt_t > 0.0f) {
    gfx_fill_alpha(sx + bi.ox, top, bi.w, bi.h, 0xFFFF, 110);
  }
  if (f->stun_t > 0.0f) {
    draw_spr(SPR_HIT, sx, top - 4);
  }
  if (f->poison_t > 0.0f) {
    gfx_fill(sx + 6, top + 2, 4, 4, 0x37E3);
  }

  /* Overhead HP bar + Ammo bar (for player) */
  int bw = 22;
  int bx = sx - bw / 2, by = top - 6;
  gfx_fill_alpha(bx - 1, by - 1, bw + 2, 5, 0x0841, alpha);
  int hw = (f->hp * bw) / (f->max_hp > 0 ? f->max_hp : 1);
  if (hw < 0) hw = 0;
  if (hw > bw) hw = bw;
  color_t hcol = f->is_player ? 0x3FE6 : (f->team == bs.f[0].team ? 0x3C9F : 0xF945);
  gfx_fill_alpha(bx, by, hw, 3, hcol, alpha);

  if (f->is_player) {
    for (int k = 0; k < 3; k++) {
      float seg = f->ammo - (float)k;
      if (seg < 0.0f) seg = 0.0f;
      if (seg > 1.0f) seg = 1.0f;
      int ax = bx + k * 8;
      gfx_fill(ax, by + 4, 6, 2, 0x2104);
      if (seg > 0.05f) gfx_fill(ax, by + 4, (int)(seg * 6.0f), 2, seg >= 0.99f ? 0xFD20 : 0xAD55);
    }
  }

  /* Mode objective counter badge above head (Gems / Power Cubes / Bounty Stars) */
  if (bs.mode == MODE_GEMGRAB && f->gems > 0) {
    char gb[8];
    snprintf(gb, sizeof gb, "%u", f->gems);
    draw_spr(SPR_GEM, sx - 6, by - 7);
    draw_bsfont_outline(0, sx + 2, by - 12, gb, 0xF81F, 0x0000);
  } else if (bs.mode == MODE_SHOWDOWN && f->cubes > 0) {
    char cb[8];
    snprintf(cb, sizeof cb, "%u", f->cubes);
    gfx_fill(sx - 9, by - 11, 7, 7, 0x3FE6);
    draw_bsfont_outline(0, sx, by - 12, cb, 0x3FE6, 0x0000);
  } else if (bs.mode == MODE_BOUNTY) {
    char sb[8];
    snprintf(sb, sizeof sb, "%u", f->bounty);
    draw_spr(SPR_STAR, sx - 6, by - 7);
    draw_bsfont_outline(0, sx + 2, by - 12, sb, 0xFFE0, 0x0000);
  }
}

void draw_battle(void) {
  int camx = (int)bs.cam_x;
  int camy = (int)bs.cam_y;
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, 0x1082);

  /* 1. Themed Arena Ground Floor */
  color_t g1 = bs.theme == 0 ? 0x8B4A : (bs.theme == 2 ? 0x3C65 : 0xC50B);
  color_t g2 = bs.theme == 0 ? 0x7ACA : (bs.theme == 2 ? 0x44E6 : 0xBC8A);
  int tx0 = camx / TILE_PX;
  int tx1 = (camx + SCREEN_W) / TILE_PX + 1;
  int ty0 = camy / TILE_PX;
  int ty1 = (camy + SCREEN_H) / TILE_PX + 2;
  if (tx0 < 0) tx0 = 0;
  if (ty0 < 0) ty0 = 0;
  if (tx1 > bs.map_w) tx1 = bs.map_w;
  if (ty1 > bs.map_h) ty1 = bs.map_h;

  for (int ty = ty0; ty < ty1; ty++) {
    int sy = ty * TILE_PX - camy;
    if (sy + TILE_PX <= gfx_y0 || sy >= gfx_y1) continue;
    for (int tx = tx0; tx < tx1; tx++) {
      int sx = tx * TILE_PX - camx;
      uint8_t t = bs.tiles[ty * bs.map_w + tx];
      if (t == TILE_WATER) {
        draw_spr(SPR_T_WATER, sx, sy);
      } else {
        gfx_fill(sx, sy, TILE_PX, TILE_PX, ((tx + ty) & 1) ? g1 : g2);
      }
    }
  }

  /* Brawl Ball midfield line and goals */
  if (bs.mode == MODE_BRAWLBALL) {
    int my = bs.map_h * TILE_PX / 2 - camy;
    gfx_fill(-camx, my, bs.map_w * TILE_PX, 2, 0xE73C);
    int gx = (bs.goal_x0 + bs.goal_x1 + 1) * TILE_PX / 2 - camx;
    draw_spr(SPR_GOAL_RED, gx, 6 - camy);
    draw_spr(SPR_GOAL_BLUE, gx, bs.map_h * TILE_PX - 8 - camy);
  }
  /* Gem Grab Center Mine */
  if (bs.mode == MODE_GEMGRAB) {
    draw_spr(SPR_T_GEMMINE, (int)bs.gem_x - camx - 12, (int)bs.gem_y - camy - 8);
  }

  /* 2. Ground Area Effects (Acid puddles, Spike slow field, Bo mines, Tara vortex) */
  for (int i = 0; i < MAX_AREAS; i++) {
    const AreaFx *a = &bs.areas[i];
    if (!a->active) continue;
    if (a->kind == AREA_MINE && a->team != bs.f[0].team) continue;
    int sx = (int)a->x - camx, sy = (int)a->y - camy;
    int r = (int)a->r;
    if (a->kind == AREA_PUDDLE) {
      gfx_fill_alpha(sx - r / 2, sy - r / 3, r, r * 2 / 3, a->team == 0 ? 0x3C9F : 0xF945, 110);
      draw_ring(sx, sy, r / 2, a->team == 0 ? 0x5FFF : 0xFBE0);
    } else if (a->kind == AREA_SLOW) {
      gfx_fill_alpha(sx - r / 2, sy - r / 3, r, r * 2 / 3, 0x3FE6, 90);
      draw_ring(sx, sy, r / 2, 0x2E43);
    } else if (a->kind == AREA_MINE) {
      draw_ring(sx, sy, 8, 0xFFE0);
      gfx_fill(sx - 2, sy - 2, 5, 5, 0xFD20);
    } else if (a->kind == AREA_VORTEX) {
      gfx_fill_alpha(sx - r / 2, sy - r / 2, r, r, 0x919F, 130);
      draw_ring(sx, sy, r / 2, 0xF81F);
    } else if (a->kind == AREA_BOOM) {
      draw_spr(SPR_HIT, sx, sy);
    }
  }

  /* 3. Row-by-row 2.5D Walls, Bushes, Power Cube Boxes */
  int bush_spr = bs.theme == 0 ? SPR_T_BUSH_M : SPR_T_BUSH_Y; /* RespawningForest per environment */
  int wall_spr = bs.theme == 0 ? SPR_T_MINE_WALL : SPR_T_WALL;
  for (int ty = ty0; ty < ty1; ty++) {
    int sy = ty * TILE_PX - camy;
    if (sy + 24 <= gfx_y0 || sy - 10 >= gfx_y1) continue;
    for (int tx = tx0; tx < tx1; tx++) {
      int sx = tx * TILE_PX - camx;
      uint8_t t = bs.tiles[ty * bs.map_w + tx];
      if (t == TILE_WALL) draw_spr(wall_spr, sx, sy);
      else if (t == TILE_CACTUS) draw_spr(SPR_T_CACTUS, sx, sy);
      else if (t == TILE_BARREL) draw_spr(SPR_T_BARREL, sx, sy);
      else if (t == TILE_FENCE) draw_spr(SPR_T_FENCE, sx, sy);
      else if (t == TILE_STONE) draw_spr(SPR_T_STONE, sx, sy);
      else if (t == TILE_BUSH) draw_spr(bush_spr, sx, sy);
      else if (t == TILE_FOREST) draw_spr(SPR_T_BUSH_G, sx, sy);
      else if (t == TILE_BONES) draw_spr(SPR_T_BONES, sx, sy);
      else if (t == TILE_DECO) draw_spr(SPR_T_DECO, sx + 1, sy);
    }
  }

  /* Showdown Power Cube Boxes with HP bars */
  for (int i = 0; i < bs.n_boxes; i++) {
    const PowerBox *b = &bs.boxes[i];
    if (!b->active) continue;
    int sx = b->tx * TILE_PX - camx, sy = b->ty * TILE_PX - camy;
    if (sx < -20 || sx > SCREEN_W + 20 || sy < -24 || sy > SCREEN_H + 20) continue;
    draw_spr(SPR_T_POWERBOX, sx, sy);
    if (b->hp < b->max_hp) {
      gfx_fill(sx, sy - 7, 16, 3, 0x0841);
      gfx_fill(sx + 1, sy - 6, (b->hp * 14) / b->max_hp, 2, 0xFFE0);
    }
  }

  /* Heist Safes */
  if (bs.mode == MODE_HEIST) {
    draw_spr(SPR_T_SAFE, (int)bs.safe_bx - camx - 13, (int)bs.safe_by - camy - 14);
    draw_spr(SPR_T_SAFE, (int)bs.safe_rx - camx - 13, (int)bs.safe_ry - camy - 14);
  }

  /* 4. Pickups (Gems, Power Cubes, Blue Star) and Brawl Ball */
  for (int i = 0; i < MAX_PICKUPS; i++) {
    const Pickup *pk = &bs.pickups[i];
    if (!pk->active) continue;
    int sx = (int)pk->x - camx;
    int sy = (int)pk->y - camy + (int)(sinf(pk->bob) * 2.0f);
    if (pk->kind == PICK_GEM) draw_spr(SPR_GEM, sx, sy);
    else if (pk->kind == PICK_CUBE) {
      gfx_fill(sx - 5, sy - 5, 10, 10, 0x13A2);
      gfx_fill(sx - 4, sy - 4, 8, 8, 0x3FE6);
      gfx_fill(sx - 2, sy - 2, 4, 4, 0xB7F5);
    } else {
      draw_spr(SPR_STAR, sx, sy);
    }
  }
  if (bs.ball.active) {
    draw_spr(SPR_BALL, (int)bs.ball.x - camx, (int)bs.ball.y - camy);
  }

  /* 5. Summoned Pets (Bruce Bear, Scrappy Turret, Pam Heal Station, Penny Mortar) */
  for (int i = 0; i < MAX_PETS; i++) {
    const Pet *pt = &bs.pets[i];
    if (!pt->active) continue;
    int sx = (int)pt->x - camx, sy = (int)pt->y - camy;
    color_t tc = pt->team == bs.f[0].team ? 0x3C9F : 0xF945;
    if (pt->kind == 2) draw_ring(sx, sy, 36, 0x3FE6);
    draw_ring(sx, sy + 3, 8, tc);
    gfx_rrect(sx - 6, sy - 7, 12, 12, 4, pt->kind == 0 ? 0xC1C3 : (pt->kind == 2 ? 0x3FE6 : 0xFC80), 256);
    gfx_fill(sx - 8, sy - 11, 16, 3, 0x0841);
    gfx_fill(sx - 7, sy - 10, (pt->hp * 14) / (pt->max_hp > 0 ? pt->max_hp : 1), 2, tc);
  }

  /* 6. Y-Sorted Fighters */
  int ord[MAX_FIGHTERS], nf = 0;
  for (int i = 0; i < bs.n_fighters; i++) {
    if (bs.f[i].active && bs.f[i].alive) ord[nf++] = i;
  }
  for (int a = 1; a < nf; a++) {
    int k = ord[a], b = a - 1;
    while (b >= 0 && bs.f[ord[b]].y > bs.f[k].y) { ord[b + 1] = ord[b]; b--; }
    ord[b + 1] = k;
  }
  for (int i = 0; i < nf; i++) draw_fighter_unit(&bs.f[ord[i]], camx, camy);

  /* 7. Projectiles */
  for (int i = 0; i < MAX_PROJS; i++) {
    const Proj *p = &bs.projs[i];
    if (!p->active) continue;
    int sx = (int)p->x - camx;
    int sy = (int)(p->y - p->z) - camy;
    if (sx < -12 || sx > SCREEN_W + 12 || sy < -12 || sy > SCREEN_H + 12) continue;
    int spr = (p->team == bs.f[0].team) ? SPR_PROJ_BLUE : SPR_PROJ_RED;
    if (p->style == 9 || p->style == 6) spr = SPR_PROJ_ORB;
    else if (p->style == 11 || p->style == 4) spr = SPR_PROJ_STAR;
    draw_spr(spr, sx, sy);
  }

  /* 8. Showdown Shrinking Poison Gas Border */
  if (bs.mode == MODE_SHOWDOWN && bs.gas_margin > 0.1f) {
    int mpx = (int)(bs.gas_margin * TILE_PX);
    int gx0 = mpx - camx, gx1 = bs.map_w * TILE_PX - mpx - camx;
    int gy0 = mpx - camy, gy1 = bs.map_h * TILE_PX - mpx - camy;
    if (gx0 > 0) gfx_fill_alpha(0, 0, gx0, SCREEN_H, 0x2E43, 130);
    if (gx1 < SCREEN_W) gfx_fill_alpha(gx1, 0, SCREEN_W - gx1, SCREEN_H, 0x2E43, 130);
    if (gy0 > 0) gfx_fill_alpha(0, 0, SCREEN_W, gy0, 0x2E43, 130);
    if (gy1 < SCREEN_H) gfx_fill_alpha(0, gy1, SCREEN_W, SCREEN_H - gy1, 0x2E43, 130);
    /* Skull markers along visible gas edge */
    if (gx0 > 4 && gx0 < SCREEN_W - 4) draw_spr(SPR_POISON, gx0, 120);
    if (gx1 > 4 && gx1 < SCREEN_W - 4) draw_spr(SPR_POISON, gx1, 120);
  }

  /* 9. Top Brawl Stars HUD */
  gfx_fill_alpha(0, 0, SCREEN_W, 20, 0x0841, 195);
  char hbuf[40];
  if (bs.mode == MODE_GEMGRAB) {
    draw_spr(SPR_GEM, 12, 10);
    snprintf(hbuf, sizeof hbuf, "%d", bs.blue_score);
    draw_bsfont_outline(1, 22, 3, hbuf, 0x5FFF, 0x0000);
    snprintf(hbuf, sizeof hbuf, "%d", bs.red_score);
    draw_bsfont_outline(1, SCREEN_W - 36, 3, hbuf, 0xF945, 0x0000);
    draw_spr(SPR_GEM, SCREEN_W - 12, 10);
    if (bs.countdown_team >= 0) {
      snprintf(hbuf, sizeof hbuf, "COUNTDOWN %d", (int)ceilf(bs.countdown_t));
      draw_bsfont_center(1, 160, 3, hbuf, bs.countdown_team == 0 ? 0x5FFF : 0xF945, 0x0000);
    } else {
      draw_bsfont_center(0, 160, 5, "GEM GRAB", 0xF81F, 0x0000);
    }
  } else if (bs.mode == MODE_SHOWDOWN) {
    snprintf(hbuf, sizeof hbuf, "ALIVE %d", bs.alive_count);
    draw_bsfont_outline(1, 8, 3, hbuf, 0x3FE6, 0x0000);
    snprintf(hbuf, sizeof hbuf, "CUBES %u", bs.f[0].cubes);
    draw_bsfont_outline(1, SCREEN_W - 76, 3, hbuf, 0xFFE0, 0x0000);
    draw_bsfont_center(0, 160, 5, "SHOWDOWN", 0xFFE0, 0x0000);
  } else if (bs.mode == MODE_BRAWLBALL) {
    snprintf(hbuf, sizeof hbuf, "%d", bs.blue_score);
    draw_bsfont_outline(1, 14, 3, hbuf, 0x5FFF, 0x0000);
    snprintf(hbuf, sizeof hbuf, "%d", bs.red_score);
    draw_bsfont_outline(1, SCREEN_W - 30, 3, hbuf, 0xF945, 0x0000);
    int rem = (int)ceilf(MATCH_BALL_S - bs.match_t); if (rem < 0) rem = 0;
    snprintf(hbuf, sizeof hbuf, "%d:%02d", rem / 60, rem % 60);
    draw_bsfont_center(1, 160, 3, hbuf, 0xFFE0, 0x0000);
  } else if (bs.mode == MODE_BOUNTY) {
    int rem = (int)ceilf(MATCH_BOUNTY_S - bs.match_t); if (rem < 0) rem = 0;
    snprintf(hbuf, sizeof hbuf, "%d", bs.blue_score);
    draw_bsfont_outline(1, 14, 3, hbuf, 0x5FFF, 0x0000);
    snprintf(hbuf, sizeof hbuf, "%d:%02d", rem / 60, rem % 60);
    draw_bsfont_center(1, 160, 3, hbuf, 0xFFE0, 0x0000);
    snprintf(hbuf, sizeof hbuf, "%d", bs.red_score);
    draw_bsfont_outline(1, SCREEN_W - 30, 3, hbuf, 0xF945, 0x0000);
  } else if (bs.mode == MODE_HEIST) {
    int bp = (bs.safe_blue_hp * 100) / bs.safe_max_hp;
    int rp = (bs.safe_red_hp * 100) / bs.safe_max_hp;
    snprintf(hbuf, sizeof hbuf, "BLUE %d%%", bp);
    draw_bsfont_outline(0, 8, 5, hbuf, 0x5FFF, 0x0000);
    snprintf(hbuf, sizeof hbuf, "RED %d%%", rp);
    draw_bsfont_outline(0, SCREEN_W - 64, 5, hbuf, 0xF945, 0x0000);
    int rem = (int)ceilf(MATCH_HEIST_S - bs.match_t); if (rem < 0) rem = 0;
    snprintf(hbuf, sizeof hbuf, "%d:%02d", rem / 60, rem % 60);
    draw_bsfont_center(1, 160, 3, hbuf, 0xFFE0, 0x0000);
  }

  /* 10. Super Gauge Pill (bottom-right above keybar) */
  int sp = (int)bs.f[0].super_pct;
  bool sready = sp >= 100;
  gfx_rrect(SCREEN_W - 86, SCREEN_H - 34, 80, 18, 6, sready ? 0xFFE0 : 0x18C5, 230);
  if (!sready) gfx_fill(SCREEN_W - 84, SCREEN_H - 32, (sp * 76) / 100, 14, 0xFD20);
  gfx_rrect_outline(SCREEN_W - 86, SCREEN_H - 34, 80, 18, 6, 1, sready ? 0xFFFF : 0xFFE0, 256);
  draw_bsfont_center(0, SCREEN_W - 46, SCREEN_H - 30, sready ? "SUPER!" : "SUPER", sready ? 0x0000 : 0xFFFF, sready ? 0xFFE0 : 0x0000);

  /* Match Banner */
  if (bs.banner_t > 0.0f && bs.banner[0]) {
    gfx_rrect(56, 94, 208, 36, 8, 0x10A4, 230);
    gfx_rrect_outline(56, 94, 208, 36, 8, 2, 0xFFE0, 256);
    draw_bsfont_center(1, 160, 104, bs.banner, 0xFFE0, 0x0000);
  }

  /* Respawn notice */
  if (!bs.f[0].alive && bs.mode != MODE_SHOWDOWN && !bs.finished) {
    char rb[24];
    snprintf(rb, sizeof rb, "RESPAWN %d", (int)ceilf(bs.f[0].respawn_t));
    draw_bsfont_center(1, 160, 142, rb, 0xFFFF, 0x0000);
  }

  /* Bottom key hint bar */
  gfx_fill(0, SCREEN_H - 13, SCREEN_W, 13, 0x0841);
  gfx_text_center(&np_font_small, SCREEN_W / 2, SCREEN_H - 2,
                  "Arrows move   OK attack   Shift Super   Back pause", 0xCE79, 256);
}
