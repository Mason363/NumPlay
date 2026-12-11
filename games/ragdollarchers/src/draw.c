/* Strip renderer for Ragdoll Archers: the original's sprites, shading, tower and HUD, drawn from Box2D bodies. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "arrows.h"
#include "data.h"
#include "draw.h"
#include "game.h"
#include "res.h"
#include "world.h"

/* Pixels per metre the sprites were packed for: Scene.unity's 3.479 m half-height on 240 rows */
#define PPM_BASE (240.0f / (2.0f * 3.4786568f))

#define C_TILE0   0x738E /* #737373: Square.Rounded at 0.45 */
#define C_TILE1   0x7BCF /* #787878: at 0.47 */
#define C_PILE    0x5ACB /* #595959: the co-op floor's piles */
#define C_HP      0xE228 /* #E64545 */
#define C_HP_DARK 0x7104 /* #732323 */
#define C_ST      0x4CBF /* #4C95FF */
#define C_ST_DARK 0x224F /* #26497F */
#define C_JUMP    0xCE79 /* #CFCFCF */
#define C_JUMP_T  0x8410 /* #808080 */
#define C_STRING  0xFE50 /* #FFCA81 */
#define C_DECK    0x9CD3 /* #999999 */

static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* Multiplies a colour by r, g, b in 0..256 */
static color_t tint565(color_t c, int r, int g, int b) {
  int cr = (c >> 11) & 31, cg = (c >> 5) & 63, cb = c & 31;
  cr = cr * r >> 8;
  cg = cg * g >> 8;
  cb = cb * b >> 8;
  return (color_t)((cr << 11) | (cg << 5) | cb);
}

/* ------------------------------------------------------------------ Sprites */
void draw_pic(int pic, int x, int y) {
  Pic p;
  res_pic_info(pic, &p);
  int y0 = y > gfx_y0 ? y : gfx_y0;
  int y1 = y + p.h < gfx_y1 ? y + p.h : gfx_y1;
  int x0 = x > 0 ? x : 0;
  int x1 = x + p.w < SCREEN_W ? x + p.w : SCREEN_W;
  if (y0 >= y1 || x0 >= x1) return;
  const uint8_t *pal = res_pic_pal_bytes(pic);
  const uint8_t *px = res_pic_pixels(pic);
  for (int yy = y0; yy < y1; yy++) {
    uint32_t row = (uint32_t)(yy - y) * p.w;
    color_t *d = gfx_buf + (yy - gfx_y0) * SCREEN_W;
    for (int xx = x0; xx < x1; xx++) {
      uint32_t at = row + (uint32_t)(xx - x);
      unsigned k = (px[at >> 1] >> ((at & 1) * 4)) & 15u;
      if (k) d[xx] = res_pal_color(pal, k);
    }
  }
}

/* Rotated, scaled sprite around its pivot; rgb tints it (256 = as packed) */
static void pic_at(int pic, float sx, float sy, float scale, float sn, float cs, bool flip, int tr, int tg, int tb) {
  if (scale < 0.05f) return;
  Pic p;
  res_pic_info(pic, &p);
  float px = p.px4 * 0.25f, py = p.py4 * 0.25f;
  float ex = fmaxf(px, (float)p.w - px), ey = fmaxf(py, (float)p.h - py);
  float r = sqrtf(ex * ex + ey * ey) * scale + 1.0f;
  int y0 = (int)floorf(sy - r), y1 = (int)ceilf(sy + r);
  int x0 = (int)floorf(sx - r), x1 = (int)ceilf(sx + r);
  if (y1 <= gfx_y0 || y0 >= gfx_y1 || x1 <= 0 || x0 >= SCREEN_W) return;
  y0 = clampi(y0, gfx_y0, gfx_y1);
  y1 = clampi(y1, gfx_y0, gfx_y1);
  x0 = clampi(x0, 0, SCREEN_W);
  x1 = clampi(x1, 0, SCREEN_W);
  const uint8_t *palb = res_pic_pal_bytes(pic);
  color_t pal[16];
  for (int i = 0; i < p.ncol && i < 16; i++) {
    color_t c = res_pal_color(palb, (unsigned)i);
    pal[i] = (tr == 256 && tg == 256 && tb == 256) ? c : tint565(c, tr, tg, tb);
  }
  const uint8_t *pix = res_pic_pixels(pic);
  float inv = 1.0f / scale, fl = flip ? -1.0f : 1.0f;
  int32_t dux = (int32_t)lroundf(cs * inv * fl * 65536.0f);
  int32_t dvx = (int32_t)lroundf(-sn * inv * 65536.0f);
  int32_t duy = (int32_t)lroundf(sn * inv * fl * 65536.0f);
  int32_t dvy = (int32_t)lroundf(cs * inv * 65536.0f);
  float fx = (float)x0 + 0.5f - sx, fy = (float)y0 + 0.5f - sy;
  int32_t u0 = (int32_t)lroundf(((fx * cs + fy * sn) * inv * fl + px) * 65536.0f);
  int32_t v0 = (int32_t)lroundf(((-fx * sn + fy * cs) * inv + py) * 65536.0f);
  uint32_t w = p.w, h = p.h;
  for (int yy = y0; yy < y1; yy++, u0 += duy, v0 += dvy) {
    color_t *d = gfx_buf + (yy - gfx_y0) * SCREEN_W;
    int32_t u = u0, v = v0;
    for (int xx = x0; xx < x1; xx++, u += dux, v += dvx) {
      if (u < 0 || v < 0) continue;
      uint32_t iu = (uint32_t)u >> 16, iv = (uint32_t)v >> 16;
      if (iu >= w || iv >= h) continue;
      uint32_t at = iv * w + iu;
      unsigned k = (pix[at >> 1] >> ((at & 1) * 4)) & 15u;
      if (k) d[xx] = pal[k];
    }
  }
}

void draw_pic_at(int pic, float sx, float sy, float scale, float sn, float cs, bool flip) {
  pic_at(pic, sx, sy, scale, sn, cs, flip, 256, 256, 256);
}

/* ------------------------------------------------------------------ Boncegro */
int text_h(int font) {
  BFont f;
  res_font(font, &f);
  return f.cap_h;
}

int text_w(int font, const char *s) {
  BFont f;
  res_font(font, &f);
  int w = 0, last = 0;
  for (; *s; s++) {
    BFontGlyph gl;
    res_glyph(&f, *s, &gl);
    w += gl.adv;
    last = gl.adv - gl.w;
  }
  return w - (last > 0 ? last : 0);
}

void text(int font, int x, int y, const char *s, color_t col) {
  BFont f;
  res_font(font, &f);
  if (y + f.cap_h + 4 <= gfx_y0 || y - 4 >= gfx_y1) return;
  for (; *s; s++) {
    BFontGlyph gl;
    res_glyph(&f, *s, &gl);
    if (gl.w > 0 && gl.h > 0) {
      int gy = y + gl.yoff;
      int bpr = (gl.w + 3) >> 2;
      const uint8_t *bits = f.bits + gl.off;
      int r0 = gy > gfx_y0 ? gy : gfx_y0;
      int r1 = gy + gl.h < gfx_y1 ? gy + gl.h : gfx_y1;
      for (int yy = r0; yy < r1; yy++) {
        const uint8_t *row = bits + (yy - gy) * bpr;
        color_t *d = gfx_buf + (yy - gfx_y0) * SCREEN_W;
        for (int xx = 0; xx < gl.w; xx++) {
          int sx = x + xx;
          unsigned a = (row[xx >> 2] >> ((xx & 3) * 2)) & 3u;
          if (!a || sx < 0 || sx >= SCREEN_W) continue;
          d[sx] = a == 3 ? col : gfx_mix(d[sx], col, a == 2 ? 22 : 11);
        }
      }
    }
    x += gl.adv;
  }
}

void text_c(int font, int cx, int y, const char *s, color_t c) { text(font, cx - text_w(font, s) / 2, y, s, c); }
void text_r(int font, int rx, int y, const char *s, color_t c) { text(font, rx - text_w(font, s), y, s, c); }

static void text_shadow(int font, int cx, int y, const char *s, color_t c) {
  text_c(font, cx + 1, y + 1, s, 0x2104);
  text_c(font, cx, y, s, c);
}

/* The always-visible key line */
void key_line(const char *s) {
  gfx_fill_alpha(0, SCREEN_H - 11, SCREEN_W, 11, 0x1082, 150);
  text_c(F8, SCREEN_W / 2, SCREEN_H - 8, s, 0xB5B6);
}

/* ------------------------------------------------------------------ Shapes */
static void draw_disc(float cx, float cy, float r, color_t c) {
  int y0 = clampi((int)floorf(cy - r), gfx_y0, gfx_y1);
  int y1 = clampi((int)ceilf(cy + r) + 1, gfx_y0, gfx_y1);
  if (y0 >= y1) return;
  float r2 = r * r;
  for (int y = y0; y < y1; y++) {
    float dy = (float)y + 0.5f - cy;
    float w2 = r2 - dy * dy;
    if (w2 < 0.0f) continue;
    float w = sqrtf(w2);
    int a = clampi((int)lroundf(cx - w), 0, SCREEN_W);
    int b = clampi((int)lroundf(cx + w), 0, SCREEN_W);
    color_t *d = gfx_buf + (y - gfx_y0) * SCREEN_W;
    for (int x = a; x < b; x++) d[x] = c;
  }
}

static void draw_line(float x0, float y0, float x1, float y1, color_t c) {
  if ((y0 < (float)gfx_y0 - 2.0f && y1 < (float)gfx_y0 - 2.0f) || (y0 > (float)gfx_y1 + 2.0f && y1 > (float)gfx_y1 + 2.0f))
    return;
  float dx = x1 - x0, dy = y1 - y0;
  float n = fmaxf(fabsf(dx), fabsf(dy));
  int steps = (int)n + 1;
  if (steps > 400) steps = 400;
  float sx = n > 0.0f ? dx / n : 0.0f, sy = n > 0.0f ? dy / n : 0.0f;
  for (int i = 0; i <= steps; i++) {
    int x = (int)lroundf(x0 + sx * (float)i), y = (int)lroundf(y0 + sy * (float)i);
    if (y >= gfx_y0 && y < gfx_y1 && x >= 0 && x < SCREEN_W) gfx_buf[(y - gfx_y0) * SCREEN_W + x] = c;
  }
}

/* A rounded limb: Body.1 / Body.2 */
static void draw_capsule(float x0, float y0, float x1, float y1, float r, color_t c) {
  float miny = fminf(y0, y1) - r - 1.0f, maxy = fmaxf(y0, y1) + r + 1.0f;
  if (maxy < (float)gfx_y0 || miny > (float)gfx_y1) return;
  float minx = fminf(x0, x1) - r - 1.0f, maxx = fmaxf(x0, x1) + r + 1.0f;
  if (maxx < 0.0f || minx > (float)SCREEN_W) return;
  int ya = clampi((int)floorf(miny), gfx_y0, gfx_y1);
  int yb = clampi((int)ceilf(maxy) + 1, gfx_y0, gfx_y1);
  int xa = clampi((int)floorf(minx), 0, SCREEN_W);
  int xb = clampi((int)ceilf(maxx) + 1, 0, SCREEN_W);
  float vx = x1 - x0, vy = y1 - y0;
  float l2 = vx * vx + vy * vy;
  float il2 = l2 > 1e-4f ? 1.0f / l2 : 0.0f;
  float r2 = r * r;
  for (int y = ya; y < yb; y++) {
    float py = (float)y + 0.5f - y0;
    color_t *d = gfx_buf + (y - gfx_y0) * SCREEN_W;
    for (int x = xa; x < xb; x++) {
      float px = (float)x + 0.5f - x0;
      float t = (px * vx + py * vy) * il2;
      t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
      float dx = px - vx * t, dy = py - vy * t;
      if (dx * dx + dy * dy <= r2) d[x] = c;
    }
  }
}

/* A turned box (blocks at 45 degrees, props) */
static void draw_rot_box(float cx, float cy, float hw, float hh, float cs, float sn, color_t fill, int alpha) {
  float r = sqrtf(hw * hw + hh * hh) + 1.0f;
  if (cy + r < (float)gfx_y0 || cy - r > (float)gfx_y1) return;
  int ya = clampi((int)floorf(cy - r), gfx_y0, gfx_y1);
  int yb = clampi((int)ceilf(cy + r) + 1, gfx_y0, gfx_y1);
  int xa = clampi((int)floorf(cx - r), 0, SCREEN_W);
  int xb = clampi((int)ceilf(cx + r) + 1, 0, SCREEN_W);
  int t = (alpha + 4) >> 3;
  for (int y = ya; y < yb; y++) {
    float dy = (float)y + 0.5f - cy;
    color_t *d = gfx_buf + (y - gfx_y0) * SCREEN_W;
    for (int x = xa; x < xb; x++) {
      float dx = (float)x + 0.5f - cx;
      if (fabsf(dx * cs + dy * sn) <= hw && fabsf(-dx * sn + dy * cs) <= hh) d[x] = t >= 32 ? fill : gfx_mix(d[x], fill, t);
    }
  }
}

/* ------------------------------------------------------------------ Camera */
static float cam_ppm, cam_k; /* pixels per metre, and against the packed sprites */
static float cam_ox, cam_oy;

static void update_cam_transform(void) {
  cam_ppm = (float)SCREEN_H / (2.0f * g.cam_ortho);
  cam_k = cam_ppm / PPM_BASE;
  float sx = 0.0f, sy = 0.0f;
  if (g.shake_t > 0.0f) {
    float ph = (float)g.tick * 1.9f;
    sx = sinf(ph * 2.3f) * g.shake_mag * cam_ppm;
    sy = cosf(ph * 3.1f) * g.shake_mag * cam_ppm;
  }
  cam_ox = (float)SCREEN_W * 0.5f - g.cam_x * cam_ppm + sx;
  cam_oy = (float)SCREEN_H * 0.5f + g.cam_y * cam_ppm + sy;
}

static inline float wx_s(float x) { return cam_ox + x * cam_ppm; }
static inline float wy_s(float y) { return cam_oy - y * cam_ppm; }

/* ------------------------------------------------------------------ Background */
/* Drifting dust, as the original's particles */
static void draw_dust(void) {
  float t = (float)g.tick * (1.0f / 60.0f);
  for (uint32_t i = 0; i < 46; i++) {
    uint32_t h = (i + 1) * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    float vx = (float)((int)(h >> 24 & 15) - 7) * 0.9f, vy = (float)((int)(h >> 20 & 15) - 7) * 0.6f;
    int x = (int)fmodf((float)(h % 320u) + vx * t + 3200.0f, 320.0f);
    int y = (int)fmodf((float)((h >> 9) % 240u) + vy * t + 2400.0f, 240.0f);
    if (y < gfx_y0 - 2 || y >= gfx_y1) continue;
    int sz = (h >> 5 & 3) == 0 ? 2 : 1;
    color_t c = (h >> 7 & 1) ? 0x52AA : 0x4A69;
    if (sz == 2) c = 0x5AEB;
    gfx_fill(x, y, sz, sz, c);
  }
}

/* Tower: Square.Rounded.2 tiles, alternating 0.45 / 0.47, battlements of Button.Squad */
static void draw_tiles_row(float cx, float row_top, float tile_w, float tile_h, int row) {
  int y0 = (int)lroundf(wy_s(row_top)), y1 = (int)lroundf(wy_s(row_top - tile_h));
  for (int c = -1; c <= 1; c++) {
    int x0 = (int)lroundf(wx_s(cx + (float)c * tile_w - tile_w * 0.5f));
    int x1 = (int)lroundf(wx_s(cx + (float)c * tile_w + tile_w * 0.5f));
    gfx_fill(x0, y0, x1 - x0, y1 - y0, ((row + c) & 1) ? C_TILE1 : C_TILE0);
  }
}

static void draw_battlements(const PlatformEnt *pl, float top) {
  float bw = pl->tile_w / 3.0f, bh = 0.234f * pl->tile_w / 0.851f;
  float bt = top + bh - 0.05f * pl->tile_w / 0.851f;
  int r = (int)lroundf(bw * cam_ppm * 0.14f);
  for (int side = -1; side <= 1; side += 2) {
    float cx = pl->x + (float)side * (pl->w * 0.5f - bw * 0.5f);
    int x0 = (int)lroundf(wx_s(cx - bw * 0.5f)), y0 = (int)lroundf(wy_s(bt));
    int x1 = (int)lroundf(wx_s(cx + bw * 0.5f)), y1 = (int)lroundf(wy_s(bt - bh));
    gfx_rrect(x0, y0, x1 - x0, y1 - y0, r, C_TILE1, 256);
  }
}

static void draw_tower(const PlatformEnt *pl) {
  float ys = pl->tile_w < 0.769f ? pl->tile_w / 0.769f : 1.0f;
  float pitch = 0.769f * ys;
  float tile_w = pl->tile_w;
  float top = pl->y + pl->h * 0.5f;
  float bottom = pl->y - pl->h * 0.5f;
  if (wy_s(top) - 12.0f > (float)gfx_y1 || wy_s(pl->style == PL_FLOOR ? bottom - 2.6f : bottom) < (float)gfx_y0) return;
  if (pl->style == PL_FLOOR) {
    /* Piles under the upper floor, down to the tower below */
    float bw = tile_w / 3.0f;
    for (int side = -1; side <= 1; side += 2) {
      float cx = pl->x + (float)side * (pl->w * 0.5f - bw * 0.5f);
      int x0 = (int)lroundf(wx_s(cx - bw * 0.5f)), x1 = (int)lroundf(wx_s(cx + bw * 0.5f));
      int y0 = (int)lroundf(wy_s(bottom)), y1 = (int)lroundf(wy_s(bottom - 2.6f));
      gfx_fill(x0, y0, x1 - x0, y1 - y0, C_PILE);
    }
  }
  for (int row = 0;; row++) {
    float rt = top - (float)row * pitch;
    if (rt < bottom + 0.05f || wy_s(rt) > (float)gfx_y1) break;
    float th = rt - pitch < bottom ? rt - bottom : pitch;
    if (wy_s(rt - th) < (float)gfx_y0) continue;
    draw_tiles_row(pl->x, rt, tile_w, th, row);
  }
  if (pl->has_parapet) draw_battlements(pl, top);
}

static void draw_block(const PlatformEnt *pl) {
  color_t c = pl->shade ? C_TILE1 : C_TILE0;
  if (pl->style == PL_DECK) c = 0x7BCF;
  if (pl->rot != 0.0f) {
    draw_rot_box(wx_s(pl->x), wy_s(pl->y), pl->w * 0.5f * cam_ppm, pl->h * 0.5f * cam_ppm, cosf(-pl->rot), sinf(-pl->rot), c, 256);
    return;
  }
  int x0 = (int)lroundf(wx_s(pl->x - pl->w * 0.5f)), x1 = (int)lroundf(wx_s(pl->x + pl->w * 0.5f));
  int y0 = (int)lroundf(wy_s(pl->y + pl->h * 0.5f)), y1 = (int)lroundf(wy_s(pl->y - pl->h * 0.5f));
  if (y1 <= gfx_y0 || y0 >= gfx_y1) return;
  int r = (int)lroundf((float)(x1 - x0) * 0.12f);
  gfx_rrect(x0, y0, x1 - x0, y1 - y0, r < 1 ? 1 : r, c, 256);
}

/* ------------------------------------------------------------------ Stickmen */
typedef struct {
  color_t head, arm, leg_front, leg_back;
  int tr, tg, tb; /* tint of the torso sprites */
} Shade;

static color_t shade_of(int gray256, const Shade *t) {
  color_t c = tint565(0xFFFF, gray256, gray256, gray256);
  return tint565(c, t->tr, t->tg, t->tb);
}

static void archer_shade(const Archer *a, Shade *sh) {
  int tr = 256, tg = 256, tb = 256;
  if (a->shock_t > 0.0f && (g.tick & 4)) { tr = 170; tg = 245; }
  else if (a->fire_t > 0.0f && (g.tick & 4)) { tg = 190; tb = 110; }
  else if (a->poison_t > 0.0f) { tr = 190; tb = 170; }
  sh->tr = tr; sh->tg = tg; sh->tb = tb;
  bool boss = a->boss_kind != BOSS_NONE && a->boss_kind != BOSS_SNOWMAN;
  /* Stickman: head and chest white, arms 0.95, legs 0.85 / 0.8; bosses 0.4 / 0.7 / 0.65 / 0.55 / 0.5 */
  sh->head = shade_of(boss ? 102 : 256, sh);
  sh->arm = shade_of(boss ? 166 : 243, sh);
  sh->leg_front = shade_of(boss ? 141 : 218, sh);
  sh->leg_back = shade_of(boss ? 128 : 205, sh);
  if (boss) { sh->tr = sh->tr * 180 >> 8; sh->tg = sh->tg * 180 >> 8; sh->tb = sh->tb * 180 >> 8; }
}

/* BodyPart turns the part hit #FF8C8C, then fades back */
static int hit_t(const Archer *a, int part) {
  if (a->hit_flash <= 0.0f || a->hit_part != part) return 0;
  int t = (int)(a->hit_flash * (32.0f / 0.3f));
  return t > 32 ? 32 : t;
}

static color_t part_c(const Archer *a, int part, color_t c) {
  int t = hit_t(a, part);
  return t ? gfx_mix(c, 0xFC71, t) : c;
}

static void body_ends(int bid, float half, float *x0, float *y0, float *x1, float *y1) {
  float x, y, a;
  world_pos(bid, &x, &y, &a);
  float dx = -sinf(a) * half, dy = cosf(a) * half; /* legs and torsos are tall boxes */
  *x0 = wx_s(x - dx); *y0 = wy_s(y - dy);
  *x1 = wx_s(x + dx); *y1 = wy_s(y + dy);
}

static void draw_leg(const Archer *a, int up, int lo, float r, color_t c) {
  float leg_l = 0.315f * a->scale;
  float x0, y0, x1, y1;
  body_ends(a->bodies[up], leg_l * 0.5f, &x0, &y0, &x1, &y1);
  draw_capsule(x0, y0, x1, y1, r, part_c(a, up, c));
  body_ends(a->bodies[lo], leg_l * 0.5f, &x0, &y0, &x1, &y1);
  draw_capsule(x0, y0, x1, y1, r, part_c(a, lo, c));
}

static void draw_floppy_arm(const Archer *a, int p1, int p2, float r, color_t c) {
  float arm_l = 0.27f * a->scale;
  for (int k = 0; k < 2; k++) {
    float x, y, ang;
    world_pos(a->bodies[k ? p2 : p1], &x, &y, &ang);
    float dx = cosf(ang) * arm_l * 0.5f, dy = sinf(ang) * arm_l * 0.5f;
    draw_capsule(wx_s(x - dx), wy_s(y - dy), wx_s(x + dx), wy_s(y + dy), r, part_c(a, k ? p2 : p1, c));
  }
}

/* Front shoulder (bow arm) and back shoulder (draw arm) on screen */
static void shoulders(const Archer *a, float *fx, float *fy, float *bx, float *by) {
  float tx, ty, ta;
  world_pos(a->bodies[P_TORSO_T], &tx, &ty, &ta);
  float s = a->scale, f = (float)a->facing;
  float ox = 0.12f * s * f, oy = 0.06f * s;
  float c = cosf(ta), sn = sinf(ta);
  *fx = wx_s(tx + ox * c - oy * sn); *fy = wy_s(ty + ox * sn + oy * c);
  *bx = wx_s(tx - ox * c - oy * sn); *by = wy_s(ty - ox * sn + oy * c);
}

static void draw_archer(const Archer *a) {
  if (!a->active) return;
  float s = a->scale, k = cam_k * s;
  Shade sh;
  archer_shade(a, &sh);
  float limb_r = fmaxf(1.4f, 0.071f * s * cam_ppm);
  bool snow = a->boss_kind == BOSS_SNOWMAN;
  bool front_left = a->facing > 0; /* Leg.1, in front, is the trailing leg */
  int fu = front_left ? P_LEG_L1 : P_LEG_R1, fl = front_left ? P_LEG_L2 : P_LEG_R2;
  int bu = front_left ? P_LEG_R1 : P_LEG_L1, bl = front_left ? P_LEG_R2 : P_LEG_L2;

  float tx, ty, ta, lx, ly, la, hx, hy, ha;
  world_pos(a->bodies[P_TORSO_T], &tx, &ty, &ta);
  world_pos(a->bodies[P_TORSO_B], &lx, &ly, &la);
  world_pos(a->bodies[P_HEAD], &hx, &hy, &ha);

  /* Bow and string */
  bool ik = a->alive && a->shock_t <= 0.0f;
  float bx = 0, by = 0, bang = 0, sbx = 0, sby = 0, nx = 0, ny = 0;
  float cs = 1, sn = 0;
  if (a->alive) {
    game_archer_bow_pos(a, &bx, &by, &bang);
    sbx = wx_s(bx); sby = wy_s(by);
    cs = cosf(-bang); sn = sinf(-bang);
    float pull_px = (0.05f + 0.30f * a->pull) * s * cam_ppm;
    nx = sbx + cs * (-0.234f * s * cam_ppm) - cs * pull_px;
    ny = sby + sn * (-0.234f * s * cam_ppm) - sn * pull_px;
  }
  float fsx, fsy, bsx, bsy;
  shoulders(a, &fsx, &fsy, &bsx, &bsy);

  /* Back leg (0.8), bow arm behind the chest (Hand.2, order 3-4) */
  if (!snow) draw_leg(a, bu, bl, limb_r, sh.leg_back);
  if (ik) {
    float gx = sbx - cs * 0.02f * s * cam_ppm, gy = sby - sn * 0.02f * s * cam_ppm;
    float ex = (fsx + gx) * 0.5f, ey = (fsy + gy) * 0.5f + 0.02f * s * cam_ppm;
    draw_capsule(fsx, fsy, ex, ey, limb_r, part_c(a, P_ARM_B1, sh.arm));
    draw_capsule(ex, ey, gx, gy, limb_r, part_c(a, P_ARM_B2, sh.arm));
  } else {
    draw_floppy_arm(a, P_ARM_B1, P_ARM_B2, limb_r, sh.arm);
  }

  /* Torso: Muscles and Breast */
  if (snow) {
    color_t sc = shade_of(248, &sh);
    draw_disc(wx_s(lx - sinf(la) * -0.32f * s), wy_s(ly - 0.32f * s), 0.345f * s * cam_ppm, sc);
    draw_disc(wx_s(tx), wy_s(ty), 0.268f * s * cam_ppm, sc);
    draw_disc(wx_s(tx + 0.09f * s * a->facing), wy_s(ty + 0.08f * s), fmaxf(1.0f, 0.04f * s * cam_ppm), 0x5ACB);
    draw_disc(wx_s(tx + 0.09f * s * a->facing), wy_s(ty - 0.05f * s), fmaxf(1.0f, 0.04f * s * cam_ppm), 0x5ACB);
  } else {
    int hb = hit_t(a, P_TORSO_B) * 3, ht = hit_t(a, P_TORSO_T) * 3;
    pic_at(PIC_TORSO_B, wx_s(lx), wy_s(ly), k, sinf(-la), cosf(-la), a->facing < 0, sh.tr, sh.tg - hb, sh.tb - hb);
    pic_at(PIC_TORSO_T, wx_s(tx), wy_s(ty), k, sinf(-ta), cosf(-ta), a->facing < 0, sh.tr, sh.tg - ht, sh.tb - ht);
  }
  if (a->boss_kind == BOSS_KNIGHT) {
    pic_at(PIC_KNIGHT_SKIRT, wx_s(lx), wy_s(ly), k, sinf(-la), cosf(-la), a->facing < 0, 256, 256, 256);
    pic_at(PIC_KNIGHT_BODY, wx_s(tx), wy_s(ty), k, sinf(-ta), cosf(-ta), a->facing < 0, 256, 256, 256);
  } else if (a->armor_lvl >= 2 && a->armor_hits > 0 && !snow) {
    pic_at(PIC_ARMOR_BODY, wx_s(tx), wy_s(ty - 0.02f * s), k, sinf(-ta), cosf(-ta), a->facing < 0, 256, 256, 256);
  }

  /* Head and helmet */
  draw_disc(wx_s(hx), wy_s(hy), 0.169f * s * cam_ppm, part_c(a, P_HEAD, sh.head));
  if (a->has_helmet) pic_at(a->helmet_pic, wx_s(hx), wy_s(hy), k, sinf(-ha), cosf(-ha), a->facing < 0, 256, 256, 256);
  if (snow) pic_at(PIC_CARROT, wx_s(hx) + (float)a->facing * 0.12f * s * cam_ppm, wy_s(hy), k, 0, 1, a->facing > 0, 256, 256, 256);
  if (a->has_crown) pic_at(PIC_CROWN, wx_s(hx), wy_s(hy + 0.26f * s), cam_k, sinf(-ha), cosf(-ha), false, 256, 256, 256);

  /* Front leg (0.85, order 7-8) */
  if (!snow) draw_leg(a, fu, fl, limb_r, sh.leg_front);

  /* Boss.2's ballista, Boss.4's scaffold, Boss.5's shield: props of their prefab, around its origin */
  if (g.mode != MODE_PVP && (a->boss_kind == BOSS_BALLISTA || a->boss_kind == BOSS_TOWER || a->boss_kind == BOSS_SHIELD)) {
    int pic = a->boss_kind == BOSS_BALLISTA ? PIC_PROP_BALISTA : a->boss_kind == BOSS_TOWER ? PIC_PROP_TOWER : PIC_PROP_SHIELD;
    pic_at(pic, wx_s(a->root_x), wy_s(a->root_y), cam_k, 0.0f, 1.0f, a->facing > 0, 256, 256, 256);
  }

  if (!a->alive) {
    draw_floppy_arm(a, P_ARM_D1, P_ARM_D2, limb_r, sh.arm);
    return;
  }

  /* Bow (order 15), its string, the nocked arrow, then the draw arm in front (Hand.1, order 10-11) */
  float tux = sbx + (cs * BOW_UP_X - sn * -BOW_UP_Y) * 0.001f * s * cam_ppm;
  float tuy = sby + (sn * BOW_UP_X + cs * -BOW_UP_Y) * 0.001f * s * cam_ppm;
  float tdx = sbx + (cs * BOW_DOWN_X - sn * -BOW_DOWN_Y) * 0.001f * s * cam_ppm;
  float tdy = sby + (sn * BOW_DOWN_X + cs * -BOW_DOWN_Y) * 0.001f * s * cam_ppm;
  draw_line(tux, tuy, nx, ny, C_STRING);
  draw_line(tdx, tdy, nx, ny, C_STRING);
  pic_at(PIC_BOW, sbx, sby, k, sn, cs, false, 256, 256, 256);
  if (a->drawing || a->pull > 0.05f) {
    int apic = PIC_ARR_0 + (a->arrow_id < ARROW_COUNT ? a->arrow_id : 0);
    float half = 0.5f * 1.23f * cam_ppm * s;
    pic_at(apic, nx + cs * half, ny + sn * half, k, sn, cs, false, 256, 256, 256);
  }
  if (ik) {
    float ex = (bsx + nx) * 0.5f, ey = (bsy + ny) * 0.5f + 0.08f * s * cam_ppm;
    draw_capsule(bsx, bsy, ex, ey, limb_r, part_c(a, P_ARM_D1, sh.arm));
    draw_capsule(ex, ey, nx, ny, limb_r, part_c(a, P_ARM_D2, sh.arm));
  } else {
    draw_floppy_arm(a, P_ARM_D1, P_ARM_D2, limb_r, sh.arm);
  }
}

/* The faint square that turns with the bow (Bow/Image/Square) */
static void draw_aim_square(const Archer *a) {
  if (!a->active || !a->alive) return;
  float bx, by, ang;
  game_archer_bow_pos(a, &bx, &by, &ang);
  float c = cosf(ang), s = sinf(ang);
  float cx = bx - c * 1.6f - s * 0.2f, cy = by - s * 1.6f + c * 0.2f;
  float half = 0.72f * a->scale * cam_ppm;
  draw_rot_box(wx_s(cx), wy_s(cy), half, half, cosf(-ang), sinf(-ang), 0xFFFF, 10);
}

/* ------------------------------------------------------------------ HUD */
static void bar(int x, int y, int w, int h, float frac, color_t full, color_t empty, int value, int font) {
  if (frac < 0.0f) frac = 0.0f;
  if (frac > 1.0f) frac = 1.0f;
  int fw = (int)lroundf(frac * (float)w);
  gfx_rrect(x, y, w, h, 1, empty, 256);
  if (fw > 0) gfx_rrect(x, y, fw, h, 1, full, 256);
  if (value >= 0) {
    char b[8];
    snprintf(b, sizeof b, "%d", value);
    text_c(font, x + w / 2, y + (h - text_h(font)) / 2, b, C_WHITE);
  }
}

/* Health and stamina on the tower, under Position.HUD, and the JUMP button */
static void tower_hud(const Archer *a, bool jump) {
  if (!a->active || a->plat_idx < 0 || !g.plats[a->plat_idx].active) return;
  const PlatformEnt *pl = &g.plats[a->plat_idx];
  int top = (int)lroundf(wy_s(pl->y + pl->h * 0.5f));
  int cx = (int)lroundf(wx_s(pl->x));
  int tower_px = (int)lroundf(pl->w * cam_ppm);
  int w = clampi((int)lroundf(1.45f * cam_ppm), 34, 50);
  if (w > tower_px - 6) w = tower_px - 6;
  int font = cam_ppm > 25.0f ? F10 : F8;
  int h = text_h(font) + 3;
  int y = top + (pl->style == PL_FLOOR ? 3 : clampi((int)lroundf(0.40f * cam_ppm), 6, 16));
  float hp = a->alive ? a->hp : 0.0f;
  bar(cx - w / 2, y, w, h, hp / a->max_hp, C_HP, C_HP_DARK, (int)ceilf(hp), font);
  bar(cx - w / 2, y + h + 2, w, h, a->stamina / a->max_stamina, C_ST, C_ST_DARK, (int)a->stamina, font);
  if (!jump) return;
  int jy = y + 2 * h + 2 + clampi((int)lroundf(0.2f * cam_ppm), 4, 8);
  int jh = text_h(F10) + text_h(F8) + 7;
  gfx_rrect(cx - w / 2, jy, w, jh, 2, C_JUMP, 256);
  text_c(F10, cx, jy + 2, "JUMP", C_JUMP_T);
  text_c(F8, cx, jy + 4 + text_h(F10), "5 STAMINA", C_ST);
}

/* Equipped arrows under the skulls when there are several slots; returns the height used */
static int slot_cards(const Archer *a, int y) {
  if (!g.prog) return 0;
  int slots = (int)up_value(UP_SLOTS, g.prog->up_slots);
  if (slots < 2) return 0;
  for (int i = 0; i < slots; i++) {
    int x = 6 + i * 27;
    gfx_rrect(x, y, 25, 12, 2, a->arrow_slot == i ? C_SELECTED : C_LIGHT, 256);
    uint8_t id = g.prog->equipped[i] < ARROW_COUNT ? g.prog->equipped[i] : 0;
    draw_pic_at(PIC_ARC_0 + id, (float)x + 12.5f, (float)y + 6.0f, 0.33f, 0, 1, false);
  }
  return 15;
}

static void bot_bar(const Archer *a) {
  if (!a->active || !a->alive || a->is_player) return;
  int w = clampi((int)lroundf(0.44f * cam_ppm * (a->boss_kind ? 1.6f : 1.0f)), 12, 40);
  int h = clampi((int)lroundf(0.1f * cam_ppm), 3, 5);
  int x = (int)lroundf(wx_s(a->bar_x)) - w / 2, y = (int)lroundf(wy_s(a->bar_y));
  bar(x, y, w, h, a->hp / a->max_hp, C_HP, C_HP_DARK, -1, F8);
}

static void top_hud(void) {
  char buf[32];
  if (g.mode == MODE_PVP) {
    snprintf(buf, sizeof buf, "%d   %d", g.pvp_score[0], g.pvp_score[1]);
    text_c(F15, SCREEN_W / 2, 6, buf, C_WHITE);
    text_c(F8, SCREEN_W / 2, 8, "-", C_WHITE);
    text(F10, 6, 6, "P1", C_WHITE);
    text_r(F10, SCREEN_W - 6, 6, "P2", C_WHITE);
    return;
  }
  draw_pic(PIC_SKULL, 6, 4);
  snprintf(buf, sizeof buf, "%lu", (unsigned long)(g.prog ? g.prog->skulls : (uint32_t)g.skulls_run));
  text(F12, 21, 6, buf, C_WHITE);
  snprintf(buf, sizeof buf, "SCORE %d/%u", g.kills, g.prog ? g.prog->high_score : 0);
  text_r(F12, SCREEN_W - 6, 6, buf, C_WHITE);
  const Archer *p = &g.archers[0];
  if (g.mode != MODE_SOLO || !p->active || !p->is_player) return;
  int y = 19 + slot_cards(p, 19);
  if (p->alive && p->lives > 0) {
    snprintf(buf, sizeof buf, "+%d LIFE", p->lives);
    text(F10, 6, y + 1, buf, C_ORANGE);
  }
}

/* ------------------------------------------------------------------ The scene */
void draw_world(unsigned hud) {
  update_cam_transform();
  gfx_fill(0, gfx_y0, SCREEN_W, gfx_y1 - gfx_y0, C_BG);
  draw_dust();

  if (!g.prog || setting_on(g.prog, SET_SQUARE)) {
    for (int i = 0; i < MAX_ARCHERS; i++) {
      const Archer *a = &g.archers[i];
      if (a->active && a->is_player && (!a->is_ai || g.mode == MODE_MENU)) draw_aim_square(a);
    }
  }

  for (int i = 0; i < MAX_PLATFORMS; i++) {
    const PlatformEnt *pl = &g.plats[i];
    if (!pl->active) continue;
    if (pl->style == PL_TOWER || pl->style == PL_FLOOR) draw_tower(pl);
    else draw_block(pl);
  }

  /* PvP props: windmill blades, bamboo, blocks */
  for (int i = 0; i < MAX_PROPS; i++) {
    const PropEnt *pr = &g.props[i];
    if (!pr->active || pr->body < 0) continue;
    float x, y, a;
    world_pos(pr->body, &x, &y, &a);
    color_t fill = pr->kind == 2 ? 0x8E27 : (pr->kind == 1 ? 0x8C51 : C_TILE0);
    draw_rot_box(wx_s(x), wy_s(y), pr->w * 0.5f * cam_ppm, pr->h * 0.5f * cam_ppm, cosf(-a), sinf(-a), fill, 256);
  }

  for (int i = 0; i < MAX_APPLES; i++) {
    const AppleEnt *ap = &g.apples[i];
    if (!ap->active || ap->body < 0) continue;
    float x, y, a;
    world_pos(ap->body, &x, &y, &a);
    static const uint8_t PICS[4] = { PIC_APPLE_RED, PIC_APPLE_GREEN, PIC_APPLE_YELLOW, PIC_APPLE_ANGEL };
    if (ap->kind == APPLE_ANGEL) a = 0.0f; /* the angel flies upright */
    draw_pic_at(PICS[ap->kind & 3], wx_s(x), wy_s(y), cam_k, sinf(-a), cosf(-a), false);
  }

  for (int i = 0; i < MAX_HELMETS; i++) {
    const HelmetEnt *he = &g.helmets[i];
    if (!he->active || he->body < 0) continue;
    float x, y, a;
    world_pos(he->body, &x, &y, &a);
    draw_pic_at(he->pic, wx_s(x), wy_s(y), cam_k, sinf(-a), cosf(-a), false);
  }

  for (int i = 0; i < MAX_ARCHERS; i++) draw_archer(&g.archers[i]);

  for (int i = 0; i < MAX_ARROWS; i++) {
    const ArrowEnt *ar = &g.arrows[i];
    if (!ar->active || ar->body < 0) continue;
    float x, y, a;
    world_pos(ar->body, &x, &y, &a);
    float sx = wx_s(x), sy = wy_s(y);
    if (ar->is_bullet) {
      draw_disc(sx, sy, fmaxf(1.2f, 0.05f * cam_ppm), 0xFFE0);
    } else if (ar->is_bomb) {
      draw_disc(sx, sy, fmaxf(2.0f, 0.1f * cam_ppm), 0x2104);
      draw_disc(sx - 1.0f, sy - 2.0f, 1.2f, 0xFD20);
    } else {
      float sc = cam_k * (ar->sub_count ? 0.7f : 1.0f);
      draw_pic_at(ar->pic, sx, sy, sc, sinf(-a), cosf(-a), false);
      if (ar->on_fire) draw_disc(sx - cosf(-a) * 0.5f * cam_ppm, sy - sinf(-a) * 0.5f * cam_ppm, 2.0f, 0xFD20);
    }
  }

  for (int i = 0; i < MAX_BEAMS; i++) {
    if (g.beams[i].life <= 0.0f) continue;
    float x0 = wx_s(g.beams[i].x0), y0 = wy_s(g.beams[i].y0);
    float x1 = wx_s(g.beams[i].x1), y1 = wy_s(g.beams[i].y1);
    draw_line(x0, y0, x1, y1, g.beams[i].color);
    draw_line(x0, y0 + 1.0f, x1, y1 + 1.0f, C_WHITE);
  }

  for (int i = 0; i < MAX_PARTICLES; i++) {
    const Particle *p = &g.parts[i];
    if (p->life <= 0.0f) continue;
    float sx = wx_s(p->x), sy = wy_s(p->y);
    if (p->kind == 1) {
      float prog = 1.0f - (p->life / p->max_life);
      draw_disc(sx, sy, (float)p->size * (0.4f + 0.8f * prog) * (1.0f - prog * 0.55f), p->color);
    } else if (p->kind == 2) {
      draw_pic(PIC_SKULL, (int)lroundf(sx) - 6, (int)lroundf(sy) - 6);
    } else {
      int sz = p->size + (cam_ppm > 30.0f ? 1 : 0);
      gfx_fill((int)lroundf(sx) - sz / 2, (int)lroundf(sy) - sz / 2, sz, sz, p->color);
    }
  }

  for (int i = 0; i < MAX_POPUPS; i++) {
    const Popup *p = &g.popups[i];
    if (p->life <= 0.0f) continue;
    text_shadow(F10, (int)lroundf(wx_s(p->x)), (int)lroundf(wy_s(p->y)), p->text, p->color);
  }

  if (hud & HUD_TOWER) {
    bool jump = g.mode == MODE_SOLO || g.mode == MODE_MENU;
    for (int i = 0; i < MAX_ARCHERS; i++) {
      const Archer *a = &g.archers[i];
      if (!a->active) continue;
      if (a->is_player) {
        tower_hud(a, jump);
      } else {
        bot_bar(a);
      }
    }
  }
  if (hud & HUD_TOP) top_hud();
  if (hud & HUD_KEYS) {
    if (g.mode == MODE_PVP && g.prog && !g.prog->pvp_cpu)
      key_line("P1 XNT LN SQUARE SHIFT  P2 ARROWS OK 0  BACK PAUSE");
    else if (g.mode == MODE_COOP && g.prog && !g.prog->coop_ai)
      key_line("TOP XNT LN SQUARE  BOTTOM ARROWS OK  BACK PAUSE");
    else
      key_line("UP DOWN AIM  HOLD OK SHOOT  SHIFT JUMP  1 2 3 ARROWS  BACK PAUSE");
  }
}
