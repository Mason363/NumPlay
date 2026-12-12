#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("Os")   /* screens over the game: smaller over faster */
#endif
/* The screens and the way between them (app.h): how to play, the title, the run, pause, the results, the store,
 * the objectives. */
#include <string.h>
#include "app.h"
#include "draw.h"
#include "game.h"
#include "plat.h"
#include "save.h"
#include "scene.h"

enum { S_HELP, S_TITLE, S_RUN, S_PAUSE, S_QUIT, S_RESULTS, S_STORE, S_OBJECTIVES };
bool app_running = true;
static int state, help_back;    /* the screen; where How to play goes back to */
bool app_in_run(void) { return state == S_RUN; }
static int sel, top;            /* the button or line in focus, the first line shown */
static float state_t;
static bool new_best;
static bool quit_new;            /* the question is for a new run (New Game), not the results (Main Menu) */
static int awarded[4], nawarded, awarded_all;
static char note[NP_TEXT_EXTRA ? 64 : 40];
static float note_t;

#define GOLD 0xFFE7A0
#define INK 0x2E1C0C
#define DIM 0xC9B48A

static void fmt(char *out, uint32_t v) {
  char t[16];
  int n = 0;
  do {
    if (n % 4 == 3) t[n++] = THOUSANDS;
    t[n++] = (char)('0' + v % 10), v /= 10;
  } while (v);
  for (int i = 0; i < n; i++) out[i] = t[n - 1 - i];
  out[n] = 0;
}

static void cat(char *out, const char *a) {
  while (*out) out++;
  while (*a) *out++ = *a++;
  *out = 0;
}

static void go(int s) {
  state = s, state_t = 0, sel = 0, top = 0;
}

static void title_world(void) {
  game_new_run();
  scene_reset();
}

void app_init(void) {
  save_load();
  scene_init();
  title_world();
  if (!pg.help) {
    go(S_HELP);
    help_back = S_TITLE;
  } else
    go(S_TITLE);
}

static void start_run(void) {
  game_new_run();
  scene_reset();
  go(S_RUN);
}

/* the run is over (or quit): its coins kept, the best, the objectives */
static void end_run(void) {
  pg.coins += run.coins;
  new_best = run.score > pg.best;
  if (new_best) pg.best = run.score;
  if ((uint32_t)run.dist > pg.best_dist) pg.best_dist = (uint32_t)run.dist;
  pg.runs++;
  pg.life_coins += run.coins;
  pg.life_dist += (uint32_t)run.dist;
  nawarded = game_award(awarded, 4);
  awarded_all = nawarded;
  save_write();
}

static void say(const char *s) {
  strcpy(note, s);
  note_t = 2;
}

/* the store's lines: the five upgrades, then the three things to use */
#define NSTORE (UP_COUNT + USE_COUNT)
static const char *const store_name[NSTORE] = {T("Coin magnet"), T("Invisibility"), T("Coin bonus"), T("Coin value"),
                                               T("Boost"), T("Wings"), T("Head start"), T("Mega head start")};
static const char *const store_what[NSTORE] = {
  T("Pulls in the coins near you"), T("Run through anything"), T("Coins all at once"), T("Red and blue coins sooner"),
  T("A burst of speed"), T("OK in a run: saved once in 30 s"), T("1 at the start: run to 950 m"),
  T("3 at the start: run to 2,350 m")};

static uint32_t store_price(int i) { return i < UP_COUNT ? game_up_price(i) : game_use_price(i - UP_COUNT); }

static void store_buy(void) {
  uint32_t p = store_price(sel);
  if (!p) {
    say(T("All done"));
    return;
  }
  if (pg.coins < p) {
    say(T("Not enough coins"));
    return;
  }
  pg.coins -= p;
  if (sel < UP_COUNT) pg.up[sel]++;
  else if (pg.use[sel - UP_COUNT] < 999) pg.use[sel - UP_COUNT]++;
  /* (the upgrade objectives are met as soon as they are bought) */
  int got[2];
  game_award(got, 2);
  save_write();
  say(T("Bought"));
}

static void board_step(void);

void app_step(uint32_t keys, uint32_t pressed) {
  state_t += 1.0f / 60;
  scene_tick();
  if (note_t > 0) note_t -= 1.0f / 60;
  if (pressed & K_HOME) {
    if (state == S_RUN || state == S_PAUSE || state == S_QUIT) end_run();   /* (the results not shown yet) */
    else
      save_write();
    app_running = false;
    return;
  }
  uint32_t left = K_LEFT | K_LEAN_L, right = K_RIGHT | K_LEAN_R;
  switch (state) {
  case S_HELP:
    if (pressed & (K_OK | K_BACK)) {
      if (!pg.help) pg.help = 1, save_write();
      go(help_back);
      if (help_back == S_PAUSE) sel = 1;
    }
    break;
  case S_TITLE:
    if (pressed & K_UP) sel = (sel + 3) % 4;
    if (pressed & K_DOWN) sel = (sel + 1) % 4;
    if (pressed & K_OK) {
      if (sel == 0) start_run();
      else if (sel == 1) go(S_STORE);
      else if (sel == 2) go(S_OBJECTIVES);
      else help_back = S_TITLE, go(S_HELP), sel = 3;
    }
    break;
  case S_RUN: {
    if (pressed & K_BACK) {
      go(S_PAUSE);
      break;
    }
    uint32_t in = 0;
    bool shift = keys & K_SHIFT;
    if (!shift) {
      if (pressed & K_LEFT) in |= IN_LEFT;
      if (pressed & K_RIGHT) in |= IN_RIGHT;
    }
    if ((keys & K_LEAN_L) || (shift && (keys & K_LEFT))) in |= IN_LEAN_L;
    else if ((keys & K_LEAN_R) || (shift && (keys & K_RIGHT))) in |= IN_LEAN_R;
    if (pressed & K_UP) in |= IN_JUMP;
    if (pressed & K_DOWN) in |= IN_SLIDE;
    if (pressed & K_OK) in |= IN_WINGS;
    if (pressed & K_ONE) in |= IN_HEADSTART;
    if (pressed & K_THREE) in |= IN_MEGA;
    uint16_t before = (uint16_t)(pg.use[0] + pg.use[1] + pg.use[2]);
    game_step(in);
    scene_follow();
    board_step();
    if (pg.use[0] + pg.use[1] + pg.use[2] != before) save_write();
    if (game_over()) {
      end_run();
      go(S_RESULTS);
    }
    break;
  }
  case S_PAUSE:
    if (pressed & K_UP) sel = (sel + 2) % 3;
    if (pressed & K_DOWN) sel = (sel + 1) % 3;
    if (pressed & K_BACK) go(S_RUN);
    else if (pressed & K_OK) {
      if (sel == 0) go(S_RUN);
      else quit_new = sel == 1, go(S_QUIT);
    }
    break;
  case S_QUIT: {
    int back = quit_new ? 1 : 2;
    if (pressed & (left | right)) sel ^= 1;
    if (pressed & K_BACK) go(S_PAUSE), sel = back;
    else if (pressed & K_OK) {
      if (sel == 1) {
        end_run();
        if (quit_new) start_run();
        else go(S_RESULTS);
      } else
        go(S_PAUSE), sel = back;
    }
    break;
  }
  case S_RESULTS:
    if (state_t < 0.5f) break;
    if (pressed & K_OK) start_run();
    else if (pressed & K_BACK) title_world(), go(S_TITLE);
    break;
  case S_STORE:
    if (pressed & K_UP) sel = (sel + NSTORE - 1) % NSTORE;
    if (pressed & K_DOWN) sel = (sel + 1) % NSTORE;
    if (pressed & K_OK) store_buy();
    if (pressed & K_BACK) go(S_TITLE), sel = 1;
    break;
  case S_OBJECTIVES:
    if (pressed & K_UP) top = top > 0 ? top - 1 : 0;
    if (pressed & K_DOWN) top = top < NOBJ - 8 ? top + 1 : NOBJ - 8;
    if (pressed & (K_BACK | K_OK)) go(S_TITLE), sel = 2;
    break;
  }
}

/* ---------------------------------------------------------------- drawing */
static void label(const Font *f, int x, int y, const char *s, uint32_t c, int align) {
  d_label(f, x, y, s, C(c), C(INK), 1, align);   /* (a pixel's outline: the big font's thicker one is never drawn) */
}

/* the key line at the bottom: plain words */
static void keys_line(const char *s) {
  d_fill_a(0, 222, SCREEN_W, 18, C(0x1A1008), 190);
  d_text(&font_small, (SCREEN_W - d_text_width(&font_small, s)) / 2, 235, s, C(0xF2E2BC), 255);
}

#if NP_TEXT_EXTRA
/* In another language, the game's pictures with English words in them are its lettering instead: a heading's word
 * in gold between the picture's wings, a button's on parchment where its banner is, the title's choices in gold as
 * How to play is, and the idol without its words (they are drawn over and under it). */
static const struct {
  uint8_t pic, wing_l, wing_r, mid, centre;   /* the wings: columns 0 to wing_l and wing_r on, their middle row */
} headings[4] = {{HP_H_PAUSED, 31, 114, 17, 1}, {HP_H_SCORE, 32, 100, 16, 1}, {HP_H_STORE, 33, 102, 13, 0},
                 {HP_H_OBJECTIVES, 20, 125, 13, 0}};

static const char *pic_word(int pic) {
  switch (pic) {
  case HP_M_STORE: case HP_H_STORE: return T("Store");
  case HP_M_OBJECTIVES: case HP_H_OBJECTIVES: return T("Objectives");
  case HP_H_PAUSED: return T("Paused");
  case HP_H_SCORE: return T("Score");
  case HP_B_RESUME: return T("Resume");
  case HP_B_NEW_GAME: return T("New Game");
  case HP_B_MAIN_MENU: return T("Main Menu");
  default: return T("Run Again");
  }
}

static uint32_t darker(uint32_t rgb, int a) {
  return ((rgb >> 16 & 255) * a / 255) << 16 | ((rgb >> 8 & 255) * a / 255) << 8 | (rgb & 255) * a / 255;
}

static void word_pic(int pic, int x, int y, int a) {
  const HudPic *p = &hud_pics[pic];
  if (pic == HP_PLAY_IDOL) {
    d_pic_part(pic, x, y, 16, 20, 50, 51, a);   /* (the idol alone) */
    const char *t = T("Take the idol\nif you dare!");
    int lines = 1, cx = x + p->w / 2;
    for (const char *c = t; *c; c++) lines += *c == '\n';
    for (int base = y + 18 - (lines - 1) * 10; *t; base += 10) {
      char line[48];
      int n = 0;
      while (t[n] && t[n] != '\n' && n < (int)sizeof line - 1) line[n] = t[n], n++;
      line[n] = 0;
      label(&font_small, cx, base, line, 0xF07A34, 0);
      t += n;
      if (*t == '\n') t++;
    }
    d_gold(&hud_gold, cx, y + 49, T("Play!"), 0, a);
    return;
  }
  const char *w = pic_word(pic);
  if (pic == HP_M_STORE || pic == HP_M_OBJECTIVES) {
    d_gold(&hud_gold, x, y + p->h / 2 - 12, w, -1, a);
    return;
  }
  for (int i = 0; i < 4; i++)
    if (headings[i].pic == pic) {
      int l = headings[i].wing_l, r = headings[i].wing_r, tw = d_gold_width(&hud_gold, w);
      if (headings[i].centre) x += (p->w - (l + 12 + tw + p->w - r)) / 2;
      d_pic_part(pic, x, y, 0, 0, l, p->h, a);
      d_gold(&hud_gold, x + l + 6, y + headings[i].mid - 13, w, -1, a);
      d_pic_part(pic, x + l + 12 + tw - r, y, r, 0, p->w, p->h, a);
      return;
    }
  int pw = p->w - 6 < SCREEN_W - 3 - (x + 3) ? p->w - 6 : SCREEN_W - 3 - (x + 3);   /* (on the screen) */
  d_panel(x + 3, y + 3, pw, p->h - 11, 6, 2, darker(0x6A4A1E, a), darker(0xF0DDAE, a), darker(0xD6BB84, a));
  d_white(x + 3 + pw / 2, y + 3 + (p->h - 11 - hud_white.line) / 2 + 1, w, -1, C(darker(0x3A220C, a)), 0);
}
#else
#define word_pic(pic, x, y, a) d_pic(pic, x, y, a, 0, 0)
#endif

/* the run's screen, the game's: the totem on the left with its coin meter (full at 100 coins) and an emblem for
 * each bonus level, vines along the top, the score and the run's coins on their plates at the top right, the idol
 * at the bottom right; a board drops with the distance at 250, 500, 750 and 1000 m, then each 500 m */
#define TX (-2)
#define TY (-12)
static int board_dist;
static float board_t = -1;

static void board_step(void) {   /* (a 60th of a second of the run) */
  int d = (int)run.dist;
  if (d < board_dist) board_dist = 0;
  int next = board_dist < 1000 ? board_dist + 250 : board_dist + 500;
  if (d >= next) board_dist = next, board_t = 0;
  else if (board_t >= 0 && (board_t += 1.0f / 60) >= 2.5f) board_t = -1;
}

static void board(void) {
  if (board_t < 0) return;
  float t = board_t, down = t < 0.25f ? t * 4 : t < 2.25f ? 1 : (2.5f - t) * 4;
  const HudPic *bp = &hud_pics[HP_BOARD];
  int y = -bp->h + (int)(down * (bp->h - 34));
  d_pic(HP_BOARD, (SCREEN_W - bp->w) / 2, y, 255, 0, 0);
  char b[16];
  fmt(b, (uint32_t)board_dist);
  cat(b, "m");
  d_gold(&hud_gold, SCREEN_W / 2, y + bp->h - 31, b, 0, 255);
}

static void hud(void) {
  char b[40];
  /* the totem */
  d_pic(HP_JUNGLE_A, 34, -4, 255, 0, 0);
  d_pic(HP_JUNGLE_C, 214, 40, 255, 0, 0);
  d_pic(HP_TOTEM, TX, TY, 255, 0, 0);
  const HudPic *bar = &hud_pics[HP_TOTEM_BAR];
  int full = (int)(run.bonus_coins * (uint32_t)bar->h / 100);
  d_pic(HP_TOTEM_BAR, TX + 3, TY + 64, 255, 0, bar->h - full);
  d_pic(HP_TOTEM_CAP, TX - 1, TY + 58, 255, 0, 0);
  static const int8_t em[4][2] = {{1, 15}, {17, 13}, {16, 29}, {11, 25}};
  for (int i = 0; i < 4; i++)
    if ((int)run.bonus_level > i) d_pic(HP_EMBLEM1 + i, TX + 20 + em[i][0], TY + em[i][1], 255, 0, 0);
  /* the score and the coins */
  d_pic(HP_SCORE_PLATE, 172, 6, 255, 0, 0);
  d_pic(HP_COINS_PLATE, 178, 34, 255, 0, 0);
  d_pic(HP_SCOREBOARD, 279, -3, 255, 0, 0);
  fmt(b, run.score);
  d_gold(&hud_gold, 276, 8, b, 1, 255);
  d_pic(HP_COIN, 188, 37, 255, 0, 0);
  fmt(b, run.coins);
  d_gold(&hud_gold_small, 276, 38, b, 1, 255);
  if (pl.wings > 0) {
    d_pic(HP_WINGS_PLATE, 226, 58, 255, 0, 0);
    fmt(b, (uint32_t)pl.wings + 1);
    d_gold(&hud_gold_small, 274, 60, b, 1, 255);
  }
  /* the idol */
  d_pic(HP_IDOL, SCREEN_W - hud_pics[HP_IDOL].w - 2, SCREEN_H - hud_pics[HP_IDOL].h, 255, 0, 0);
  d_pic(HP_PAUSE, SCREEN_W - hud_pics[HP_IDOL].w / 2 - 2 - hud_pics[HP_PAUSE].w / 2, SCREEN_H - 20, 255, 0, 0);
  /* the totem's bonus, flying to the score */
  if (run.totem_t > 0) {
    float u = 1 - run.totem_t;
    int pic = HP_BONUS100 + run.totem_pic - 1;
    const HudPic *bp = &hud_pics[pic];
    int x = (int)(30 + u * 180) - bp->w / 2, y = 40 - bp->h / 2;
    d_pic(pic, x, y, (int)(192 * (1 - u)), 0, 0);
  }
  board();
  const char *hint = NULL;
  static char hb[NP_TEXT_EXTRA ? 64 : 48];
  int hs = game_headstart_ok();
  if (hs) {
    /* the game's head start buttons, with their keys */
    int x = hs == 3 ? 52 : 114;
    if (hs & 1) {
      d_pic(HP_HEADSTART, x, 190, 255, 0, 0);
      d_gold(&hud_gold, x - 4, 194, "1", 1, 255);
      x += 124;
    }
    if (hs & 2) {
      d_pic(HP_HEADSTART_MEGA, x, 190, 255, 0, 0);
      d_gold(&hud_gold, x - 4, 194, "3", 1, 255);
    }
    return;
  }
  if (state_t < 4.5f && pg.runs < 5) hint = T("Left Right turn  -  Up jump  -  Down slide  -  4 6 lean");
  else if (game_wings_ok() && state_t < 9) {
    strcpy(hb, T("OK wings ("));
    fmt(hb + strlen(hb), pg.use[USE_WINGS]);
    cat(hb, ")");
    hint = hb;
  }
  if (hint) keys_line(hint);
}

/* a parchment box, the game's colours, with dark lettering */
static void parchment(int x, int y, int w, int h) {
  d_panel(x, y, w, h, 6, 3, 0x6A4A1E, 0xE6CF96, 0xC9A866);
}

static void help_overlay(void) {
  d_dim(150);
  parchment(14, 8, 292, 212);
  d_gold(&hud_gold, 160, 12, T("How to play"), 0, 255);
  static const char *const lines[] = {
    T("Run from the temple: they are right behind you."),
    T("Left / Right   turn at a corner"),
    T("Up   jump roots, trees, fire and gaps"),
    T("Down   slide under branches"),
    T("4 / 6 (or shift + arrows)   lean for coins"),
    T("     and along narrow paths"),
    T("OK   wings: saved once (buy them in the store)"),
    T("Trip once and they catch up; trip again soon"),
    T("and they get you. Each 100 coins: a bonus."),
    T("Back pauses. Home saves and quits.")};
  for (int i = 0; i < 10; i++) d_text(&font_small, 26, 52 + i * 16, lines[i], C(i == 0 ? 0x8A1A08 : 0x2A1404), 255);
  keys_line(T("OK continue"));
}

/* the game's menus: its art, the one in focus bright and pointed at, the others dimmer */
#define DIMMED 170
static void pointer(int x, int y) {   /* a golden arrow at the left of what is in focus, its tip at (x, y) */
  float xy[6] = {(float)x, (float)y, (float)x - 9, (float)y - 6, (float)x - 9, (float)y + 6};
  d_poly(xy, 3, C(0x3A2208), 255);
  float in[6] = {(float)x - 2, (float)y, (float)x - 8, (float)y - 4, (float)x - 8, (float)y + 4};
  d_poly(in, 3, C(0xFFD040), 255);
}

static void coins_corner(uint32_t coins) {
  char b[16];
  fmt(b, coins);
  int w = d_gold_width(&hud_gold_small, b);
  d_rrect(SCREEN_W - 14 - w - hud_pics[HP_COIN].w, 2, w + hud_pics[HP_COIN].w + 12, 21, 6, C(0x1A1008), 170);
  d_pic(HP_COIN, SCREEN_W - 8 - w - hud_pics[HP_COIN].w - 3, 5, 255, 0, 0);
  d_gold(&hud_gold_small, SCREEN_W - 6, 6, b, 1, 255);
}

static void title_overlay(void) {
#if NP_TEXT_EXTRA
  int rw = 92 + d_gold_width(&hud_gold, T("How to play")) + 8 - 4;   /* (wider for a longer word) */
  d_rrect(4, 92, rw > 206 ? rw : 206, 84, 10, C(0x1A1008), 120);
#else
  d_rrect(4, 92, 206, 84, 10, C(0x1A1008), 120);
#endif
  d_pic(HP_LOGO, 2, 0, 255, 0, 0);
  word_pic(HP_PLAY_IDOL, 14, 94, sel == 0 ? 255 : DIMMED);
  static const int pic[2] = {HP_M_STORE, HP_M_OBJECTIVES};
  for (int i = 0; i < 2; i++) word_pic(pic[i], 92, 102 + i * 26, sel == i + 1 ? 255 : DIMMED);
  d_gold(&hud_gold, 92, 152, T("How to play"), -1, sel == 3 ? 255 : DIMMED);
  static const uint8_t py[4] = {0, 113, 138, 162};
  if (sel) pointer(88, py[sel]);
  else pointer(12, 130);
  char b[48];
  strcpy(b, T("Best "));
  fmt(b + strlen(b), pg.best);
  d_rrect(8, 178, d_gold_width(&hud_gold, b) + 12, 26, 7, C(0x1A1008), 150);
  d_gold(&hud_gold, 14, 180, b, -1, 255);
  coins_corner(pg.coins);
  keys_line(T("Up Down choose  -  OK select  -  Home quit"));
}

static void scroll_buttons(const int *pics, int n, int y0, int step) {
  for (int i = 0; i < n; i++) {
    const HudPic *p = &hud_pics[pics[i]];
    int x = (SCREEN_W - p->w) / 2, y = y0 + i * step;
    word_pic(pics[i], x, y, sel == i ? 255 : DIMMED);
    if (sel == i) pointer(x - 2, y + p->h / 2);
  }
}

static void pause_overlay(void) {
  d_dim(140);
  word_pic(HP_H_PAUSED, (SCREEN_W - hud_pics[HP_H_PAUSED].w) / 2, 30, 255);
  static const int pics[3] = {HP_B_RESUME, HP_B_NEW_GAME, HP_B_MAIN_MENU};
  scroll_buttons(pics, 3, 74, 44);
  keys_line(T("Up Down choose  -  OK select  -  Back resume"));
}

/* the game's alert (its AlertView): the dark over everything, its plate, the title and the question in its lettering
 * (cream, then sand), No and Yes on its buttons (in its yellow); the one in focus pointed at, the other dimmer */
static void alert(const char *title, const char *text, int focus) {
  d_dim(128);
  const HudPic *bg = &hud_pics[HP_ALERT_BG], *bt = &hud_pics[HP_ALERT_BUTTON];
  int x = (SCREEN_W - bg->w) / 2, y = (SCREEN_H - bg->h) / 2 - 8, cx = SCREEN_W / 2;
  d_pic(HP_ALERT_BG, x, y, 255, 0, 0);
  d_white(cx, y + 6, title, -1, C(0xF7F2DE), 0);
  /* (the question in lines that fit the plate) */
  int ty = y + 36, max = bg->w - 28;
  for (const char *t = text; *t;) {
    int n = 0, cut = 0;
#if NP_TEXT_EXTRA
    /* (a line ends at a space or after a Chinese letter, not before a closing mark) */
    while (t[n]) {
      const char *q = t + n;
      uint32_t c = np_utf8(&q);
      int m = (int)(q - t);
      if (d_white_width(t, m) > max) break;
      n = m;
      uint32_t next = np_utf8(&q);
      if (!next || next == ' ' || (c >= 0x2E80 && !(next >= 0x3000 && next <= 0x303F) && !(next >= 0xFF00 && next <= 0xFFEF)))
        cut = n;
    }
#else
    while (t[n] && d_white_width(t, n + 1) <= max) {
      n++;
      if (t[n] == ' ' || !t[n]) cut = n;
    }
#endif
    if (!cut) cut = n ? n : 1;
    d_white(cx, ty, t, cut, C(0xDFD3A4), 0);
    t += cut;
    while (*t == ' ') t++;
    ty += hud_white.line + 2;
  }
  static const char *const label[2] = {T("No"), T("Yes")};
  for (int i = 0; i < 2; i++) {
    int bx = cx - 6 - bt->w + i * (bt->w + 12), by = y + bg->h - bt->h - 10;
    d_pic(HP_ALERT_BUTTON, bx, by, 255, 0, 0);
    d_white(bx + bt->w / 2, by + (bt->h - hud_white.line) / 2 + 1, label[i], -1, C(focus == i ? 0xF6D600 : 0xB4A060), 0);
    if (focus == i) pointer(bx - 2, by + bt->h / 2);
  }
}

static void quit_overlay(void) {
  if (quit_new) alert(T("New Game"), T("Are you sure you want to start a new game?"), sel);
  else alert(T("Exit Game"), T("Are you sure you want to exit?"), sel);
  keys_line(T("Left Right choose  -  OK select"));
}

/* where t's first line ends to fit in room: all of it if it fits, else at a space (or before a Chinese letter) */
static int line_cut(char *t, int room) {
  int n = (int)strlen(t), cut = n;
  if (d_text_width(&font_small, t) <= room) return n;
  for (int i = 1; i < n; i++) {
    bool at = t[i] == ' ' && !(t[i - 1] >= '0' && t[i - 1] <= '9' && t[i + 1] >= '0' && t[i + 1] <= '9');   /* (25 000) */
#if NP_TEXT_EXTRA
    if ((uint8_t)t[i] >= 0xE0) {   /* (not before a closing mark) */
      const char *q = t + i;
      uint32_t c = np_utf8(&q);
      at = c >= 0x2E80 && c != 0x3001 && c != 0x3002 && c != 0xFF0C && c != 0xFF09 && c != 0xFF01 && c != 0xFF1F &&
           c != 0xFF1A && c != 0xFF1B;
    }
#endif
    if (!at) continue;
    char k = t[i];
    t[i] = 0;
    int w = d_text_width(&font_small, t);
    t[i] = k;
    if (w > room) break;
    cut = i;
  }
  return cut;
}

static void results_overlay(void) {
  d_dim(110);
  const HudPic *pp = &hud_pics[HP_PARCHMENT];
  int px = 8, py = 4;
  d_pic(HP_PARCHMENT, px, py, 255, 0, 0);
  int cx = px + pp->w / 2;
  word_pic(HP_H_SCORE, cx - hud_pics[HP_H_SCORE].w / 2, py + 8, 255);
  char b[48];
  fmt(b, run.score);
  d_gold(&hud_gold, cx, py + 38, b, 0, 255);
  if (new_best) {
    const char *nb = T("New best!");
    d_text(&font_small, cx - d_text_width(&font_small, nb) / 2, py + 74, nb, C(0x8A1A08), 255);
  }
  struct {
    const char *k;
    uint32_t v;
  } rows[4] = {{T("Coins"), run.coins}, {T("Distance"), (uint32_t)run.dist}, {T("Best"), pg.best}, {T("Multiplier"), pg.multiplier}};
  for (int i = 0; i < 4; i++) {
    int y = py + 94 + i * 16;
    d_text(&font_small, px + 34, y, rows[i].k, C(0x3A2208), 255);
    fmt(b, rows[i].v);
    if (i == 1) cat(b, " m");
    if (i == 3) cat(b, "x");
    d_text(&font_small, px + pp->w - 34 - d_text_width(&font_small, b), y, b, C(0x2A1404), 255);
  }
  if (nawarded) {
    /* (an objective too long for the parchment in two lines, the lines closer then) */
    char t[2][80];
    int cut[2], n = nawarded < 2 ? nawarded : 2, two = 0;
    for (int i = 0; i < n; i++) {
      strcpy(t[i], game_obj_text(awarded[i]));
      cut[i] = line_cut(t[i], pp->w - 80);   /* (to the parchment's frame: its picture has a 20-pixel margin) */
      two |= t[i][cut[i]] != 0;
    }
    int y = py + (two ? 156 : 166), step = two ? 14 : 17;
    d_text(&font_small, px + 34, y, T("Objectives done"), C(0x8A1A08), 255);
    for (int i = 0; i < n; i++) {
      y += step;
      d_pic(HP_CHECK_FULL, px + 32, y - 11, 255, 0, 0);
      char *rest = t[i] + cut[i];
      bool more = *rest != 0;
      *rest = 0;
      d_text(&font_small, px + 50, y, t[i], C(0x2A1404), 255);
      if (more) {
        rest++;
        while (*rest == ' ') rest++;
        d_text(&font_small, px + 50, y += 9, rest, C(0x2A1404), 255);
      }
    }
  }
  /* the game's buttons, with their keys */
  int bx = 186 + (SCREEN_W - 186 - hud_pics[HP_B_RUN_AGAIN].w) / 2;
  word_pic(HP_B_RUN_AGAIN, bx, 70, 255);
  word_pic(HP_B_MAIN_MENU, bx, 120, 255);
  label(&font_small, bx + hud_pics[HP_B_RUN_AGAIN].w / 2, 116, T("OK"), 0xFFFFFF, 0);
  label(&font_small, bx + hud_pics[HP_B_MAIN_MENU].w / 2, 166, T("Back"), 0xFFFFFF, 0);
  keys_line(T("OK run again  -  Back menu"));
}

static void store_overlay(void) {
  d_dim(170);
  word_pic(HP_H_STORE, 6, 4, 255);
  coins_corner(pg.coins);
  static const uint8_t icon[NSTORE] = {HP_I_MAGNET, HP_I_INVIS, HP_I_COIN_BONUS, HP_I_COIN_VALUE, HP_I_BOOST,
                                       HP_I_WINGS, HP_I_HEADSTART, HP_I_HEADSTART_MEGA};
  char b[40];
  for (int i = 0; i < NSTORE; i++) {
    int y = 34 + i * 22;
    bool f = sel == i;
    if (f) d_rrect(4, y - 1, 312, 22, 5, C(0xFFD040), 70);
    d_pic(icon[i], 8, y - 1, 255, 0, 0);
    d_text(&font_small, 36, y + 14, store_name[i], C(f ? 0xFFFFFF : 0xE8D6AE), 255);
    if (i < UP_COUNT) {
      d_pic(HP_BAR_EMPTY, 150, y + 5, 255, 0, 0);
      for (int k = 0; k < pg.up[i] && k < 5; k++) d_pic(HP_BAR_FULL1 + k, 150 + k * 16, y + 5, 255, 0, 0);
    } else {
      fmt(b, pg.use[i - UP_COUNT]);
      char o[32];
      strcpy(o, T("own "));
      cat(o, b);
      d_text(&font_small, 150, y + 14, o, C(0xE8D6AE), 255);
    }
    uint32_t p = store_price(i);
    if (p) {
      fmt(b, p);
      int w = d_gold_width(&hud_gold_small, b);
      d_gold(&hud_gold_small, 310, y + 3, b, 1, p <= pg.coins ? 255 : 120);
      d_pic(HP_COIN, 306 - w - hud_pics[HP_COIN].w, y + 1, p <= pg.coins ? 255 : 120, 0, 0);
    } else {
      const char *mx = T("max");
      d_text(&font_small, 302 - d_text_width(&font_small, mx), y + 14, mx, C(0xB09070), 255);
    }
    if (i + 1 < NSTORE) d_pic(HP_SEPARATOR, 8, y + 20, 160, 0, 0);
  }
  const char *w = note_t > 0 ? note : store_what[sel];
  d_text(&font_small, 160 - d_text_width(&font_small, w) / 2, 214, w, C(note_t > 0 ? 0xFFD040 : 0xF2E2BC), 255);
  keys_line(T("Up Down choose  -  OK buy  -  Back menu"));
}

static void objectives_overlay(void) {
  d_dim(170);
  word_pic(HP_H_OBJECTIVES, 6, 4, 255);
  char b[48];
  strcpy(b, T("Multiplier "));
  fmt(b + strlen(b), pg.multiplier);
  cat(b, "x");
  label(&font_small, SCREEN_W - 10, 22, b, 0xFFFFFF, 1);
  for (int i = 0; i < 8; i++) {
    int k = top + i, y = 34 + i * 23;
    bool done = game_obj_done(k);
    d_pic(done ? HP_CHECK_FULL : HP_CHECK_EMPTY, 10, y + 3, 255, 0, 0);
    d_text(&font_small, 32, y + 15, game_obj_text(k), C(done ? 0xFFE7A0 : 0xD8C8A8), 255);
    if (i < 7) d_pic(HP_SEPARATOR, 8, y + 21, 120, 0, 0);
  }
  keys_line(T("Up Down scroll  -  Back menu"));
}

static void overlay(void) {
  switch (state) {
  case S_HELP: help_overlay(); break;
  case S_TITLE: title_overlay(); break;
  case S_RUN: hud(); break;
  case S_PAUSE: pause_overlay(); break;
  case S_QUIT: quit_overlay(); break;
  case S_RESULTS: results_overlay(); break;
  case S_STORE: store_overlay(); break;
  case S_OBJECTIVES: objectives_overlay(); break;
  }
}

void app_draw(void) {
  bool title = state == S_TITLE || state == S_STORE || state == S_OBJECTIVES || (state == S_HELP && help_back == S_TITLE);
  scene_draw(overlay, title);
}
