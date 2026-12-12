#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("Os")
#endif
/* Flat drawing over a band (draw.h). */
#include "draw.h"
#include "../../common/np_text.h"

static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }
static uint16_t *row(int y) { return r_col + (y - r_y0) * SCREEN_W; }

void d_fill(int x, int y, int w, int h, uint16_t c) {
  int x0 = imax(x, 0), x1 = imin(x + w, SCREEN_W), y0 = imax(y, r_y0), y1 = imin(y + h, r_y1);
  for (int j = y0; j < y1; j++) {
    uint16_t *p = row(j);
    for (int i = x0; i < x1; i++) p[i] = c;
  }
}

void d_fill_a(int x, int y, int w, int h, uint16_t c, int a) {
  if (a >= 255) {
    d_fill(x, y, w, h, c);
    return;
  }
  int x0 = imax(x, 0), x1 = imin(x + w, SCREEN_W), y0 = imax(y, r_y0), y1 = imin(y + h, r_y1), t = a >> 3;
  for (int j = y0; j < y1; j++) {
    uint16_t *p = row(j);
    for (int i = x0; i < x1; i++) p[i] = r_mix565(p[i], c, t);
  }
}

void d_vgrad(int x, int y, int w, int h, uint32_t top, uint32_t bottom) {
  int y0 = imax(y, r_y0), y1 = imin(y + h, r_y1);
  for (int j = y0; j < y1; j++) d_fill(x, j, w, 1, r_565(r_mix888(top, bottom, h > 1 ? (j - y) * 256 / (h - 1) : 0)));
}

/* coverage of a pixel by a round box, in 1/32: from the distance to the nearest rounded corner */
static int rr_cover(int i, int j, int x, int y, int w, int h, int r) {
  float px = (float)i + 0.5f, py = (float)j + 0.5f, cx = px, cy = py;
  if (px < x + r) cx = (float)(x + r);
  else if (px > x + w - r) cx = (float)(x + w - r);
  if (py < y + r) cy = (float)(y + r);
  else if (py > y + h - r) cy = (float)(y + h - r);
  float dx = px - cx, dy = py - cy, d2 = dx * dx + dy * dy;
  if (d2 <= (r - 1) * (r - 1)) return 32;
  if (d2 >= (r + 1) * (r + 1)) return 0;
  float e = (float)r - __builtin_sqrtf(d2) + 0.5f;
  return e >= 1 ? 32 : e <= 0 ? 0 : (int)(e * 32);
}

void d_rrect(int x, int y, int w, int h, int r, uint16_t c, int a) {
  if (r * 2 > w) r = w / 2;
  if (r * 2 > h) r = h / 2;
  int y0 = imax(y, r_y0), y1 = imin(y + h, r_y1);
  for (int j = y0; j < y1; j++) {
    uint16_t *p = row(j);
    bool edge = j < y + r || j >= y + h - r;
    int x0 = imax(x, 0), x1 = imin(x + w, SCREEN_W);
    for (int i = x0; i < x1; i++) {
      int k = 32;
      if (edge && (i < x + r || i >= x + w - r)) k = rr_cover(i, j, x, y, w, h, r);
      if (!k) continue;
      k = k * a >> 8;
      p[i] = k >= 32 ? c : r_mix565(p[i], c, k);
    }
  }
}

void d_panel(int x, int y, int w, int h, int r, int t, uint32_t border, uint32_t top, uint32_t bottom) {
  d_rrect(x, y, w, h, r, r_565(border), 255);
  int iy = imax(y + t, r_y0), iy1 = imin(y + h - t, r_y1), ih = h - 2 * t;
  for (int j = iy; j < iy1; j++) {
    uint16_t c = r_565(r_mix888(top, bottom, ih > 1 ? (j - y - t) * 256 / (ih - 1) : 0));
    uint16_t *p = row(j);
    int ri = imax(r - t, 1);
    bool edge = j < y + t + ri || j >= y + h - t - ri;
    for (int i = imax(x + t, 0), i1 = imin(x + w - t, SCREEN_W); i < i1; i++) {
      int k = 32;
      if (edge && (i < x + t + ri || i >= x + w - t - ri)) k = rr_cover(i, j, x + t, y + t, w - 2 * t, h - 2 * t, ri);
      if (k) p[i] = k >= 32 ? c : r_mix565(p[i], c, k);
    }
  }
}

void d_disc(float cx, float cy, float r, uint16_t c, int a) {
  int y0 = imax((int)(cy - r - 1), r_y0), y1 = imin((int)(cy + r + 2), r_y1);
  for (int j = y0; j < y1; j++) {
    float dy = (float)j + 0.5f - cy;
    if (dy * dy >= (r + 1) * (r + 1)) continue;
    uint16_t *p = row(j);
    int x0 = imax((int)(cx - r - 1), 0), x1 = imin((int)(cx + r + 2), SCREEN_W);
    for (int i = x0; i < x1; i++) {
      float dx = (float)i + 0.5f - cx, d2 = dx * dx + dy * dy;
      if (d2 >= (r + 0.5f) * (r + 0.5f)) continue;
      float e = r + 0.5f - __builtin_sqrtf(d2);
      int k = e >= 1 ? 32 : (int)(e * 32);
      k = k * a >> 8;
      p[i] = k >= 32 ? c : r_mix565(p[i], c, k);
    }
  }
}

void d_ring(float cx, float cy, float r, float t, uint16_t c, int a) {
  int y0 = imax((int)(cy - r - 1), r_y0), y1 = imin((int)(cy + r + 2), r_y1);
  for (int j = y0; j < y1; j++) {
    float dy = (float)j + 0.5f - cy;
    uint16_t *p = row(j);
    for (int i = imax((int)(cx - r - 1), 0), i1 = imin((int)(cx + r + 2), SCREEN_W); i < i1; i++) {
      float dx = (float)i + 0.5f - cx, d = __builtin_sqrtf(dx * dx + dy * dy);
      float e = t / 2 + 0.5f - (d > r - t / 2 ? d - (r - t / 2) : (r - t / 2) - d);
      if (e <= 0) continue;
      int k = e >= 1 ? 32 : (int)(e * 32);
      k = k * a >> 8;
      p[i] = k >= 32 ? c : r_mix565(p[i], c, k);
    }
  }
}

void d_poly(const float *xy, int n, uint16_t c, int a) {
  float ymin = 1e9f, ymax = -1e9f;
  for (int i = 0; i < n; i++) {
    if (xy[2 * i + 1] < ymin) ymin = xy[2 * i + 1];
    if (xy[2 * i + 1] > ymax) ymax = xy[2 * i + 1];
  }
  int y0 = imax((int)(ymin + 0.5f), r_y0), y1 = imin((int)(ymax + 0.5f), r_y1), t = a >> 3;
  for (int j = y0; j < y1; j++) {
    float yc = (float)j + 0.5f, xl = 1e9f, xr = -1e9f;
    for (int i = 0, k = n - 1; i < n; k = i++) {
      float ya = xy[2 * k + 1], yb = xy[2 * i + 1];
      if ((ya <= yc) == (yb <= yc)) continue;
      float x = xy[2 * k] + (yc - ya) * (xy[2 * i] - xy[2 * k]) / (yb - ya);
      if (x < xl) xl = x;
      if (x > xr) xr = x;
    }
    if (xl > xr) continue;
    int x0 = imax((int)(xl + 0.5f), 0), x1 = imin((int)(xr + 0.5f), SCREEN_W);
    uint16_t *p = row(j);
    for (int i = x0; i < x1; i++) p[i] = t >= 31 ? c : r_mix565(p[i], c, t);
  }
}

void d_line(float x0, float y0, float x1, float y1, float t, uint16_t c, int a) {
  float dx = x1 - x0, dy = y1 - y0, l = __builtin_sqrtf(dx * dx + dy * dy);
  if (l < 0.01f) return;
  float nx = -dy / l * t / 2, ny = dx / l * t / 2;
  float q[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
  d_poly(q, 4, c, a);
}

void d_dim(int a) { d_fill_a(0, r_y0, SCREEN_W, BAND_H, 0, a); }

/* ---------------------------------------------------------------- text */
#if !NP_TEXT_EXTRA
static const Glyph *glyph_of(const Font *f, char ch) {
  unsigned c = (unsigned char)ch;
  if (c < f->first || c >= (unsigned)f->first + f->count) c = '?';
  return &f->glyphs[c - f->first];
}
#endif

static void glyph(const uint8_t *data, const Glyph *g, int x, int baseline, uint16_t c, int a) {
  int top = baseline + g->y, left = x + g->x;
  if (top >= r_y1 || top + g->h <= r_y0) return;
  const uint8_t *d = data + g->offset;
  for (int j = 0; j < g->h; j++) {
    int y = top + j;
    if (y < r_y0 || y >= r_y1) continue;
    uint16_t *p = row(y);
    for (int i = 0; i < g->w; i++) {
      int k = j * g->w + i, v = d[k >> 1] >> ((k & 1) * 4) & 15, xx = left + i;
      if (!v || xx < 0 || xx >= SCREEN_W) continue;
      int t = (v * 2 + (v >> 3)) * a >> 8;   /* 0..15 to 0..32 */
      p[xx] = t >= 32 ? c : r_mix565(p[xx], c, t);
    }
  }
}

#if !NP_TEXT_EXTRA
int d_text(const Font *f, int x, int baseline, const char *s, uint16_t c, int a) {
  for (; *s; s++) {
    const Glyph *g = glyph_of(f, *s);
    if (g->w) glyph(f->data, g, x, baseline, c, a);
    x += g->advance;
  }
  return x;
}

/* the text's outline (and shadow): the letters grown by t pixels, from the font's tables */
static void outline(const Font *f, int t, int x, int baseline, const char *s, uint16_t c) {
  const Glyph *table = f->outline[t - 1];
  for (; *s; s++) {
    unsigned ch = (unsigned char)*s;
    if (ch < f->first || ch >= (unsigned)f->first + f->count) ch = '?';
    const Glyph *g = &table[ch - f->first];
    if (g->w) glyph(f->outline_data[t - 1], g, x, baseline, c, 255);
    x += glyph_of(f, *s)->advance;
  }
}

int d_text_width(const Font *f, const char *s) {
  int w = 0;
  for (; *s; s++) w += glyph_of(f, *s)->advance;
  return w;
}
#else
/* In another language: a letter at a time (UTF-8). The small font's French letters are src/fontx.h's
 * (tools/fontx.py); Chinese ones, and those of the game's lettering (ASCII only), come from the 12-pixel font. */
#include "fontx.h"
/* A 12-pixel letter as rows of bits, scale times as big, its line's top at (XT, XT): drawn once, then grown for its
 * outline and put down a row at a time */
#define XT 2                      /* (the masks' margin: the thickest outline) */
#define XM (12 * 2 + 2 * XT + 2)  /* (their rows: a letter twice as big, grown) */
static void xmplot(int x, int y, void *ctx) {
  if ((unsigned)x < 32 && (unsigned)y < XM) ((uint32_t *)ctx)[y] |= 1u << x;
}
static void xmask(uint32_t cp, int scale, uint32_t *g) {
  for (int j = 0; j < XM; j++) g[j] = 0;
  np_xdraw(cp, XT, XT, scale, xmplot, g);
}
/* (its outline: the letter moved by up to t pixels each way, and one more down) */
static void xgrow(const uint32_t *g, uint32_t *m, int t) {
  for (int j = 0; j < XM; j++) {
    uint32_t s = 0;
    for (int dy = -t; dy <= t + 1; dy++) {
      int k = j - dy;
      uint32_t r = k >= 0 && k < XM ? g[k] : 0, h = dy ? r : 0;
      for (int dx = 1; dx <= t; dx++) h |= r << dx | r >> dx;
      s |= h;
    }
    m[j] = s;
  }
}
/* (a mask's pixels in c, a shows how much, 0..32; the mask's corner at (x, y)) */
static void xstamp(const uint32_t *m, int x, int y, uint16_t c, int a) {
  for (int j = 0; j < XM; j++) {
    int yy = y + j;
    if (yy < r_y0 || yy >= r_y1 || !m[j]) continue;
    uint16_t *p = row(yy);
    for (uint32_t r = m[j]; r; r &= r - 1) {
      int xx = x + __builtin_ctz(r);
      if (xx >= 0 && xx < SCREEN_W) p[xx] = a >= 32 ? c : r_mix565(p[xx], c, a);
    }
  }
}
/* (a 12-pixel letter, scale times as big, its outline t pixels: not in this band) */
static bool xout(int top, int scale, int t) { return top - t >= r_y1 || top + 12 * scale + t + 1 <= r_y0; }
/* a 12-pixel letter, its line's top at top, scale times as big; an outline t pixels thick (and one lower) first */
static void xletter(uint32_t cp, int x, int top, int scale, uint16_t fill, uint16_t line, int t, int a) {
  if (xout(top, scale, t)) return;
  uint32_t g[XM], m[XM];
  xmask(cp, scale, g);
  if (t) {
    xgrow(g, m, t);
    xstamp(m, x - XT, top - XT, line, a * 33 >> 8);
  }
  xstamp(g, x - XT, top - XT, fill, a * 33 >> 8);
}
static uint32_t next_letter(const char **s) {
  uint32_t c = np_utf8(s);
  return c == 0xA0 || c == 0x202F ? ' ' : c;   /* (no-break spaces) */
}

/* s's next letter in f: its index (in f, or FX + its index in fontx.h), or -1 for a 12-pixel one (*cp) */
#define FX 256
static int letter(const Font *f, const char **s, uint32_t *cp) {
  uint32_t c = *cp = next_letter(s);
  if (c >= f->first && c < (uint32_t)f->first + f->count) return (int)(c - f->first);
  if (f == &font_small)
    for (int k = 0; k < FX_N; k++)
      if (fx_codes[k] == c) return FX + k;
  if (np_xglyph(c)) return -1;
  return '?' - f->first;
}
static const Glyph *glyph_at(const Font *f, int k, int t, const uint8_t **data) {
  if (k >= FX) return *data = t ? fx_small_o1_data : fx_small_data, &(t ? fx_small_o1_glyphs : fx_small_glyphs)[k - FX];
  return *data = t ? f->outline_data[t - 1] : f->data, &(t ? f->outline[t - 1] : f->glyphs)[k];
}
static int advance(const Font *f, int k, uint32_t cp) {
  const uint8_t *d;
  return k < 0 ? np_xadvance(cp, 1) : glyph_at(f, k, 0, &d)->advance;
}
#define XTOP(baseline) ((baseline) - 10)   /* a 12-pixel letter's top: its middle on the capitals' */

int d_text(const Font *f, int x, int baseline, const char *s, uint16_t c, int a) {
  while (*s) {
    uint32_t cp;
    int k = letter(f, &s, &cp);
    if (k < 0) xletter(cp, x, XTOP(baseline), 1, c, 0, 0, a);
    else {
      const uint8_t *d;
      const Glyph *g = glyph_at(f, k, 0, &d);
      if (g->w) glyph(d, g, x, baseline, c, a);
    }
    x += advance(f, k, cp);
  }
  return x;
}

static void outline(const Font *f, int t, int x, int baseline, const char *s, uint16_t c) {
  while (*s) {
    uint32_t cp;
    int k = letter(f, &s, &cp);
    if (k < 0 && !xout(XTOP(baseline), 1, t)) {
      uint32_t g[XM], m[XM];
      xmask(cp, 1, g);
      xgrow(g, m, t);
      xstamp(m, x - XT, XTOP(baseline) - XT, c, 32);
    } else if (k >= 0) {
      const uint8_t *d;
      const Glyph *g = glyph_at(f, k, t, &d);
      if (g->w) glyph(d, g, x, baseline, c, 255);
    }
    x += advance(f, k, cp);
  }
}

int d_text_width(const Font *f, const char *s) {
  int w = 0;
  while (*s) {
    uint32_t cp;
    int k = letter(f, &s, &cp);
    w += advance(f, k, cp);
  }
  return w;
}
#endif

void d_label(const Font *f, int x, int baseline, const char *s, uint16_t fill, uint16_t line, int t, int align) {
  int w = d_text_width(f, s);
  if (align == 0) x -= w / 2;
  else if (align > 0) x -= w;
  if (baseline - f->ascent - t >= r_y1 || baseline + f->descent + t + 2 < r_y0) return;
  if (t > 0) outline(f, t > 2 ? 2 : t, x, baseline, s, line);
  d_text(f, x, baseline, s, fill, 255);
}

/* ---------------------------------------------------------------- the game's pictures */
/* (drawn every frame: fast rather than small) */
#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("O2")))
#endif
static void blit(const HudPic *p, int x, int y, int a256, int flip, int from_row) {
  int y0 = imax(y + from_row, r_y0), y1 = imin(y + p->h, r_y1);
  int x0 = imax(x, 0), x1 = imin(x + p->w, SCREEN_W);
  if (y0 >= y1 || x0 >= x1) return;
  for (int j = y0; j < y1; j++) {
    const uint8_t *src = hud_px + p->off + (j - y) * p->w;
    uint16_t *d = row(j);
    /* (the picture's pixel for screen x is src[x - x], or mirrored src[w - 1 - (x - x)]: a step of 1 or -1) */
    int base = flip ? p->w - 1 + x : -x, ds = flip ? -1 : 1;
    if (a256 == 256)
      for (int i = x0; i < x1; i++) {
        uint8_t k = src[base + ds * i];
        if (!k) continue;
        int a = hud_alpha[k];
        d[i] = a >= 248 ? hud_pal[k] : r_mix565(d[i], hud_pal[k], a >> 3);
      }
    else
      for (int i = x0; i < x1; i++) {
        uint8_t k = src[base + ds * i];
        if (!k) continue;
        int a = hud_alpha[k] * a256 >> 8;
        d[i] = a >= 248 ? hud_pal[k] : r_mix565(d[i], hud_pal[k], a >> 3);
      }
  }
}

void d_pic(int pic, int x, int y, int a256, int flip, int from_row) { blit(&hud_pics[pic], x, y, a256, flip, from_row); }

static const HudPic *gold_of(const HudFont *f, char ch) {
  int c = (uint8_t)ch - f->first;
  return &hud_pics[f->at + (c >= 0 && c < f->count ? c : 0)];
}


static const HudPic *white_of(char ch) {
  int c = (uint8_t)ch - hud_white.first;
  return &hud_white_pics[c >= 0 && c < hud_white.count ? c : 0];
}

#if !NP_TEXT_EXTRA
int d_gold_width(const HudFont *f, const char *s) {
  int w = 0;
  for (; *s; s++) w += gold_of(f, *s)->advance;
  return w;
}

int d_gold(const HudFont *f, int x, int y, const char *s, int align, int a256) {
  int w = d_gold_width(f, s);
  x -= align < 0 ? 0 : align == 0 ? w / 2 : w;
  if (y >= r_y1 || y + f->line < r_y0) return w;
  for (; *s; s++) {
    const HudPic *g = gold_of(f, *s);
    if (g->w > 1) blit(g, x + g->ox, y + g->oy, a256, 0, 0);
    x += g->advance;
  }
  return w;
}


int d_white_width(const char *s, int n) {
  int w = 0;
  for (; *s && n; s++, n--) w += white_of(*s)->advance;
  return w;
}

int d_white(int x, int y, const char *s, int n, uint16_t c, int align) {
  int w = d_white_width(s, n);
  x -= align < 0 ? 0 : align == 0 ? w / 2 : w;
  if (y >= r_y1 || y + hud_white.line < r_y0) return w;
  for (; *s && n; s++, n--) {
    const HudPic *g = white_of(*s);
    int gx = x + g->ox, gy = y + g->oy;
    int y0 = imax(gy, r_y0), y1 = imin(gy + g->h, r_y1), x0 = imax(gx, 0), x1 = imin(gx + g->w, SCREEN_W);
    for (int j = y0; j < y1; j++) {
      const uint8_t *src = hud_white_px + g->off + (j - gy) * g->w - gx;
      uint16_t *d = row(j);
      for (int i = x0; i < x1; i++) {
        int a = src[i];
        if (a) d[i] = a >= 248 ? c : r_mix565(d[i], c, a >> 3);
      }
    }
    x += g->advance;
  }
  return w;
}
#else
/* (the gold lettering's Chinese letters twice as big as the 12-pixel font's, in its gold with a dark edge) */
static int gold_scale(const HudFont *f) { return f->line >= 24 ? 2 : 1; }
static bool gold_letter(uint32_t *c) {   /* false for a 12-pixel one */
  if (*c < 128) return true;
  if (np_xglyph(*c)) return false;
  *c = '?';
  return true;
}

/* (a space between digits, 25 000, a little wider: the lettering's is narrow) */
static int gold_space(const char *s, uint32_t c, uint32_t prev) { return c == ' ' && prev - '0' < 10 && (uint32_t)*s - '0' < 10 ? 2 : 0; }

int d_gold_width(const HudFont *f, const char *s) {
  int w = 0;
  uint32_t prev = 0;
  while (*s) {
    uint32_t c = next_letter(&s);
    w += gold_letter(&c) ? gold_of(f, (char)c)->advance + gold_space(s, c, prev) : np_xadvance(c, gold_scale(f)) + 2;
    prev = c;
  }
  return w;
}

int d_gold(const HudFont *f, int x, int y, const char *s, int align, int a256) {
  int w = d_gold_width(f, s);
  x -= align < 0 ? 0 : align == 0 ? w / 2 : w;
  if (y >= r_y1 || y + f->line < r_y0) return w;
  uint32_t prev = 0;
  while (*s) {
    uint32_t c = next_letter(&s);
    if (gold_letter(&c)) {
      const HudPic *g = gold_of(f, (char)c);
      if (g->w > 1) blit(g, x + g->ox, y + g->oy, a256, 0, 0);
      x += g->advance + gold_space(s, c, prev);
    } else {
      int sc = gold_scale(f);
      xletter(c, x + 1, y + (f->line - 12 * sc) / 2, sc, C(0xF2C850), C(0x3A2208), 1, a256 > 255 ? 255 : a256);
      x += np_xadvance(c, sc) + 2;
    }
    prev = c;
  }
  return w;
}

/* (n: its first n bytes, or -1 all) */
int d_white_width(const char *s, int n) {
  int w = 0;
  for (const char *e = s + (n < 0 ? 0x7FFF : n); *s && s < e;) {
    uint32_t c = next_letter(&s);
    w += c < 128 ? white_of((char)c)->advance : np_xglyph(c) ? np_xadvance(c, 1) : white_of('?')->advance;
  }
  return w;
}

int d_white(int x, int y, const char *s, int n, uint16_t c, int align) {
  int w = d_white_width(s, n);
  x -= align < 0 ? 0 : align == 0 ? w / 2 : w;
  if (y >= r_y1 || y + hud_white.line < r_y0) return w;
  for (const char *e = s + (n < 0 ? 0x7FFF : n); *s && s < e;) {
    uint32_t cp = next_letter(&s);
    if (cp >= 128 && np_xglyph(cp)) {
      xletter(cp, x, y + (hud_white.line - 12) / 2, 1, c, 0, 0, 255);
      x += np_xadvance(cp, 1);
      continue;
    }
    const HudPic *g = white_of(cp < 128 ? (char)cp : '?');
    int gx = x + g->ox, gy = y + g->oy;
    int y0 = imax(gy, r_y0), y1 = imin(gy + g->h, r_y1), x0 = imax(gx, 0), x1 = imin(gx + g->w, SCREEN_W);
    for (int j = y0; j < y1; j++) {
      const uint8_t *src = hud_white_px + g->off + (j - gy) * g->w - gx;
      uint16_t *d = row(j);
      for (int i = x0; i < x1; i++) {
        int a = src[i];
        if (a) d[i] = a >= 248 ? c : r_mix565(d[i], c, a >> 3);
      }
    }
    x += g->advance;
  }
  return w;
}

/* part of a picture: its columns c0..c1 and rows r0..r1, the picture's top-left at (x, y) */
void d_pic_part(int pic, int x, int y, int c0, int r0, int c1, int r1, int a256) {
  const HudPic *p = &hud_pics[pic];
  int y0 = imax(y + r0, r_y0), y1 = imin(y + r1, r_y1), x0 = imax(x + c0, 0), x1 = imin(x + c1, SCREEN_W);
  for (int j = y0; j < y1; j++) {
    const uint8_t *src = hud_px + p->off + (j - y) * p->w - x;
    uint16_t *d = row(j);
    for (int i = x0; i < x1; i++) {
      uint8_t k = src[i];
      if (!k) continue;
      int a = hud_alpha[k] * a256 >> 8;
      d[i] = a >= 248 ? hud_pal[k] : r_mix565(d[i], hud_pal[k], a >> 3);
    }
  }
}
#endif
