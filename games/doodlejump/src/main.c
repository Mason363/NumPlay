/* Doodle Jump on the NumWorks calculator: Lima Sky's game with its own pictures, rules and screens, driven by the
 * keypad. The arrows steer, OK shoots, Back pauses, Home saves and quits.
 *
 * The screens are the original's: the title with its buttons, the page (game.c, draw.c), the pause, game over,
 * and the scores and stats. Made as part of NumPlay. */
#include <stddef.h>
#include "../../common/np_saves.h"
#include "../../common/np_lz.h"
#include "../../common/np_text.h"
#include "dj.h"
#include "gfx.h"
#include "plat.h"

/* ---------------------------------------------------------------- the save
 * doodlejump.sav: the scores, the stats, and the climb in progress (kept when you leave). Version 1 (Doodle Jump
 * inside NumPlay) kept the best score only: it comes back as the first of the scores. It is a line of
 * doodlejump_saves.py (games/common/np_saves.h), which installing the app again keeps; with none, NumPlay's own copy
 * of the old save (numplay_saves.py) is read. */
#define SAVE_NAME "doodlejump.sav"
#define COPY_NAME "doodlejump_saves.py"
#define NUMPLAY_COPY "numplay_saves.py"
#define VERSION 2
#define NBEST 10
enum { END_FELL, END_MONSTER, END_UFO, END_HOLE };

typedef struct {
  uint8_t magic, version, flags, pad; /* 'D', 2; flags: 1 a climb kept, 2 the guide read */
  uint32_t sum;                       /* FNV-1a of what follows: a damaged file starts afresh */
  uint32_t best[NBEST];               /* the high scores, best first */
  uint32_t games, last, total, jumps, mon_shot, mon_stomped, ufo_shot, ufo_stomped, jets, hats;
  uint32_t ends[4];                   /* how the climbs ended (END_*) */
  world_t w;
} save_t;
static save_t sv;
#define OLD_SIZE 488 /* version 1 */

static uint32_t fnv(const uint8_t *d, uint32_t n) {
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ d[i]) * 16777619u;
  return h;
}
#define SUM_FROM offsetof(save_t, best)
static uint32_t save_sum(const save_t *s) { return fnv((const uint8_t *)s + SUM_FROM, sizeof *s - SUM_FROM); }

/* a save's bytes: version 2, or version 1 */
static bool save_ok(const void *data, uint32_t n) {
  const uint8_t *d = data;
  if (n == sizeof(save_t) && d[0] == 'D' && d[1] == VERSION) {
    const save_t *t = data;
    return save_sum(t) == t->sum && t->w.score <= 100000000u;
  }
  if (n == OLD_SIZE && d[0] == 'D' && d[1] == 1) { /* its sum: over the words after it */
    uint32_t h = 0x811C9DC5u, w;
    for (uint32_t i = 8; i < n; i += 4) w = (uint32_t)(d[i] | d[i + 1] << 8 | d[i + 2] << 16 | (uint32_t)d[i + 3] << 24), h = (h ^ w) * 0x01000193u;
    return h == (uint32_t)(d[4] | d[5] << 8 | d[6] << 16 | (uint32_t)d[7] << 24);
  }
  return false;
}
/* ...into sv: version 2 as it is, version 1's best score and guide; false if neither */
static bool take(const uint8_t *d, uint32_t n) {
  if (!save_ok(d, n)) return false;
  for (uint32_t i = 0; i < sizeof sv; i++) ((uint8_t *)&sv)[i] = 0;
  if (n == sizeof sv) for (uint32_t i = 0; i < n; i++) ((uint8_t *)&sv)[i] = d[i];
  else sv.best[0] = (uint32_t)(d[8] | d[9] << 8 | d[10] << 16 | (uint32_t)d[11] << 24), sv.flags = d[2] & 2;
  return true;
}

static void load(void) {
  static union {
    save_t s;
    uint8_t old[OLD_SIZE];
  } in;
  int32_t n = np_save_load(COPY_NAME, SAVE_NAME, &in, sizeof in, save_ok);
  if (n < 0) n = np_save_read(NUMPLAY_COPY, SAVE_NAME, &in, sizeof in);
  if (n < 0 || !take((const uint8_t *)&in, (uint32_t)n))
    for (uint32_t i = 0; i < sizeof sv; i++) ((uint8_t *)&sv)[i] = 0;
}

static void save(void) {
  sv.magic = 'D', sv.version = VERSION, sv.w = W, sv.sum = save_sum(&sv);
  np_save_write(COPY_NAME, SAVE_NAME, &sv, sizeof sv);
}

/* a climb has ended: its score among the best, and the stats */
static void record(int end) {
  uint32_t s = W.score;
  sv.games++, sv.last = s, sv.total += s, sv.jumps += W.jumps, sv.mon_shot += W.mon_shot;
  sv.mon_stomped += W.mon_stomped, sv.ufo_shot += W.ufo_shot, sv.ufo_stomped += W.ufo_stomped;
  sv.jets += W.jets, sv.hats += W.hats;
  if (end >= 0) sv.ends[end]++;
  for (int i = 0; i < NBEST; i++)
    if (s > sv.best[i]) {
      for (int j = NBEST - 1; j > i; j--) sv.best[j] = sv.best[j - 1];
      sv.best[i] = s;
      break;
    }
  sv.flags &= (uint8_t)~1;
}

/* ---------------------------------------------------------------- the screens */
enum { SC_TITLE, SC_HELP, SC_SCORES, SC_PLAY, SC_PAUSE, SC_ASK, SC_OVER };
static int screen, sel, tab;
static uint32_t now, anim; /* the title's frames */
static bool margins;       /* the sides of the page to draw again */

static char *num(char *o, uint32_t v) {
  char t[10];
  int n = 0;
  do t[n++] = (char)('0' + v % 10); while (v /= 10);
  while (n) *o++ = t[--n];
  *o = 0;
  return o;
}
static const char *label(const char *s, uint32_t v) {
  static char b[48];
  char *o = b;
  while (*s) *o++ = *s++;
  num(o, v);
  return b;
}

/* the original's button: cream, or pink when it's the one OK presses */
static void button(int cx, int cy, const char *s, bool on) {
  gfx_spr(on ? S_BUTTON_ON : S_BUTTON, cx, cy, 32);
  gfx_text(F_BIG, cx, cy + 6, s, on ? RED_INK : INK, 1);
}

static void paper(void) { gfx_paper(0, 0, SCREEN_W, SCREEN_H, 141, 0, 0, 0); }

static const char *const title_items[] = {T("play"), T("scores"), T("how to play")};
static void draw_title(void) {
  paper();
  gfx_spr(S_LOGO, 14, 14, 32);
  /* the doodler jumping on his platform, the UFO, the black hole and a monster, as on the original's */
  int t = (int)(anim % 56), h = t * (56 - t) / 10; /* (a jump of 78 pixels, 56 frames) */
  gfx_spr(S_T_HOLE, 158, 132, 32);
  gfx_spr(S_T_UFO, 282, 34 + (int)(anim / 10 % 2), 32);
  gfx_spr(S_T_EYE, 136, 205 + (int)(anim / 12 % 2), 32);
  gfx_spr(S_T_GREEN, 58, 214, 32);
  gfx_spr(t < 6 || t > 52 ? S_T_DOODJ : S_T_DOOD, 58, 215 - h, 32);
  for (int i = 0; i < 3; i++) button(246, 104 + 48 * i, title_items[i], sel == i);
}

static void draw_help(void) {
  paper();
  gfx_text(F_BIG, 160, 30, T("how to play"), RED_INK, 1);
  /* the original's tutorial, its words for the keypad */
  draw_doodler_at(48, 76, true, false);
  gfx_text(F_SMALL, 104, 64, T("left and right to move"), INK, 0);
  gfx_spr(S_P_GREEN, 28, 102, 32), gfx_spr(S_SPRING0, 32, 103, 32), gfx_spr(S_P_BLUE, 68, 110, 32);
  gfx_text(F_SMALL, 104, 110, T("jump on these"), INK, 0);
  gfx_spr(S_M_HOLE, 30, 148, 32), gfx_spr(S_P_BROWN0, 72, 150, 32);
  gfx_text(F_SMALL, 104, 154, T("avoid"), INK, 0);
  gfx_spr(S_M_BLOB0, 52, 192, 32);
  gfx_text(F_SMALL, 104, 186, T("jump on monsters"), INK, 0);
  gfx_text(F_SMALL, 104, 204, T("or press OK to shoot"), INK, 0);
  gfx_text(F_SMALL, 160, 234, T("Back pauses. Home saves and quits."), INK, 1);
}

static void draw_scores(void) {
  char b[16];
  paper();
  gfx_text(F_BIG, 90, 30, T("scores"), tab == 0 ? RED_INK : INK, 1);
  gfx_text(F_BIG, 230, 30, T("stats"), tab == 1 ? RED_INK : INK, 1);
  gfx_fill(tab == 0 ? 50 : 196, 36, tab == 0 ? 80 : 68, 2, RED_INK);
  if (tab == 0) {
    for (int i = 0; i < NBEST; i++) {
      int x = i < 5 ? 40 : 190, y = 68 + (i % 5) * 30;
      char *o = num(b, (uint32_t)i + 1);
      *o++ = '.', *o = 0;
      gfx_text(F_BIG, x + 18, y, b, INK, 2);
      if (sv.best[i]) gfx_text(F_BIG, x + 26, y, num(b, sv.best[i]) ? b : b, INK, 0);
    }
  } else { /* the original's stats, those a calculator keeps */
    static const char *const left[] = {T("total games played"), T("high score"), T("last score"), T("average score"),
                                       T("total jumps"), T("monsters shot"), T("monsters jumped on"), T("UFOs shot")};
    static const char *const right[] = {T("UFOs jumped on"), T("jetpack flights"), T("propellerhat flights"), T("HOW YOU ENDED"),
                                        T("missed a platform"), T("jumped into a monster"), T("abducted by UFO"), T("black hole")};
    uint32_t lv[] = {sv.games, sv.best[0], sv.last, sv.games ? sv.total / sv.games : 0, sv.jumps, sv.mon_shot,
                     sv.mon_stomped, sv.ufo_shot};
    uint32_t rv[] = {sv.ufo_stomped, sv.jets, sv.hats, 0, sv.ends[END_FELL], sv.ends[END_MONSTER], sv.ends[END_UFO],
                     sv.ends[END_HOLE]};
    for (int i = 0; i < 8; i++) {
      int y = 62 + i * 20;
      gfx_text(F_SMALL, 8, y, left[i], INK, 0), gfx_text(F_SMALL, 156, y, num(b, lv[i]) ? b : b, RED_INK, 2);
      gfx_text(F_SMALL, 166, y, right[i], i == 3 ? RED_INK : INK, 0);
      if (i != 3) gfx_text(F_SMALL, 314, y, num(b, rv[i]) ? b : b, RED_INK, 2);
    }
  }
  gfx_text(F_SMALL, 160, 230, T("Left Right: scores or stats"), INK, 1);
}

static void draw_over(void) {
  paper();
  gfx_spr(S_GAMEOVER, 160, 10, 32);
  gfx_text(F_BIG, 160, 92, label(T("your score: "), W.score), INK, 1);
  gfx_text(F_BIG, 160, 120, label(T("your high score: "), sv.best[0]), INK, 1);
  button(160, 160, T("play again"), sel == 0);
  button(160, 208, T("menu"), sel == 1);
  gfx_spr(S_T_DOODJ, 50, 214, 32);
}

/* the sides of the page: the high score on the left, the keys on the right */
static void draw_margins(void) {
  char b[16];
  for (int side = 0; side < 2; side++) {
    gfx_begin(side ? 240 : 0, 0, 80, SCREEN_H);
    gfx_paper(side ? 240 : 0, 0, 80, SCREEN_H, 141, 0, 0, 12);
    gfx_fill(side ? 240 : 78, 0, 2, SCREEN_H, RGB(120, 110, 96));
    if (!side) {
      gfx_text(F_SMALL, 40, 30, T("high score"), INK, 1);
      gfx_text(F_BIG, 40, 56, num(b, sv.best[0]) ? b : b, RED_INK, 1);
    } else {
      static const char *const keys[][2] = {{T("Left Right"), T("move")}, {T("OK"), T("shoot")}, {T("Back"), T("pause")}};
      for (int i = 0; i < 3; i++) {
        gfx_text(F_SMALL, 280, 150 + 30 * i, keys[i][0], RED_INK, 1);
        gfx_text(F_SMALL, 280, 164 + 30 * i, keys[i][1], INK, 1);
      }
    }
    gfx_end();
  }
}

static const char *const pause_items[] = {T("resume"), T("menu"), T("quit game")};
static void draw_play(void) {
  gfx_begin(80, 0, 160, SCREEN_H);
  draw_page();
  if (screen == SC_PAUSE || screen == SC_ASK) {
    gfx_shade(80, 0, 160, SCREEN_H, RGB(247, 240, 232), 22);
    if (screen == SC_PAUSE) {
      gfx_text(F_BIG, 160, 56, T("paused"), RED_INK, 1);
      for (int i = 0; i < 3; i++) button(160, 96 + 48 * i, pause_items[i], sel == i);
    } else {
      gfx_text(F_BIG, 160, 86, T("quit game?"), RED_INK, 1);
      button(160, 130, T("yes"), sel == 0);
      button(160, 178, T("no"), sel == 1);
    }
  }
  gfx_end();
}

static void start_climb(void) {
  game_new(plat_random() ^ now);
  sv.flags |= 1;
  screen = SC_PLAY, margins = true;
}

/* read by tools/emu.py (make perf): the page's frames, the slowest, and how many took more than 33 ms */
uint32_t perf_frames __attribute__((used)), perf_max __attribute__((used)), perf_slow __attribute__((used));

static int end_of(int dead) {
  return dead == D_HOLE ? END_HOLE : dead == D_UFO ? END_UFO : dead == D_MONSTER ? END_MONSTER : END_FELL;
}

int main(void) {
  plat_begin();
  now = plat_millis();
  load();
  W = sv.w;
  if (sv.flags & 1) screen = SC_PAUSE, sel = 0, margins = true; /* the climb you left, paused */
  else if (!(sv.flags & 2)) screen = SC_HELP, sv.flags |= 2;   /* the first time: how to play */
  else screen = SC_TITLE;
  uint32_t held = plat_keys(), stale = held, last = now, acc = 0; /* keys still down from the launcher wait */
  for (;;) {
    now = plat_millis();
    uint32_t raw = plat_keys(), k = raw & ~(stale &= raw), hit = k & ~held;
    held = k;
    if (raw & K_HOME) break;
    int dy = !!(hit & K_DOWN) - !!(hit & K_UP), dx = !!(hit & K_RIGHT) - !!(hit & K_LEFT);
    bool ok = hit & K_OK, back = hit & K_BACK;
    switch (screen) {
    case SC_TITLE:
      sel = (sel + dy + 3) % 3;
      if (back) goto quit;
      if (ok) {
        if (sel == 0) start_climb();
        else screen = sel == 1 ? SC_SCORES : SC_HELP, tab = 0;
      }
      break;
    case SC_HELP:
      if (ok || back) screen = SC_TITLE, sel = 0;
      break;
    case SC_SCORES:
      if (dx) tab = !tab;
      if (ok || back) screen = SC_TITLE, sel = 1;
      break;
    case SC_PLAY:
      if (back) {
        screen = SC_PAUSE, sel = 0;
        save();
        break;
      }
      if (ok || (hit & K_UP)) game_shoot();
      break;
    case SC_PAUSE:
      sel = (sel + dy + 3) % 3;
      if (back) screen = SC_PLAY, margins = true;
      else if (ok) {
        if (sel == 0) screen = SC_PLAY, margins = true;
        else if (sel == 1) record(-1), screen = SC_TITLE, sel = 0, save();
        else screen = SC_ASK, sel = 0;
      }
      break;
    case SC_ASK:
      sel = (sel + dy + 2) % 2;
      if (back || (ok && sel == 1)) screen = SC_PAUSE, sel = 2;
      else if (ok) goto quit;
      break;
    case SC_OVER:
      sel = (sel + dy + 2) % 2;
      if (back) screen = SC_TITLE, sel = 0;
      else if (ok) {
        if (sel == 0) start_climb();
        else screen = SC_TITLE, sel = 0;
      }
      break;
    }
    /* the page: sixty steps a second, as the original, catching up after a slow frame */
    acc += (now - last) * 3, last = now;
    if (acc > 300) acc = 300; /* (at most 6 steps) */
    if (screen == SC_PLAY) {
      int steer = !!(k & K_RIGHT) - !!(k & K_LEFT);
      for (; acc >= 50; acc -= 50) {
        game_step(steer);
        if (game_over()) {
          record(end_of(W.dead));
          save();
          screen = SC_OVER, sel = 0;
          break;
        }
      }
    } else acc = 0;
    anim = now / 17; /* (the title's jump, at sixty frames a second) */
    plat_vblank();
    if (screen == SC_PLAY || screen == SC_PAUSE || screen == SC_ASK) {
      if (margins) draw_margins(), margins = false;
      draw_play();
    } else {
      gfx_screen(screen == SC_TITLE ? draw_title : screen == SC_HELP ? draw_help : screen == SC_SCORES ? draw_scores : draw_over);
      margins = true;
    }
    uint32_t spent = plat_millis() - now, frame = screen == SC_PLAY ? 16 : 33;
    if (screen == SC_PLAY) perf_frames++, perf_max = spent > perf_max ? spent : perf_max, perf_slow += spent > 33;
    if (spent < frame) plat_sleep(frame - spent);
  }
quit:
  save();
  return plat_end();
}
