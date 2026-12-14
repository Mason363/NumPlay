/* The home screen: a carousel of game cards. The selected card is large,
 * its neighbours peek in from the sides, and the card cycles through the
 * game's screenshots. The last card opens the settings; the Classics card, a
 * grid of the classic games (np_game_t.classic), by their icons. */
#include "ui.h"
#include "live.h"
#include "../../games/common/np_text.h"

#define CARD_W 200
#define CARD_H 152
#define CARD_CX 160
#define CARD_CY 103
/* the lines under it (Chinese letters stand taller than Nunito's) */
#ifdef NP_TEXT_ZH
#define CREDIT_Y 191
#define TITLE_Y 215
#else
#define CREDIT_Y 193
#define TITLE_Y 213
#endif
#define SPACING 184
#define FRAME 4
#define SHOT_MS 2600
#define SLIDE_MS 520

#define SETTINGS_TOP 0x4A5163
#define SETTINGS_BOTTOM 0x1C1F27
#define SETTINGS_ACCENT 0x6C7A96
#define CLASSICS -4 /* the Classics card */
#define CLASSICS_TOP 0x2E8A5C
#define CLASSICS_BOTTOM 0x0B2A1B
#define CLASSICS_ACCENT 0x37C98A
/* the grid: its first icon, from one to the next */
#define GRID_Y 28
#define GRID_PX 66
#define GRID_PY 53

typedef struct {
  int n;
  int8_t item[NP_MAX_GAMES + 1]; /* game index, -1 for the settings card, CLASSICS */
  int sel;
  float pos;            /* scroll position, in cards */
  int shot;             /* screenshot shown on the selected card */
  float slide;          /* 0..1 while sliding to the next screenshot */
  uint32_t shot_time;   /* ms spent on the current screenshot */
  float badge;          /* play badge, 0..1 */
  float zoom;           /* launch animation, 0..1 */
  float intro;
  /* Classics: open; its game picked; its first row shown; the frame round it, on its way; the grid
     coming in (0..1) or going; its game launching (0..1); the background from the game before (0..1) */
  bool grid, leaving;
  int gsel, gtop;
  float rx, ry, gfade, gzoom, gbg;
  uint32_t from_top, from_bottom;
} home_t;

static int8_t cls[NP_MAX_GAMES]; /* the classics there are */
static int ncls, last_classic;

static bool opened; /* (not first_open = true: Epsilon 26.4.1 can leave an app's .data wrong) */

static uint32_t item_color(int game, int which) {
  if (game == CLASSICS) return which == 0 ? CLASSICS_TOP : which == 1 ? CLASSICS_BOTTOM : CLASSICS_ACCENT;
  if (game < 0) return which == 0 ? SETTINGS_TOP : which == 1 ? SETTINGS_BOTTOM : SETTINGS_ACCENT;
  const np_game_t *g = &np_games[game];
  return which == 0 ? g->top : which == 1 ? g->bottom : g->accent;
}

static const char *item_title(int game) {
  return game == CLASSICS ? T("Classics") : game < 0 ? T("Settings") : np_games[game].title;
}
/* s at o; where it ends */
static char *put(char *o, const char *s) {
  while (*s) *o++ = *s++;
  return o;
}
/* under the name, the tagline; or, when the calculator's software gives apps too little RAM for the
 * game, how much it lacks */
static const char *item_tagline(int game) {
  if (game == CLASSICS) { /* the first three, and more */
    static char line[128];
    char *o = line;
    for (int k = 0; k < ncls && k < 3; k++) o = put(k ? put(o, T(", ")) : o, np_games[cls[k]].title);
    *(ncls > 3 ? put(o, T(" and more")) : o) = 0;
    return line;
  }
  if (game < 0) {
#if !NP_BUNDLE
    static bool checked, damaged;
    if (!checked) checked = true, damaged = np_games_damaged() > 0;
    if (damaged) return T("Games missing: install NumPlay again");
#endif
    return T("Reset, uninstall, more");
  }
  uint32_t missing = np_game_ram_missing(game);
  if (!missing) return np_games[game].tagline;
  static char line[96];
  char digits[8];
  int n = 0;
  for (uint32_t kb = (missing + 1023) / 1024; kb || !n; kb /= 10) digits[n++] = (char)('0' + kb % 10);
  char *o = put(line, T("Needs "));
  while (n) *o++ = digits[--n];
  *put(o, T(" KB more memory")) = 0;
  return line;
}

static float absf(float v) { return v < 0 ? -v : v; }

/* ---- drawing */
static void draw_settings_art(int x, int y, int w, int h, int dim) {
  uint32_t top = gfx_lerp888(0x59627A, 0, dim), bottom = gfx_lerp888(0x2A2F3B, 0, dim);
  gfx_vgrad(x, y, w, h, top, bottom);
  const np_icon_t *gear = &np_icon_gear;
  if (w > gear->w + 8) gfx_icon(gear, x + (w - gear->w) / 2, y + (h - gear->h) / 2 - 2, 0xFFFF, 200 - dim / 2);
}

/* Classics: the grid's first row shown, for the classic picked */
static int grid_top(int sel) { return NP_CLAMP(sel / 3 - 1, 0, NP_MAX((ncls + 2) / 3 - 3, 0)); }
/* where classic k's icon is on the grid's screen */
static void grid_at(int k, int top, int *x, int *y) {
  int cols = NP_MIN(ncls, 3), rows = NP_MIN((ncls + 2) / 3, 3);
  *x = 160 - ((cols - 1) * GRID_PX + ICON_S) / 2 + k % 3 * GRID_PX;
  *y = GRID_Y + (3 - rows) * GRID_PY / 2 + (k / 3 - top) * GRID_PY;
}
/* the grid's icons in (x, y, w, h), the screen made that size; dim: how dark, but the one picked */
static void draw_icons(int top, int x, int y, int w, int h, int dim, int sel) {
  for (int k = top * 3; k < ncls && k < top * 3 + 9; k++) {
    int gx, gy;
    grid_at(k, top, &gx, &gy);
    const np_shot_t *s = &np_games[cls[k]].shots[0];
    int ix = x + gx * w / SCREEN_W, iy = y + gy * h / SCREEN_H, iw = ICON_S * w / SCREEN_W;
    if (iy >= gfx_y1 || iy + iw <= gfx_y0) continue;
    const uint8_t *px = ui_icon(cls[k]);
    if (px) gfx_image(px, s->palette, s->ncolors, ICON_S, ICON_S, ix, iy, iw, iw, iw / 4, k == sel ? 0 : dim);
    else gfx_rrect(ix, iy, iw, iw, iw / 4, gfx_rgb(np_games[cls[k]].top), 256);
  }
}
static void draw_classics_art(int x, int y, int w, int h, int dim) {
  gfx_vgrad(x, y, w, h, gfx_lerp888(CLASSICS_TOP, 0, dim), gfx_lerp888(CLASSICS_BOTTOM, 0, dim));
  draw_icons(grid_top(last_classic), x, y, w, h, dim, -1);
}

static void draw_card(home_t *h, int k, float d) {
  int game = h->item[k];
  float ad = absf(d);
  float s = 1 - 0.26f * NP_MIN(ad, 1.5f);
  float z = h->zoom;
  float cx = CARD_CX + d * SPACING, cy = CARD_CY;
  float w = CARD_W * s, hh = CARD_H * s;
  float frame = FRAME * s, radius = 12 * s;
  int dim = (int)(130 * NP_MIN(ad, 1.f));
  if (k == h->sel && z > 0) {  /* launching: grow to the whole screen */
    float e = ui_ease_in_out(z);
    cx += (160 - cx) * e;
    cy += (120 - cy) * e;
    w += (SCREEN_W + 2 * frame - w) * e;
    hh += (SCREEN_H + 2 * frame - hh) * e;
    radius *= 1 - e;
  }
  int x = (int)(cx - w / 2), y = (int)(cy - hh / 2), iw = (int)w, ih = (int)hh;
  if (x >= SCREEN_W || x + iw <= 0) return;
  if (ad < 0.6f && z == 0) gfx_shadow(x, y + 5, iw, ih, (int)radius, 12, 120);
  color_t frame_color = gfx_mix(0xFFFF, 0, dim >> 3);
  gfx_rrect(x, y, iw, ih, (int)radius, frame_color, 256);
  int fx = (int)frame, ir = NP_MAX((int)(radius - frame + 1), 0);
  int ix = x + fx, iy = y + fx, iiw = iw - 2 * fx, iih = ih - 2 * fx;
  if (game == CLASSICS) {
    draw_classics_art(ix, iy, iiw, iih, dim);
  } else if (game < 0) {
    draw_settings_art(ix, iy, iiw, iih, dim);
  } else {
    const np_game_t *g = &np_games[game];
    int shot = k == h->sel ? h->shot : 0;
    gfx_clip_x0 = NP_MAX(ix, 0);
    gfx_clip_x1 = NP_MIN(ix + iiw, SCREEN_W);
    int off = k == h->sel ? (int)(ui_ease_in_out(h->slide) * iiw) : 0;
    const uint8_t *px = ui_shot(game, shot);
    const np_shot_t *sh = &g->shots[shot];
    if (px) gfx_image(px, sh->palette, sh->ncolors, SHOT_W, SHOT_H, ix - off, iy, iiw, iih, 0, dim);
    else gfx_fill(ix, iy, iiw, iih, gfx_rgb(gfx_lerp888(g->bottom, 0, dim)));
    if (off) {
      int next = (shot + 1) % g->nshots;
      const uint8_t *px2 = ui_shot(game, next);
      const np_shot_t *sh2 = &g->shots[next];
      if (px2) gfx_image(px2, sh2->palette, sh2->ncolors, SHOT_W, SHOT_H, ix - off + iiw, iy, iiw, iih, 0, dim);
    }
    gfx_clip_x0 = 0;
    gfx_clip_x1 = SCREEN_W;
  }
  gfx_corners(ix, iy, iiw, iih, ir, frame_color);
  /* play badge on the selected game (not on one there isn't the RAM for) */
  if (k == h->sel && game >= 0 && h->badge > 0 && z == 0 && !np_game_ram_missing(game)) {
    float b = ui_ease_out(h->badge);
    int r = (int)(15 * b);
    int bx = x + iw - 14, by = y + ih - 14;
    gfx_circle(bx, by + 2, r + 2, 0, 60);
    gfx_circle(bx, by, r + 2, 0xFFFF, 256);
    gfx_circle(bx, by, r, gfx_rgb(item_color(game, 2)), 256);
    if (b > 0.8f) gfx_icon(&np_icon_play, bx - 4, by - 6, 0xFFFF, (int)(256 * (b - 0.8f) * 5));
  }
}

static void scene(void *ctx) {
  home_t *h = ctx;
  /* background: the theme of the card in front, blended while scrolling */
  int a = (int)h->pos;
  if (a < 0) a = 0;
  if (a > h->n - 1) a = h->n - 1;
  int b = NP_MIN(a + 1, h->n - 1);
  int t = (int)((h->pos - a) * 256);
  t = NP_CLAMP(t, 0, 256);
  uint32_t top = gfx_lerp888(item_color(h->item[a], 0), item_color(h->item[b], 0), t);
  uint32_t bottom = gfx_lerp888(item_color(h->item[a], 1), item_color(h->item[b], 1), t);
  if (live_active()) { /* a moving background (Backspace), Gabriel's port of NumVisuals' */
    live_strip();
  } else {
    gfx_vgrad(0, 0, SCREEN_W, SCREEN_H, top, bottom);
    /* a faint dot grid gives the background some texture */
    for (int y = (gfx_y0 + 15) / 16 * 16 + 8 - 16; y < gfx_y1; y += 16) {
      if (y < gfx_y0) continue;
      for (int x = 8; x < SCREEN_W; x += 16) gfx_fill_alpha(x, y, 2, 1, 0xFFFF, 22);
    }
  }

  float z = ui_ease_in_out(h->zoom);
  int ui_alpha = (int)(256 * (1 - z));
  /* header */
  if (gfx_y0 < 26 && ui_alpha > 0) {
    gfx_icon(&np_icon_logo, 12, 6, 0xFFFF, ui_alpha);
    gfx_text(&np_font_body, 40, 18, "NumPlay", 0xFFFF, ui_alpha);
    /* where we are in the carousel; with many cards the dots get closer */
    int pitch = NP_MIN(10, 190 / (h->n + 1));
    int dx = SCREEN_W - 10 - (h->n + 1) * pitch;
    for (int i = 0; i < h->n; i++) {
      float near = 1 - NP_MIN(absf(i - h->pos), 1.f);
      int w = pitch - 4 + (int)(pitch * near);
      gfx_rrect(dx, 11, w, 6, NP_MIN(3, w / 2), 0xFFFF, (int)((90 + 166 * near) * ui_alpha / 256));
      dx += w + 4;
    }
  }
  /* cards, far ones first */
  int lo = NP_MAX((int)h->pos - 2, 0), hi = NP_MIN((int)h->pos + 2, h->n - 1);
  for (int pass = 3; pass >= 0; pass--)
    for (int k = lo; k <= hi; k++) {
      float d = k - h->pos;
      int ring = absf(d) < 0.5f ? 0 : absf(d) < 1.5f ? 1 : absf(d) < 2.5f ? 2 : 3;
      if (ring == pass && (k == h->sel || z < 1)) draw_card(h, k, d);
    }
  if (ui_alpha <= 0) return;
  /* screenshot progress under the card */
  int front = (int)(h->pos + 0.5f);
  front = NP_CLAMP(front, 0, h->n - 1);
  float away = absf(h->pos - front);
  int text_alpha = (int)(ui_alpha * NP_CLAMP(1 - away * 2.2f, 0.f, 1.f));
  int game = h->item[front];
  if (gfx_y1 > 180 && text_alpha > 0) {
    if (game >= 0 && np_games[game].nshots > 1) {
      int n = np_games[game].nshots, seg = 22, gap = 5;
      int x0 = CARD_CX - (n * seg + (n - 1) * gap) / 2;
      float progress = front == h->sel ? (h->slide > 0 ? 1.f : NP_MIN(h->shot_time / (float)SHOT_MS, 1.f)) : 0;
      for (int i = 0; i < n; i++) {
        int x = x0 + i * (seg + gap);
        gfx_rrect(x, 185, seg, 4, 2, 0xFFFF, text_alpha * 70 / 256);
        int fill = i < h->shot ? seg : i == h->shot ? (int)(seg * progress) : 0;
        if (fill >= 4) gfx_rrect(x, 185, fill, 4, 2, 0xFFFF, text_alpha * 230 / 256);
      }
    }
    /* who made the game, when it isn't ours: under the card */
    if (game >= 0 && np_games[game].credit && np_games[game].nshots <= 1)
      gfx_text_center(&np_font_small, CARD_CX, CREDIT_Y, np_games[game].credit, 0xFFFF, text_alpha * 150 / 256);
    gfx_text_center(&np_font_title, CARD_CX, TITLE_Y, item_title(game), 0xFFFF, text_alpha);
    gfx_text_center(&np_font_body, CARD_CX, 231, item_tagline(game), 0xFFFF, text_alpha * 190 / 256);
  }
}

/* Classics: the grid of their icons, under it the one picked as under a card */
static void grid_scene(void *ctx) {
  home_t *h = ctx;
  int t = (int)(256 * ui_ease_in_out(h->gfade)), game = cls[h->gsel], b = (int)(256 * ui_ease_out(h->gbg));
  if (live_active()) {
    live_strip();
  } else { /* the card's colours at first, then the game's */
    uint32_t top = gfx_lerp888(h->from_top, item_color(game, 0), b), bottom = gfx_lerp888(h->from_bottom, item_color(game, 1), b);
    gfx_vgrad(0, 0, SCREEN_W, SCREEN_H, gfx_lerp888(CLASSICS_TOP, top, t), gfx_lerp888(CLASSICS_BOTTOM, bottom, t));
    for (int y = (gfx_y0 + 15) / 16 * 16 + 8 - 16; y < gfx_y1; y += 16) {
      if (y < gfx_y0) continue;
      for (int x = 8; x < SCREEN_W; x += 16) gfx_fill_alpha(x, y, 2, 1, 0xFFFF, 22 * t / 256);
    }
  }
  if (gfx_y0 < 26) {
    gfx_icon(&np_icon_logo, 12, 6, 0xFFFF, t);
    gfx_text(&np_font_body, 40, 18, T("Classics"), 0xFFFF, t);
  }
  draw_icons(h->gtop, 0, 0, SCREEN_W, SCREEN_H, 60 * t / 256, h->gsel);
  if (t > 0) gfx_rrect_outline((int)h->rx - 4, (int)h->ry - 4, ICON_S + 8, ICON_S + 8, ICON_S / 4 + 4, 2, 0xFFFF, t);
  if (gfx_y1 > 180) {
    if (np_games[game].credit)
      gfx_text_center(&np_font_small, CARD_CX, CREDIT_Y, np_games[game].credit, 0xFFFF, t * 150 / 256);
    gfx_text_center(&np_font_title, CARD_CX, TITLE_Y, item_title(game), 0xFFFF, t);
    gfx_text_center(&np_font_body, CARD_CX, 231, item_tagline(game), 0xFFFF, t * 190 / 256);
  }
  if (h->gzoom > 0) { /* launching: its tile grows to the whole screen, its icon twice as big */
    float e = ui_ease_in_out(h->gzoom);
    int gx, gy;
    grid_at(h->gsel, h->gtop, &gx, &gy);
    int x = (int)(gx * (1 - e)), y = (int)(gy * (1 - e)), w = (int)(ICON_S + (SCREEN_W - ICON_S) * e),
        hh = (int)(ICON_S + (SCREEN_H - ICON_S) * e), s = (int)(ICON_S * (1 + e));
    gfx_rrect(x, y, w, hh, (int)(ICON_S / 4 * (1 - e)), gfx_rgb(gfx_lerp888(item_color(game, 0), item_color(game, 1), 160)), 256);
    const uint8_t *px = ui_icon(game);
    const np_shot_t *sh = &np_games[game].shots[0];
    if (px) gfx_image(px, sh->palette, sh->ncolors, ICON_S, ICON_S, x + (w - s) / 2, y + (hh - s) / 2, s, s, s / 4, 0);
  }
}

/* ---- behaviour */
static int build_items(home_t *h) {
  h->n = ncls = 0;
  for (int i = 0; i < np_game_count && h->n < NP_MAX_GAMES; i++) {
    if (!np_game_installed(i)) continue;
    if (!np_games[i].classic) h->item[h->n++] = (int8_t)i;
    else if (cls[ncls++] = (int8_t)i, ncls == 1) h->item[h->n++] = CLASSICS; /* (in the first one's place) */
  }
  if (last_classic >= ncls) last_classic = 0;
#if !NP_BUNDLE /* (NumPlay on the other calculators has no settings) */
  h->item[h->n++] = -1;
#endif
  return h->n;
}

static bool bg_loaded;

/* Classics opens on classic k */
static void open_grid(home_t *h, int k) {
  h->grid = true, h->leaving = false;
  h->gsel = last_classic = k, h->gtop = grid_top(k), h->gzoom = 0, h->gbg = 1;
  int x, y;
  grid_at(k, h->gtop, &x, &y);
  h->rx = (float)x, h->ry = (float)y;
}
/* the background behind the grid now, for the next game's to come in over it */
static void grid_moved(home_t *h, int before) {
  int b = (int)(256 * ui_ease_out(h->gbg));
  h->from_top = gfx_lerp888(h->from_top, item_color(cls[before], 0), b);
  h->from_bottom = gfx_lerp888(h->from_bottom, item_color(cls[before], 1), b);
  h->gbg = 0, last_classic = h->gsel, h->gtop = grid_top(h->gsel);
}

int np_home(int *selected, bool returning) {
  if (!bg_loaded) { /* once per run: the background chosen last time (before ui_init, which makes its tables) */
    bg_loaded = true;
    int m;
    if (np_bg_load(&m)) live_set(m);
  }
  ui_init();
  home_t h = {0};
  build_items(&h);
  /* the game played last, or else the first game there is: never Settings,
   * unless it was just open or no game is left */
  h.sel = 0;
  int classic = -1; /* (a classic: in Classics) */
  for (int k = 0; k < ncls; k++)
    if (cls[k] == *selected) classic = k;
  for (int k = 0; k < h.n; k++)
    if (h.item[k] == *selected || (classic >= 0 && h.item[k] == CLASSICS)) h.sel = k;
  if (*selected == -1) h.sel = h.n - 1;
  if (h.n == 1) h.sel = 0;
  h.pos = h.sel;
  if (!opened) {
    h.pos = h.sel + 1.2f;
    opened = true;
  }
  bool unzooming = returning && h.item[h.sel] == *selected && *selected >= 0;
  if (unzooming) h.zoom = 1;
  bool launching = false;
  if (returning && classic >= 0) { /* back in Classics, the game going back into its icon */
    open_grid(&h, classic);
    h.zoom = h.gfade = h.gzoom = 1;
    h.pos = h.sel;
  }
  ui_keys_t keys = {np_keys(), 0, 0};  /* ignore keys still held from before */
  uint32_t last = np_millis();
  bool dirty = true, bar_dirty = false;
  int result = -3;
  for (;;) {
    uint32_t now = np_millis();
    float dt = NP_MIN((now - last) / 1000.f, 0.05f);
    uint32_t elapsed = now - last;
    last = now;
    uint32_t pressed = ui_poll(&keys);
    if (h.grid) { /* Classics: arrows pick, OK plays, Back goes back to the cards */
      int before = h.gsel, n = ncls;
      if (!h.leaving && !launching && h.gzoom == 0) {
        if (pressed & K_LEFT) h.gsel = NP_MAX(h.gsel - 1, 0);
        if (pressed & K_RIGHT) h.gsel = NP_MIN(h.gsel + 1, n - 1);
        if ((pressed & K_UP) && h.gsel >= 3) h.gsel -= 3;
        if ((pressed & K_DOWN) && h.gsel / 3 < (n - 1) / 3) h.gsel = NP_MIN(h.gsel + 3, n - 1);
        if ((pressed & K_OK) && !np_game_ram_missing(cls[h.gsel])) launching = true;
        if (pressed & K_BACK) h.leaving = true;
        if (pressed & K_HOME) return -2;
        if (pressed & K_BACKSPACE) {
          live_next();
          np_bg_save(live_mode());
          if (!live_ready()) ui_init();
        }
        if (pressed) dirty = true;
      }
      if (h.gsel != before) grid_moved(&h, before);
      float fade = h.leaving ? NP_MAX(h.gfade - dt / 0.16f, 0.f) : NP_MIN(h.gfade + dt / 0.2f, 1.f);
      float zoom = launching ? NP_MIN(h.gzoom + dt / 0.24f, 1.f) : NP_MAX(h.gzoom - dt / 0.26f, 0.f);
      int x, y;
      grid_at(h.gsel, h.gtop, &x, &y);
      float rx = ui_approach(h.rx, (float)x, dt, 0.05f), ry = ui_approach(h.ry, (float)y, dt, 0.05f);
      float bg = NP_MIN(h.gbg + dt / 0.22f, 1.f);
      if (fade != h.gfade || zoom != h.gzoom || rx != h.rx || ry != h.ry || bg != h.gbg || live_active()) dirty = true;
      h.gfade = fade, h.gzoom = zoom, h.rx = rx, h.ry = ry, h.gbg = bg;
      if (launching && zoom >= 1) {
        ui_frame(grid_scene, &h);
        return *selected = cls[h.gsel];
      }
      if (h.leaving && fade <= 0) { /* the Classics card again, coming back to its place */
        h.grid = false, unzooming = true, result = -3, h.zoom = 1;
        continue;
      }
      if (dirty) {
        live_frame(now);
        ui_frame(grid_scene, &h);
        dirty = false;
      } else {
        np_sleep(16);
      }
      continue;
    }
    if (result == -3) {
      int before = h.sel;
      if (pressed & K_LEFT) h.sel = NP_MAX(h.sel - 1, 0);
      if (pressed & K_RIGHT) h.sel = NP_MIN(h.sel + 1, h.n - 1);
      if (h.sel != before) {
        h.shot = 0;
        h.slide = 0;
        h.shot_time = 0;
        h.badge = 0;
      }
      if ((pressed & K_OK) && (h.item[h.sel] < 0 || !np_game_ram_missing(h.item[h.sel]))) result = h.item[h.sel];
      if (pressed & K_BACKSPACE) { /* the next background, then none */
        live_next();
        np_bg_save(live_mode());
        if (!live_ready()) ui_init(); /* Tunnel's and Fire's bigger tables */
        dirty = true;
      }
      if (pressed & (K_HOME | K_BACK)) return -2;
    }
    /* motion */
    float pos = ui_approach(h.pos, (float)h.sel, dt, 0.075f);
    bool moving = pos != h.pos;
    if (moving) dirty = true;
    h.pos = pos;
    int game = h.item[h.sel];
    bool settled = !moving;
    if (settled && game >= 0 && result == -3) {
      if (h.badge < 1) {
        h.badge = NP_MIN(h.badge + dt / 0.22f, 1.f);
        dirty = true;
      }
      if (np_games[game].nshots > 1) {
        if (h.slide > 0) {
          h.slide += elapsed / (float)SLIDE_MS;
          if (h.slide >= 1) {
            h.slide = 0;
            h.shot = (h.shot + 1) % np_games[game].nshots;
            h.shot_time = 0;
          }
          dirty = true;
        } else {
          uint32_t before = h.shot_time * 22 / SHOT_MS;
          h.shot_time += elapsed;
          if (h.shot_time >= SHOT_MS) h.slide = 0.0001f, dirty = true;
          if (h.shot_time * 22 / SHOT_MS != before) bar_dirty = true;  /* only the progress bar moves */
        }
      }
    }
    if (unzooming) {
      h.zoom = NP_MAX(h.zoom - dt / 0.26f, 0.f);
      unzooming = h.zoom > 0;
      dirty = true;
    }
    if (result != -3) {
      if (result == -1 || !settled) {
        if (result == -1) {
          *selected = -1;
          return -1;
        }
      } else {
        h.zoom = NP_MIN(h.zoom + dt / 0.24f, 1.f);
        dirty = true;
        if (h.zoom >= 1 && result == CLASSICS) { /* the card fills the screen: its grid comes in */
          open_grid(&h, last_classic);
          h.gfade = 0, h.from_top = CLASSICS_TOP, h.from_bottom = CLASSICS_BOTTOM, h.gbg = 0;
          result = -3;
          continue;
        }
        if (h.zoom >= 1) {
          ui_frame(scene, &h);
          *selected = result;
          return result;
        }
      }
    }
    if (live_active()) dirty = true; /* the background moves: every frame */
    if (dirty) {
      live_frame(now);
      ui_frame(scene, &h);
      dirty = bar_dirty = false;
    } else if (bar_dirty) {
      gfx_render(scene, &h, 176, 192);  /* the strip holding the progress bar */
      bar_dirty = false;
    } else {
      np_sleep(16);
    }
  }
}
