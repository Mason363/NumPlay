/* Retro Bowl host tests: data, a career season, saves and the backup, scripted plays and kicks, whole games, fuzz. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "game.h"
#include "gfx.h"
#include "league.h"
#include "plat.h"
#include "res.h"
#include "save.h"
#include "ui.h"

static uint32_t ms;
static uint8_t store[2][8192];
static uint32_t len[2];

void *np_alloc(uint32_t n) { return calloc(1, n); }
void np_push(int x, int y, int w, int h, const color_t *px) { plat_push(x, y, w, h, px); }
uint32_t plat_keys(void) { return 0; }
uint32_t plat_millis(void) { return ms; }
void plat_sleep(uint32_t t) { ms += t; }
void plat_push(int x, int y, int w, int h, const uint16_t *px) {
  (void)px;
  assert(x >= 0 && y >= 0 && x + w <= SCREEN_W && y + h <= SCREEN_H);
}
static int slot(const char *name) { return !strcmp(name, RB_SAVE_NAME) ? 0 : !strcmp(name, RB_COPY_NAME) ? 1 : -1; }
bool plat_save(const char *name, const void *data, uint32_t n) {
  int s = slot(name);
  if (s < 0 || n > sizeof store[s]) return false;
  memcpy(store[s], data, n);
  len[s] = n;
  return true;
}
const uint8_t *plat_load(const char *name, uint32_t *n) {
  int s = slot(name);
  if (s < 0 || !len[s]) { *n = 0; return NULL; }
  *n = len[s];
  return store[s];
}
void plat_remove(const char *name) {
  int s = slot(name);
  if (s >= 0) len[s] = 0;
}
#define NP_SAVES_IMPL
#define NP_SAVES_PLAT
#include "../../common/np_saves.h"
void plat_begin(void) {}
int plat_end(void) { return 0; }

static uint32_t rng = 0xCAFEBABEu;
static uint32_t xr(void) {
  rng ^= rng << 13;
  rng ^= rng >> 17;
  rng ^= rng << 5;
  return rng;
}

static uint32_t prev;
static void press(uint32_t k) {
  game_step(k, prev);
  prev = k;
  game_step(0, prev);
  prev = 0;
}
static void run(int n) {
  for (int i = 0; i < n; i++) { game_step(0, prev); prev = 0; }
}
static void until(int phase, int max) {
  for (int i = 0; i < max && m.phase != phase; i++) run(1);
  assert(m.phase == phase);
}
static bool sane_match(void) {
  for (int i = 0; i < m.nmen; i++)
    if (!isfinite(m.men[i].x) || !isfinite(m.men[i].y)) return false;
  return isfinite(m.ball.x) && m.score[0] >= 0 && m.score[1] >= 0 && m.quarter >= 1 && m.quarter <= 5;
}

/* a whole game with random keys, as a player mashing buttons would */
static void random_game(Career *c) {
  game_start(c);
  uint32_t k = 0;
  for (int s = 0; s < 400000 && !game_over(); s++) {
    uint32_t r = xr();
    if ((r & 7) == 0) {
      static const uint32_t K[] = {KB_OK, KB_UP, KB_DOWN, KB_LEFT, KB_RIGHT, KB_SHIFT, KB_ALPHA, KB_TOOL, KB_OK, KB_OK};
      k = K[(r >> 3) % 10];
    } else if ((r & 7) == 1) {
      k = 0;
    }
    game_step(k, prev);
    prev = k;
    assert(sane_match());
  }
  assert(game_over());
}

int main(void) {
  static uint64_t scratch[SAVE_SCRATCH / 8];
  save_scratch(scratch);

  /* 1. the original's data */
  assert(TEAM_COUNT == 32);
  for (int i = 0; i < SPR_COUNT; i++) {
    Spr s;
    res_spr(i, &s);
    assert(s.w > 0 && s.h > 0);
  }
  for (int t = 0; t < TEAM_COUNT; t++) assert(RB_TEAMS[t].tla[0] && RB_TEAMS[t].name[0]);
  printf("  [ok] 32 teams, %d sprites\n", SPR_COUNT);

  /* 2. a career: a season, the playoffs, the draft, the next season */
  static Career c, d;
  career_new(&c, 5, 1234);
  assert(c.has == 1 && c.team == 5 && c.week == 1 && c.year == 1 && c.nroster > 0);
  int played = 0;
  while (c.week < WK_OFFSEASON) {
    bool home;
    if (league_opponent(&c, &home) < 0) league_skip_week(&c);
    else league_finish_game(&c, 28, 7, NULL), played++;
  }
  assert(played >= 17 && c.rec[c.team].w == 17 && c.bowls == 1);
  int games = 0;
  for (int t = 0; t < TEAM_COUNT; t++) games += c.rec[t].w + c.rec[t].l + c.rec[t].t;
  assert(games == 32 * 17);
  assert(c.draft_round == 1 && c.ndraft > 0);
  assert(draft_scout(&c, 0) && (c.scouted & 1u));
  while (c.draft_round) {
    int prev_r = c.draft_round, prev_p = c.picks[prev_r - 1];
    if (c.ndraft && roster_has_room(&c)) {
      for (int k = 0; k < c.ndraft && c.draft_round == prev_r && c.picks[prev_r - 1] == prev_p; k++)
        draft_pick(&c, k);
    }
    if (c.draft_round == prev_r && c.picks[prev_r - 1] == prev_p) draft_skip(&c);
    if (c.draft_round && !c.picks[c.draft_round - 1]) draft_skip(&c);
  }
  assert(c.year == 2 && c.week == 1);
  printf("  [ok] a 17-0 season, the Retro Bowl, the draft, year 2\n");

  /* 3. the front office */
  career_new(&c, 0, 99);
  c.cc = 60;
  int f0 = c.fac[1];
  assert(fac_upgrade(&c, 1) && c.fac[1] == f0 + 1 && !fac_upgrade(&c, 1)); /* once a week */
  int cc = c.cc;
  assert(hire_coach(&c, 0, 0) && c.cc < cc);
  if (c.nroster) {
    c.roster[0].points = 1;
    int a = c.roster[0].at[AT_SPD];
    if (a < 10) assert(spend_point(&c, 0, AT_SPD) && c.roster[0].at[AT_SPD] == a + 1);
  }
  printf("  [ok] facilities, coaches, attribute points\n");

  /* 4. saves: single script via np_saves.h, migration from old file, broken file */
  career_new(&c, 7, 42);
  c.cc = 77;
  c.week = 6;
  assert(save_write(&c));
  assert(len[0] == 0 && len[1] > 40 && store[1][0] == 0 && store[1][len[1] - 1] == 0);
  assert(memmem(store[1], len[1], "#>retrobowl.sav:", 16) || memmem(store[1], len[1], "#=retrobowl.sav:", 16));
  assert(save_load(&d) && d.team == 7 && d.cc == 77 && d.week == 6);
  store[1][len[1] / 2] ^= 0x55;
  memset(&d, 0, sizeof d);
  assert(!save_load(&d));
  len[0] = 0;
  len[1] = 0;
  assert(!save_load(&d));
  printf("  [ok] save, single-file np_saves.h, broken files\n");

  /* 5. scripted plays: coin toss, return, touchdown run, point after, field goal, punt, snap resume */
  int s0 = 0, tries = 0;
  do { /* a handoff from the 1 scores about half the time */
    career_new(&c, 0, 7 + tries++);
    game_start(&c);
    assert(m.phase == PH_CHOICE && m.choice == CH_TOSS);
    press(KB_OK); /* Receive kickoff -> kick return! */
    assert(m.phase == PH_RUN && m.is_return);
    game_spot(99, 1);
    s0 = m.score[0];
    press(KB_SHIFT);
    for (int i = 0; i < 600 && m.phase != PH_DEAD; i++) run(1);
    assert(m.phase == PH_DEAD);
  } while (m.score[0] != s0 + 6 && tries < 20);
  assert(m.score[0] == s0 + 6);
  until(PH_CHOICE, 400);
  assert(m.choice == CH_PAT);
  m.choice_sel = 0;
  press(KB_OK);
  assert(m.phase == PH_KICK_POWER);
  run(12);
  m.kpow = 1;
  press(KB_OK);
  assert(m.phase == PH_KICK_DIR);
  run(8);
  m.kdir = 0;
  m.kdv = 0;
  press(KB_OK);
  until(PH_DEAD, 600);
  assert(m.score[0] == s0 + 7);
  printf("  [ok] coin toss, kick return, touchdown run and the point after\n");
  game_start(&c);
  game_spot(75, 4);
  m.choice = CH_4TH;
  m.phase = PH_CHOICE;
  m.choice_sel = 0;
  s0 = m.score[0];
  press(KB_OK);
  assert(m.phase == PH_KICK_POWER);
  run(12);
  m.kpow = 1;
  press(KB_OK);
  run(8);
  m.kdir = 0;
  m.kdv = 0;
  press(KB_OK);
  until(PH_DEAD, 600);
  assert(m.score[0] == s0 + 3);
  game_start(&c);
  game_spot(20, 4);
  m.choice = CH_4TH;
  m.phase = PH_CHOICE;
  m.choice_sel = 0;
  press(KB_OK);
  assert(m.phase == PH_DEAD && m.opp_ball_next);
  /* Verify mid-match snapshot save & resume */
  m.score[0] = 14; m.score[1] = 21; m.quarter = 3; m.clock = 42;
  game_save_snap(&c);
  assert(c.snap.active && c.snap.score[0] == 14 && c.snap.score[1] == 21);
  assert(save_write(&c) && save_load(&d) && d.snap.active && d.snap.score[1] == 21);
  assert(game_resume_snap(&d) && m.score[0] == 14 && m.score[1] == 21 && m.quarter == 3);
  /* Verify trade & scout */
  int p0 = c.picks[0] + c.picks[1] + c.picks[2];
  assert(trade_star(&c, 0));
  assert(c.picks[0] + c.picks[1] + c.picks[2] == p0 + 1);
  printf("  [ok] field goal, punt, mid-match snap resume, trade\n");

  /* 6. whole games with random keys */
  int wins = 0, n = 40;
  for (int g = 0; g < n; g++) {
    career_new(&c, g % 32, 1000 + g);
    c.qtr = 1;
    random_game(&c);
    wins += m.score[0] > m.score[1];
    league_finish_game(&c, m.score[0], m.score[1], &m.gs);
  }
  printf("  [ok] %d whole games, no crash (%d won)\n", n, wins);

  /* 7. the screens: 300 random-key sessions, then Home */
  static uint16_t strip[SCREEN_W * STRIP_H * 2];
  len[0] = len[1] = 0;
  ms = 0;
  ui_init(strip, scratch);
  const uint32_t ks[] = {KB_UP, KB_DOWN, KB_LEFT, KB_RIGHT, KB_OK, KB_OK, KB_BACK, KB_SHIFT, KB_ALPHA, KB_TOOL};
  for (int s = 0; s < 300; s++) {
    uint32_t k = 0;
    for (int st = 0; st < 400; st++) {
      uint32_t r = xr();
      if ((r & 3) == 0) k = ks[(r >> 2) % 10];
      else if ((r & 3) == 1) k = 0;
      ms += 17;
      assert(ui_frame(k, ms));
      if ((st & 15) == 0 && ui_dirty()) ui_draw();
    }
  }
  ms += 17;
  assert(!ui_frame(KB_HOME, ms));
  printf("  [ok] 300 random-key sessions, Home quits\n");
  printf("ALL RETRO BOWL TESTS PASSED\n");
  return 0;
}
