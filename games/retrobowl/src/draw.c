/* Retro Bowl's pictures on the calculator: the field (banded 4-bit rows), the crowd, team-coloured players,
 * the original's pixel fonts, its boxes and buttons. Everything clips to the strip being drawn. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "draw.h"
#include "game.h"
#include "res.h"

static inline color_t shadow(color_t c) { return (color_t)(((c >> 1) & 0x7BEF) + ((c >> 2) & 0x39E7)); }

/* ------------------------------------------------------------------ sprites */
void dr_spr(int id, int x, int y, bool flip, const uint16_t *team, int scale) {
  Spr s;
  res_spr(id, &s);
  if (scale < 1) scale = 1;
  int w = s.w * scale, h = s.h * scale;
  int left = flip ? x - (s.ox * scale) - w + 1 : x + s.ox * scale, top = y + s.oy * scale;
  if (top >= gfx_y1 || top + h <= gfx_y0 || left >= SCREEN_W || left + w <= 0) return;
  color_t pal[256];
  int base = s.kind == KIND_TEAM ? 13 : s.kind == KIND_OPAQUE8 ? 0 : 1;
  for (int i = 0; i < s.ncol; i++) pal[base + i] = rd16(s.pal + 2 * i);
  if (s.kind == KIND_TEAM)
    for (int i = 1; i < 12; i++) pal[i] = team ? team[i] : 0x8410;
  int y0 = top < gfx_y0 ? gfx_y0 : top, y1 = top + h > gfx_y1 ? gfx_y1 : top + h;
  int x0 = left < 0 ? 0 : left, x1 = left + w > SCREEN_W ? SCREEN_W : left + w;
  for (int yy = y0; yy < y1; yy++) {
    int sy = (yy - top) / scale;
    color_t *row = gfx_buf + (yy - gfx_y0) * SCREEN_W;
    for (int xx = x0; xx < x1; xx++) {
      int sx = (xx - left) / scale;
      if (flip) sx = s.w - 1 - sx;
      int i = sy * s.w + sx, k;
      if (s.kind == KIND_PAL4) k = (s.px[i >> 1] >> ((i & 1) * 4)) & 15;
      else k = s.px[i];
      if (s.kind == KIND_OPAQUE8) { row[xx] = pal[k]; continue; }
      if (!k) continue;
      if (s.kind == KIND_TEAM && k == 12) row[xx] = shadow(row[xx]);
      else row[xx] = pal[k];
    }
  }
}

static uint16_t mul(uint16_t c, int num, int den) {
  int r = (c >> 11) * num / den, g = ((c >> 5) & 63) * num / den, b = (c & 31) * num / den;
  if (r > 31) r = 31;
  if (g > 63) g = 63;
  if (b > 31) b = 31;
  return (uint16_t)(r << 11 | g << 5 | b);
}

static const uint16_t SKIN[3] = {RGB(238, 195, 154), RGB(186, 136, 87), RGB(93, 51, 36)};

void dr_team_pal(uint16_t *p, int team, int skin) {
  const TeamDef *t = &RB_TEAMS[team];
  p[1] = t->helm;
  p[2] = t->tert;
  p[3] = t->shirt;
  p[4] = mul(t->shirt, 256, 300);
  p[5] = t->pants;
  p[6] = mul(t->pants, 256, 300);
  p[7] = t->tert;
  p[8] = t->shirt;
  p[9] = mul(t->shirt, 256, 300);
  p[10] = SKIN[skin % 3];
  p[11] = mul(SKIN[skin % 3], 6, 5);
}

/* ------------------------------------------------------------------ text */
static Font fonts[3];
static bool fonts_ok;
static const Font *font(int f) {
  if (!fonts_ok) {
    for (int i = 0; i < 3; i++) res_font(i, &fonts[i]);
    fonts_ok = true;
  }
  return &fonts[f < 0 || f > 2 ? 0 : f];
}

int dr_line_h(int f) { return font(f)->line; }

int dr_text_w(int f, const char *s) {
  const Font *fn = font(f);
  int w = 0;
  Glyph g;
  for (; *s; s++) {
    res_glyph(fn, *s, &g);
    w += g.adv;
  }
  return w;
}

int dr_text(int f, int x, int y, const char *s, color_t c) {
  const Font *fn = font(f);
  int x0 = x;
  if (y >= gfx_y1 || y + fn->line + 4 <= gfx_y0) return dr_text_w(f, s);
  Glyph g;
  for (; *s; s++) {
    res_glyph(fn, *s, &g);
    int bpr = (g.w + 7) / 8, gy = y + g.yo, gx = x + g.xo;
    const uint8_t *b = fn->bits + g.off;
    for (int r = 0; r < g.h; r++) {
      int yy = gy + r;
      if (yy < gfx_y0 || yy >= gfx_y1) continue;
      color_t *row = gfx_buf + (yy - gfx_y0) * SCREEN_W;
      for (int cx = 0; cx < g.w; cx++) {
        int xx = gx + cx;
        if (xx < 0 || xx >= SCREEN_W) continue;
        if (b[r * bpr + (cx >> 3)] >> (cx & 7) & 1) row[xx] = c;
      }
    }
    x += g.adv;
  }
  return x - x0;
}

void dr_text_c(int f, int cx, int y, const char *s, color_t c) { dr_text(f, cx - dr_text_w(f, s) / 2, y, s, c); }
void dr_text_r(int f, int rx, int y, const char *s, color_t c) { dr_text(f, rx - dr_text_w(f, s), y, s, c); }

/* ------------------------------------------------------------------ boxes and buttons, as spr_box_* and spr_button_* */
void dr_box(int x, int y, int w, int h, color_t fill) {
  if (fill != 1) gfx_fill(x + 1, y + 1, w - 2, h - 2, fill);
  gfx_fill(x + 2, y, w - 4, 2, C_WHITE);
  gfx_fill(x + 2, y + h - 2, w - 4, 2, C_WHITE);
  gfx_fill(x, y + 2, 2, h - 4, C_WHITE);
  gfx_fill(x + w - 2, y + 2, 2, h - 4, C_WHITE);
  gfx_fill(x + 1, y + 1, 1, 1, C_WHITE);
  gfx_fill(x + w - 2, y + 1, 1, 1, C_WHITE);
  gfx_fill(x + 1, y + h - 2, 1, 1, C_WHITE);
  gfx_fill(x + w - 2, y + h - 2, 1, 1, C_WHITE);
}

static int button_font = -1, button_left; /* a row of buttons in one font: see dr_button_font */
void dr_button_font(const char *const *labels, int n, int w) {
  button_font = F_TECMO;
  button_left = n;
  for (int i = 0; i < n; i++)
    if (dr_text_w(F_TECMO, labels[i]) > w - 10) button_font = F_SMALL;
}

void dr_button(int x, int y, int w, int h, const char *label, bool focus, bool active) {
  color_t fill = C_GREY, edge = C_WHITE, dark = C_DARK;
  if (focus) { fill = RGB(125, 0, 0); edge = C_RED; dark = RGB(54, 0, 0); } /* the sprite times red */
  if (!active) { fill = mul(fill, 1, 4); edge = mul(edge, 1, 4); dark = mul(dark, 1, 4); }
  gfx_fill(x - 2 + 2, y + 2 + 2, w - 4, h - 2, dark); /* drop shadow, two down and to the left */
  gfx_fill(x - 2, y + 4, 2, h - 4, dark);
  gfx_fill(x + 1, y + 1, w - 2, h - 2, fill);
  gfx_fill(x + 2, y, w - 4, 2, edge);
  gfx_fill(x + 2, y + h - 2, w - 4, 2, edge);
  gfx_fill(x, y + 2, 2, h - 4, edge);
  gfx_fill(x + w - 2, y + 2, 2, h - 4, edge);
  gfx_fill(x + 1, y + 1, 1, 1, edge);
  gfx_fill(x + w - 2, y + 1, 1, 1, edge);
  gfx_fill(x + 1, y + h - 2, 1, 1, edge);
  gfx_fill(x + w - 2, y + h - 2, 1, 1, edge);
  int f = button_font >= 0 ? button_font : h >= 22 && dr_text_w(F_TECMO, label) <= w - 10 ? F_TECMO : F_SMALL;
  if (--button_left <= 0) button_font = -1;
  dr_text_c(f, x + w / 2, y + (h - dr_line_h(f)) / 2 + (f == F_TECMO ? 1 : 0), label, active ? C_WHITE : 0x8410);
}

void dr_keyline(const char *s) {
  if (gfx_y1 <= SCREEN_H - 13) return;
  gfx_fill(0, SCREEN_H - 13, SCREEN_W, 13, C_BLACK);
  char buf[96];
  snprintf(buf, sizeof buf, "%s", s);
  /* measure, then centre */
  int total = 0;
  for (char *t = buf; *t;) {
    char *e = strchr(t, '|');
    if (e) *e = 0;
    char *eq = strchr(t, '=');
    if (eq) *eq = 0;
    total += dr_text_w(F_SMALL, t) + 3 + (eq ? dr_text_w(F_SMALL, eq + 1) : 0) + 8;
    if (eq) *eq = '=';
    if (!e) break;
    *e = '|';
    t = e + 1;
  }
  int x = (SCREEN_W - total + 8) / 2, y = SCREEN_H - 11;
  if (x < 2) x = 2;
  for (char *t = buf;;) {
    char *e = strchr(t, '|');
    if (e) *e = 0;
    char *eq = strchr(t, '=');
    if (eq) *eq = 0;
    x += dr_text(F_SMALL, x, y, t, C_YELLOW) + 3;
    if (eq) x += dr_text(F_SMALL, x, y, eq + 1, C_WHITE);
    x += 8;
    if (!e) break;
    t = e + 1;
  }
}

void dr_stars(int x, int y, int half) {
  if (half < 0) half = 0;
  if (half > 10) half = 10;
  dr_spr(SPR_STARS + half, x, y, false, NULL, 1);
}

void dr_bar(int x, int y, int w, int h, int v, int max, color_t c) {
  gfx_fill(x, y, w, h, C_BLACK);
  int f = max > 0 ? (w - 2) * (v < 0 ? 0 : v > max ? max : v) / max : 0;
  gfx_fill(x + 1, y + 1, f, h - 2, c);
}

void dr_line(int x0, int y0, int x1, int y1, color_t c) {
  int dx = x1 - x0, dy = y1 - y0, n = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
  if (n == 0) n = 1;
  for (int i = 0; i <= n; i++) {
    int x = x0 + dx * i / n, y = y0 + dy * i / n;
    if (y >= gfx_y0 && y < gfx_y1 && x >= 0 && x < SCREEN_W) gfx_buf[(y - gfx_y0) * SCREEN_W + x] = c;
  }
}

/* ------------------------------------------------------------------ the field */
static void field_rows(int camx, int camy) {
  const uint8_t *f = res_section(SEC_FIELD), *cr = res_section(SEC_CROWD);
  int fw = rd16(f), fh = rd16(f + 2), band = rd16(f + 4), nb = (fh + band - 1) / band;
  int set = m.weather == WX_RAIN ? 1 : m.weather == WX_SNOW ? 2 : 0;
  const uint8_t *pals = f + 6 + 32 * nb * set;
  uint32_t head = (6 + 3 * 32 * nb + 3) & ~3u;
  const uint8_t *rows = f + head + (m.weather == WX_SNOW ? (uint32_t)(fw / 2) * fh : 0);
  const uint8_t *crows = cr + ((6 + 32 + 3) & ~3u);
  const uint8_t *ez = res_section(SEC_ENDZONE);
  int ezw = rd16(ez), ezh = rd16(ez + 2);
  if (m.weather == WX_SNOW) ez += 4 + (ezw * ezh + 1) / 2;
  const uint8_t *ezpx = ez + 4;
  color_t pal[16];
  for (int y = gfx_y0; y < gfx_y1; y++) {
    int ry = y + camy;
    color_t *out = gfx_buf + (y - gfx_y0) * SCREEN_W;
    const uint8_t *src;
    if (ry < FIELD_Y) {
      for (int i = 0; i < 16; i++) pal[i] = rd16(cr + 6 + 2 * i);
      if (m.weather == WX_RAIN)
        for (int i = 0; i < 16; i++) pal[i] = mul(pal[i], 3, 4);
      src = crows + (fw / 2) * (ry < 0 ? 0 : ry);
    } else {
      int fy = ry - FIELD_Y;
      if (fy >= fh) fy = fh - 1;
      const uint8_t *p = pals + 32 * (fy / band);
      for (int i = 0; i < 16; i++) pal[i] = rd16(p + 2 * i);
      src = rows + (fw / 2) * fy;
    }
    for (int x = 0; x < SCREEN_W; x++) {
      int fx = x + camx;
      out[x] = pal[(src[fx >> 1] >> ((fx & 1) * 4)) & 15];
    }
    /* the end zones, in the home team's colour */
    int ey = ry - FIELD_Y - 33;
    if (ey >= 0 && ey < ezh) {
      for (int side = 0; side < 2; side++) {
        int ex0 = (side ? 1150 : 50) - camx;
        if (ex0 >= SCREEN_W || ex0 + ezw <= 0) continue;
        for (int i = 0; i < ezw; i++) {
          int x = ex0 + i;
          if (x < 0 || x >= SCREEN_W) continue;
          int si = ey * ezw + (side ? ezw - 1 - i : i);
          int k = (ezpx[si >> 1] >> ((si & 1) * 4)) & 15;
          if (k) out[x] = m.ez_pal[k];
        }
      }
    }
  }
}

/* ------------------------------------------------------------------ players */
static int man_sprite(const Man *p, int *frame_n) {
  int t = p->t;
  bool b = p->ball;
  switch (p->anim) {
    case A_RUN: *frame_n = (t / 5) % 6; return b ? SPR_RUN_BALL : SPR_RUN;
    case A_AIM: { int k = m.phase == PH_DROPBACK ? m.t / 4 : 6; *frame_n = k > 6 ? 6 : k; return SPR_QB_AIM; }
    case A_THROW: *frame_n = 0; return SPR_QB_THROW;
    case A_HANDOFF: *frame_n = t / 10 > 1 ? 1 : t / 10; return SPR_HANDOFF;
    case A_DIVE: *frame_n = t / 6 > 2 ? 2 : t / 6; return b ? SPR_DIVE_BALL : SPR_DIVE;
    case A_FALL: *frame_n = t / 7 > 1 ? 1 : t / 7; return b ? SPR_FALL_BALL : SPR_FALL;
    case A_DOWN: *frame_n = 1; return b ? SPR_FALL_BALL : SPR_FALL;
    case A_GETUP: *frame_n = t / 15 > 1 ? 1 : t / 15; return SPR_GETUP;
    case A_JUMP: *frame_n = t / 5 > 4 ? 4 : t / 5; return SPR_JUMP;
    case A_STIFF: *frame_n = t / 4 > 5 ? 5 : t / 4; return SPR_STIFF;
    case A_KICK: *frame_n = t / 5 > 4 ? 4 : t / 5; return SPR_KICK;
    case A_PLACE: *frame_n = 0; return SPR_PLACE;
    case A_CELEB: *frame_n = (t / 12) % 2; return SPR_CELEBRATE;
    default: *frame_n = (t / 24) % 3; return b ? SPR_STAND_BALL : SPR_STAND;
  }
}

static void men(int camx, int camy) {
  uint8_t order[MEN];
  int n = m.nmen;
  for (int i = 0; i < n; i++) order[i] = (uint8_t)i;
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && m.men[order[j]].y < m.men[order[j - 1]].y; j--) {
      uint8_t t = order[j]; order[j] = order[j - 1]; order[j - 1] = t;
    }
  uint16_t pal[12];
  for (int k = 0; k < n; k++) {
    const Man *p = &m.men[order[k]];
    int sx = (int)p->x - camx, sy = (int)p->y - camy;
    if (sx < -30 || sx > SCREEN_W + 30 || sy - 30 > gfx_y1 || sy + 12 < gfx_y0) continue;
    memcpy(pal, m.pal[p->off ? 0 : 1], sizeof pal);
    pal[10] = SKIN[p->skin % 3];
    pal[11] = mul(pal[10], 6, 5);
    int fr;
    int id = man_sprite(p, &fr);
    dr_spr(id + fr, sx, sy, p->flip, pal, 1);
  }
}

/* ------------------------------------------------------------------ the match */
static void hud(void) {
  if (gfx_y0 >= 14) return;
  gfx_fill(0, 0, SCREEN_W, 14, C_BLACK);
  char b[32];
  const TeamDef *us = &RB_TEAMS[m.c->team], *op = &RB_TEAMS[m.opp];
  gfx_fill(3, 3, 3, 8, us->helm);
  snprintf(b, sizeof b, "%s %d", us->tla, m.score[0]);
  int x = 8 + dr_text(F_SMALL, 8, 3, b, C_WHITE);
  gfx_fill(x + 4, 3, 3, 8, op->helm);
  snprintf(b, sizeof b, "%s %d", op->tla, m.score[1]);
  dr_text(F_SMALL, x + 9, 3, b, C_WHITE);
  int q = m.quarter;
  int clk = m.clock > 0 ? m.clock : 0;
  if (q <= 4) snprintf(b, sizeof b, "Q%d %d:%02d", q, clk / 60, clk % 60);
  else snprintf(b, sizeof b, "OT %d:%02d", clk / 60, clk % 60);
  dr_text_c(F_SMALL, 170, 3, b, C_YELLOW);
  if (m.phase != PH_OPP && m.phase != PH_BREAK && !m.pat) {
    static const char *const D[] = {"1st", "2nd", "3rd", "4th"};
    int togo = (int)ceilf(m.first - m.los - 0.01f);
    if (m.two_pt) snprintf(b, sizeof b, "2pt");
    else if (m.first >= 100) snprintf(b, sizeof b, "%s & Goal", D[(m.down - 1) & 3]);
    else snprintf(b, sizeof b, "%s & %d", D[(m.down - 1) & 3], togo < 1 ? 1 : togo);
    dr_text_r(F_SMALL, 286, 3, b, C_WHITE);
  }
  for (int i = 0; i < m.timeouts; i++) gfx_fill(292 + i * 8, 5, 6, 4, C_YELLOW);
}

static void banner(const char *a, const char *b) {
  int w = dr_text_w(F_TECMO, a);
  int w2 = b && *b ? dr_text_w(F_SMALL, b) : 0;
  if (w2 > w) w = w2;
  w += 24;
  int h = b && *b ? 34 : 22, x = (SCREEN_W - w) / 2, y = 58;
  if (y > gfx_y1 || y + h < gfx_y0) return;
  gfx_fill_alpha(x, y, w, h, C_BLACK, 190);
  dr_text_c(F_TECMO, SCREEN_W / 2, y + 6, a, C_YELLOW);
  if (b && *b) dr_text_c(F_SMALL, SCREEN_W / 2, y + 21, b, C_WHITE);
}

static void routes(int camx, int camy) {
  for (int i = 0; i < m.nmen; i++) {
    const Man *p = &m.men[i];
    if (!p->off || p->role < R_RB || p->role > R_TE) continue;
    const RouteDef *r = &RB_ROUTES[p->route % ROUTE_COUNT];
    int px = (int)p->x - camx, py = (int)p->y - camy;
    color_t c = p->role == R_RB ? C_ROUTE_RB : C_ROUTE;
    for (int k = 0; k < r->n; k++) {
      int nx = (int)(p->x + r->p[k].x * 0.5f) - camx;
      int ny = (int)(p->y + r->p[k].y * 0.5f * p->rsign);
      if (ny < FIELD_T + 6) ny = FIELD_T + 6;
      if (ny > FIELD_B - 6) ny = FIELD_B - 6;
      ny -= camy;
      dr_line(px, py, nx, ny, c);
      px = nx;
      py = ny;
    }
    gfx_fill(px - 1, py - 1, 3, 3, c);
  }
}

static void ball(int camx, int camy) {
  const Ball *b = &m.ball;
  bool loose = b->flying || m.phase == PH_KICK_POWER || m.phase == PH_KICK_DIR;
  if (!loose) return;
  int sx = (int)b->x - camx, sy = (int)b->y - camy;
  if (b->flying) {
    for (int dy = 0; dy < 2; dy++)
      for (int dx = -2; dx <= 2; dx++) {
        int yy = sy + dy, xx = sx + dx;
        if (yy >= gfx_y0 && yy < gfx_y1 && xx >= 0 && xx < SCREEN_W) {
          color_t *pp = gfx_buf + (yy - gfx_y0) * SCREEN_W + xx;
          *pp = shadow(*pp);
        }
      }
  }
  int fr = b->flying ? (b->t / 3) % 4 : 0;
  dr_spr(SPR_BALL + fr, sx, sy - (int)b->z, false, NULL, 1);
}

static void weather(void) {
  if (m.weather == WX_CLEAR) return;
  uint32_t t = m.tick;
  for (int i = 0; i < 48; i++) {
    int x, y;
    if (m.weather == WX_RAIN) {
      x = (int)((i * 97u + t * 3u) % 330u) - 5;
      y = (int)((i * 61u + t * 9u) % 250u) - 5;
      dr_spr(SPR_RAIN, x, y, false, NULL, 1);
    } else {
      int sw = (int)(8.0f * sinf((float)(t + (uint32_t)i * 13u) * 0.05f));
      int sx = (int)(((uint32_t)i * 97u + t) % 330u) + sw;
      x = ((sx % 330) + 330) % 330 - 5;
      y = (int)(((uint32_t)i * 53u + t * 2u) % 250u) - 5;
      dr_spr(SPR_SNOW, x, y, false, NULL, 1);
    }
  }
}

static void kick_meters(int camx, int camy) {
  if (m.phase != PH_KICK_POWER && m.phase != PH_KICK_DIR) return;
  int x = 30, y = 60, h = 100;
  dr_box(x - 4, y - 4, 18, h + 8, C_BLACK);
  int f = (int)(m.kpow * (h - 2));
  gfx_fill(x + 1, y + h - 1 - f, 8, f, C_ST);
  int cx = SCREEN_W / 2, w = 160, yy = 196;
  dr_box(cx - w / 2 - 4, yy - 4, w + 8, 16, C_BLACK);
  gfx_fill(cx - 8, yy, 16, 8, RGB(40, 120, 40));
  int k = cx + (int)(m.kdir * (w / 2 - 2));
  if (m.phase == PH_KICK_DIR) gfx_fill(k - 1, yy - 2, 3, 12, C_YELLOW);
  char b[24];
  snprintf(b, sizeof b, m.pat ? "Point After" : "%d yard kick", m.kick_dist);
  dr_text_c(F_SMALL, cx, 30, b, C_WHITE);
  if (m.wind) {
    snprintf(b, sizeof b, "Wind %d mph", m.wind);
    dr_text(F_SMALL, 230, 30, b, C_WHITE);
    dr_spr(SPR_WIND, 222, 34, false, NULL, 1);
  }
  (void)camx;
  (void)camy;
}

static void choice_panel(void) {
  if (m.phase != PH_CHOICE) return;
  int x = 60, y = 70, w = 200, h = 86;
  dr_box(x, y, w, h, C_BACK);
  char t[32], ob[24];
  static const char *const D[] = {"1st", "2nd", "3rd", "4th"};
  int togo = (int)ceilf(m.first - m.los - 0.01f);
  if (m.choice == CH_TOSS) snprintf(t, sizeof t, "Coin Toss Won");
  else if (m.choice == CH_ONSIDE) snprintf(t, sizeof t, "Kickoff");
  else if (m.choice == CH_PAT) snprintf(t, sizeof t, "Touchdown!");
  else if (m.first >= 100) snprintf(t, sizeof t, "%s & Goal", D[3]);
  else snprintf(t, sizeof t, "%s & %d", D[3], togo < 1 ? 1 : togo);
  dr_text_c(F_TECMO, SCREEN_W / 2, y + 10, t, C_WHITE);
  const char *a, *b2;
  if (m.choice == CH_TOSS) { a = "Receive"; b2 = "Defer"; }
  else if (m.choice == CH_ONSIDE) {
    snprintf(ob, sizeof ob, "Onside %d%%", game_onside_chance());
    a = "Kickoff";
    b2 = ob;
  }
  else if (m.choice == CH_PAT) { a = "Kick PAT"; b2 = "Go for 2"; }
  else { a = 100 - m.los + 17 <= 62 ? "Field Goal" : "Punt"; b2 = "Go for it"; }
  const char *L[2] = {a, b2};
  dr_button_font(L, 2, 84);
  dr_button(x + 12, y + 40, 84, 30, a, m.choice_sel == 0, true);
  dr_button(x + w - 96, y + 40, 84, 30, b2, m.choice_sel == 1, true);
}

static void opp_panel(void) {
  if (m.phase != PH_OPP) return;
  gfx_fill_alpha(0, 14, SCREEN_W, SCREEN_H - 27, C_BLACK, 120);
  int x = 16, y = 50, w = 288, h = 120;
  dr_box(x, y, w, h, C_BACK);
  dr_text_c(F_TECMO, SCREEN_W / 2, y + 10, "Defense", C_DEF);
  for (int i = 0; i < m.ncomm; i++) {
    char line[56];
    snprintf(line, sizeof line, "%s", m.comm[i]);
    while (line[0] && dr_text_w(F_SMALL, line) > w - 20) line[strlen(line) - 1] = 0;
    dr_text(F_SMALL, x + 10, y + 32 + i * 18, line, i == m.ncomm - 1 ? C_YELLOW : C_WHITE);
  }
}

static void break_panel(void) {
  if (m.phase != PH_BREAK) return;
  gfx_fill(0, 14, SCREEN_W, SCREEN_H - 27, C_BACK);
  const char *t = m.quarter == 2 ? "Halftime" : m.quarter == 4 ? "Overtime" : "End of quarter";
  dr_text_c(F_TECMO, SCREEN_W / 2, 34, t, C_YELLOW);
  /* spr_scoreboard: 208x88, TLA | Q1..Q4 | T rows */
  int sx = (SCREEN_W - 208) / 2, sy = 60;
  dr_spr(SPR_SCOREBOARD, sx, sy, false, NULL, 1);
  static const int COLX[6] = {0, 64, 89, 114, 139, 164};
  for (int side = 0; side < 2; side++) {
    int ry = sy + side * 43 + 9;
    int team = side ? m.opp : m.c->team;
    dr_text_c(F_TECMO, sx + 32, ry + 1, RB_TEAMS[team].tla, C_WHITE);
    char b[8];
    for (int q = 0; q < 4; q++) {
      if (q >= m.quarter) break;
      int qv = m.qs[side][q] + (q == 3 ? m.qs[side][4] : 0);
      snprintf(b, sizeof b, "%d", qv);
      int qf = qv >= 10 ? F_SMALL : F_TECMO;
      dr_text_c(qf, sx + COLX[q + 1] + 12, ry + (qf == F_SMALL ? 3 : 1), b, C_WHITE);
    }
    snprintf(b, sizeof b, "%d", m.score[side]);
    dr_text_c(F_TECMO, sx + COLX[5] + 22, ry + 1, b, C_YELLOW);
    dr_text_c(F_SMALL, sx + 104, ry + 23, RB_TEAMS[team].name, C_WHITE);
  }
}

static void scene(void *ctx) {
  int camx = (int)m.camx, camy = (int)m.camy;
  field_rows(camx, camy);
  /* yard lines: scrimmage and first down */
  if (m.phase == PH_PRESNAP || m.phase == PH_DROPBACK || m.phase == PH_CHOICE || m.phase == PH_HANDOFF) {
    int lx = (int)YARD_X(m.los) - camx;
    gfx_fill(lx, FIELD_T - camy, 1, FIELD_B - FIELD_T, C_ROUTE_RB);
    if (m.first < 100 && !m.two_pt) gfx_fill((int)YARD_X(m.first) - camx, FIELD_T - camy, 1, FIELD_B - FIELD_T, C_YELLOW);
  }
  /* goal posts behind the end lines */
  dr_spr(SPR_GOAL_SHADOW, 1252 - camx, FIELD_MID - camy, false, NULL, 1);
  dr_spr(SPR_GOAL_SHADOW, 48 - camx, FIELD_MID - camy, true, NULL, 1);
  if (m.phase == PH_PRESNAP && !m.two_pt) routes(camx, camy);
  men(camx, camy);
  dr_spr(SPR_GOALPOST, 1252 - camx, FIELD_MID - camy, false, NULL, 1);
  dr_spr(SPR_GOALPOST, 48 - camx, FIELD_MID - camy, true, NULL, 1);
  ball(camx, camy);
  if (m.phase == PH_DROPBACK) dr_spr(SPR_AIM, (int)m.aimx - camx, (int)m.aimy - camy, false, NULL, 1);
  weather();
  kick_meters(camx, camy);
  hud();
  if (m.msg_t > 0 && m.phase != PH_OPP && m.phase != PH_BREAK && m.phase != PH_CHOICE) banner(m.msg, m.msg2);
  choice_panel();
  opp_panel();
  break_panel();
  const char *keys;
  switch (m.phase) {
    case PH_PRESNAP: keys = m.clock_run && m.timeouts ? "OK=Pass|Shift=Run|Alpha=Audible|Var=Timeout" : "OK=Pass|Shift=Run|Alpha=Audible|Back=Pause"; break;
    case PH_DROPBACK: keys = "Arrows=Aim|OK=Throw|Shift=Bullet|Back=Pause"; break;
    case PH_RUN: case PH_HANDOFF: keys = "Arrows=Run|OK=Juke|Shift=Dive|Back=Pause"; break;
    case PH_CHOICE: keys = "Arrows=Choose|OK=Confirm|Back=Pause"; break;
    case PH_KICK_POWER: keys = "OK=Set power"; break;
    case PH_KICK_DIR: keys = "OK=Kick"; break;
    case PH_OPP: case PH_BREAK: case PH_DEAD: keys = "OK=Continue|Back=Pause"; break;
    default: keys = "Back=Pause"; break;
  }
  dr_keyline(keys);
  (void)ctx;
}

void draw_match(void) { gfx_render(scene, NULL, 0, SCREEN_H); }
void draw_match_strip(void) { scene(NULL); }
