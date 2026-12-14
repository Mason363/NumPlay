#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "plat.h"
#include "res.h"
#include "save.h"
#include "game.h"
#include "draw.h"

/* Host mock platform */
static uint16_t s_fb[SCR_W * SCR_H];
static uint32_t s_keys = 0;
static uint64_t s_ms = 0;

typedef struct {
  char name[64];
  uint8_t data[512];
  uint32_t len;
  bool used;
} MockFile;
static MockFile s_files[4];

uint32_t plat_keys(void) { return s_keys; }
uint64_t plat_ms(void) { return s_ms; }
void plat_sleep_ms(uint32_t ms) { s_ms += ms; }
void plat_wait_vblank(void) {}
void plat_push_rect(int x, int y, int w, int h, const uint16_t *px) {
  for (int row = 0; row < h; row++) {
    int dy = y + row;
    if (dy < 0 || dy >= SCR_H) continue;
    for (int col = 0; col < w; col++) {
      int dx = x + col;
      if (dx >= 0 && dx < SCR_W) s_fb[dy * SCR_W + dx] = px[row * w + col];
    }
  }
}
void plat_fill_rect(int x, int y, int w, int h, uint16_t col) {
  for (int row = 0; row < h; row++) {
    int dy = y + row;
    if (dy < 0 || dy >= SCR_H) continue;
    for (int c = 0; c < w; c++) {
      int dx = x + c;
      if (dx >= 0 && dx < SCR_W) s_fb[dy * SCR_W + dx] = col;
    }
  }
}
bool plat_storage_read(const char *name, void *buf, uint32_t max_len, uint32_t *out_len) {
  for (int i = 0; i < 4; i++) {
    if (s_files[i].used && strcmp(s_files[i].name, name) == 0) {
      uint32_t n = s_files[i].len < max_len ? s_files[i].len : max_len;
      memcpy(buf, s_files[i].data, n);
      if (out_len) *out_len = n;
      return true;
    }
  }
  return false;
}
bool plat_storage_write(const char *name, const void *buf, uint32_t len) {
  int slot = -1;
  for (int i = 0; i < 4; i++) {
    if (s_files[i].used && strcmp(s_files[i].name, name) == 0) { slot = i; break; }
    if (!s_files[i].used && slot < 0) slot = i;
  }
  if (slot < 0 || len > sizeof(s_files[0].data)) return false;
  strncpy(s_files[slot].name, name, sizeof(s_files[slot].name) - 1);
  memcpy(s_files[slot].data, buf, len);
  s_files[slot].len = len;
  s_files[slot].used = true;
  return true;
}

static const uint8_t *plat_load(const char *name, uint32_t *out_len) {
  for (int i = 0; i < 4; i++) {
    if (s_files[i].used && strcmp(s_files[i].name, name) == 0) {
      *out_len = s_files[i].len;
      return s_files[i].data;
    }
  }
  *out_len = 0;
  return NULL;
}
static bool plat_save(const char *name, const void *buf, uint32_t len) {
  return plat_storage_write(name, buf, len);
}
static void plat_remove(const char *name) {
  for (int i = 0; i < 4; i++) {
    if (s_files[i].used && strcmp(s_files[i].name, name) == 0) { s_files[i].used = false; s_files[i].len = 0; }
  }
}
#define NP_SAVES_IMPL
#define NP_SAVES_PLAT
#include "../../common/np_saves.h"

static void steps(Game *g, int n, uint32_t keys) {
  for (int i = 0; i < n; i++) game_frame(g, keys);
}

/* Runs the countdown of a match that just started. */
static void go(Game *g) {
  for (int i = 0; i < 200 && !g->playing; i++) game_frame(g, 0);
  assert(g->playing);
}

static void test_assets(void) {
  assert(res_init());
  for (int i = 0; i < SPR_COUNT; i++) {
    Sprite s;
    assert(res_sprite(i, &s));
    assert(s.w > 0 && s.h > 0 && s.ncolors > 0);
  }
  for (int f = 0; f < FONT_COUNT; f++) assert(res_text_w(f, "BASKETBALL STARS 0:59") > 20);
  printf("  [ok] %d sprites and %d fonts\n", SPR_COUNT, FONT_COUNT);
}

static Game G;

static void train(Game *g) {
  game_init(g);
  g->screen = SCR_ONE;
  g->one_cur = g->t_active ? 3 : 2;
  steps(g, 1, 0);
  steps(g, 1, KEY_OK);
  assert(g->screen == SCR_PLAY && g->training && g->np == 1);
  go(g);
}

static void drop_ball(Game *g, float x, float y, float vx, float vy) {
  Player *p = &g->pl[0];
  p->with_ball = false;
  p->can_take = false;
  p->x = 200;
  g->ball.x = x;
  g->ball.y = y;
  g->ball.vx = vx;
  g->ball.vy = vy;
  g->ball.av = 0;
  g->ball.in_phys = g->ball.visible = true;
  g->ball.owner = -1;
  g->ball.touch = 0;
  g->ball.state = BALL_SHOOTING;
  g->ball.side = -1;
  g->can_score = true;
  g->upper = false;
  g->shot_side = -1;
  g->throw_type = 6;
  g->block_side = 0;
}

static void test_physics(void) {
  train(&G);
  /* straight down through the right hoop: two points */
  drop_ball(&G, 745, 120, 0, 0);
  for (int i = 0; i < 40 && G.score[0] == 0; i++) game_frame(&G, 0);
  assert(G.score[0] == 2);
  /* onto the floor: bounces at the original's 400 */
  train(&G);
  drop_ball(&G, 400, 300, 0, 0);
  float top = 999;
  for (int i = 0; i < 40; i++) {
    game_frame(&G, 0);
    if (G.ball.state == BALL_BOUNCE && G.ball.y < top) top = G.ball.y;
  }
  assert(G.ball.state == BALL_BOUNCE || G.ball.state == BALL_INHANDS);
  assert(top < 380);
  /* off the left glass */
  train(&G);
  drop_ball(&G, 60, 150, -300, 0);
  for (int i = 0; i < 10; i++) game_frame(&G, 0);
  assert(G.ball.vx > 0);
  printf("  [ok] swish, floor bounce, glass\n");
}

/* The human shoots from x: how many of n shots go in. */
static int shots(float x, int n, bool jump) {
  int made = 0;
  for (int k = 0; k < n; k++) {
    train(&G);
    G.rng = 0x1234567u + (uint32_t)k * 7919u;
    Player *p = &G.pl[0];
    p->x = x;
    for (int i = 0; i < 20; i++) game_frame(&G, 0);
    p->with_ball = true;
    G.ball.owner = 0;
    G.ball.state = BALL_INHANDS;
    G.ball.in_phys = G.ball.visible = false;
    p->can_throw = true;
    p->x = x;
    uint8_t before = G.score[0];
    if (jump) {
      game_frame(&G, KEY_UP);
      for (int i = 0; i < 16; i++) game_frame(&G, 0);
      game_frame(&G, KEY_OK);
    } else {
      game_frame(&G, KEY_OK);
    }
    for (int i = 0; i < 160 && G.score[0] == before; i++) game_frame(&G, 0);
    if (G.score[0] > before) made++;
  }
  return made;
}

static void test_shots(void) {
  int close = shots(560, 40, false), mid = shots(420, 40, true), three = shots(280, 40, false), dunk = shots(660, 20, true);
  printf("  [ok] made: 40 floor shots near %d, 40 jump shots mid %d, 40 threes %d, 20 dunks %d\n", close, mid, three, dunk);
  assert(close >= 14 && mid >= 10 && three >= 6 && dunk >= 14);
}

static void quick(Game *g) {
  game_init(g);
  g->menu_cur = 2;
  steps(g, 1, 0);
  steps(g, 1, KEY_OK);
  assert(g->screen == SCR_PLAY && g->np == 2 && g->pl[1].ctrl == CTRL_AI && g->pl[1].skill == 2);
}

static void test_match_flow(void) {
  quick(&G);
  int frames = 0;
  while (G.screen == SCR_PLAY && frames < 40 * 400) {
    game_frame(&G, 0);
    frames++;
    if (frames % 97 == 0) draw_frame(&G);
  }
  assert(G.screen == SCR_RESULT);
  assert(G.score[1] > G.score[0]);
  printf("  [ok] a bot beats an idle player %u : %u in %d s\n", G.score[1], G.score[0], frames / 40);
  /* bot against bot, both sides */
  quick(&G);
  G.pl[0].ctrl = CTRL_AI;
  G.pl[0].skill = 5;
  frames = 0;
  while (G.screen == SCR_PLAY && frames < 40 * 400) {
    game_frame(&G, 0);
    frames++;
  }
  assert(G.screen == SCR_RESULT && G.score[0] + G.score[1] >= 6);
  printf("  [ok] bot against bot %u : %u\n", G.score[0], G.score[1]);
}

static int give_super(Game *g, int team, int pick) {
  game_init(g);
  g->mode = MODE_RANDOM;
  g->team[0] = (uint8_t)team;
  g->pick[0] = (uint8_t)pick;
  g->team[1] = 3;
  g->pick[1] = 0;
  g->match_mode = 0;
  match_start(g, MODE_RANDOM);
  g->screen = SCR_PLAY;
  go(g);
  Player *p = &g->pl[0];
  Player *o = &g->pl[1];
  o->ctrl = CTRL_P2;
  o->x = 700;
  for (int i = 0; i < 40; i++) game_frame(g, 0);
  p->energy = p->cooldown;
  p->ready_super = true;
  p->with_ball = true;
  g->ball.owner = 0;
  g->ball.state = BALL_INHANDS;
  g->ball.in_phys = g->ball.visible = false;
  return p->super_id;
}

static void test_supers(void) {
  assert(give_super(&G, 0, 0) == 0);
  game_frame(&G, KEY_SUPER);
  for (int i = 0; i < 120 && G.score[0] == 0; i++) game_frame(&G, 0);
  assert(G.score[0] == 2 && G.msg_kind == 7);
  assert(give_super(&G, 0, 1) == 1);
  game_frame(&G, KEY_SUPER);
  assert(G.shield_on[0]);
  for (int i = 0; i < 20; i++) game_frame(&G, 0);
  /* a ball dropped on the lid bounces off */
  G.ball.x = 55;
  G.ball.y = 120;
  G.ball.vx = 0;
  G.ball.vy = 100;
  G.ball.state = BALL_SHOOTING;
  G.ball.in_phys = G.ball.visible = true;
  G.ball.touch = 0;
  G.pl[0].with_ball = false;
  G.pl[1].with_ball = false;
  G.pl[1].x = 700;
  G.can_score = true;
  G.upper = false;
  for (int i = 0; i < 30; i++) game_frame(&G, 0);
  assert(G.score[1] == 0 && G.ball.vx > 0);
  assert(give_super(&G, 15, 0) == 2);
  game_frame(&G, KEY_SUPER);
  for (int i = 0; i < 160 && G.score[0] == 0; i++) {
    game_frame(&G, 0);
    if (i % 20 == 0) draw_frame(&G);
  }
  assert(G.score[0] == 2 && G.msg_kind == 8);
  assert(give_super(&G, 16, 1) == 3);
  G.pl[0].with_ball = false;
  G.pl[1].with_ball = true;
  G.ball.owner = 1;
  G.pl[1].x = 600;
  G.pl[0].x = 200;
  game_frame(&G, KEY_SUPER);
  for (int i = 0; i < 60; i++) game_frame(&G, 0);
  assert(G.pl[0].with_ball && !G.pl[1].with_ball);
  printf("  [ok] mega dunk, shield, alley-oop, super dash\n");
}

static void test_tournament(void) {
  game_init(&G);
  G.screen = SCR_ONE;
  G.one_cur = 0;
  steps(&G, 1, 0);
  steps(&G, 1, KEY_OK);
  assert(G.screen == SCR_SELECT && G.mode == MODE_TOURNEY);
  steps(&G, 1, KEY_RIGHT); /* team 2 */
  steps(&G, 1, 0);
  steps(&G, 1, KEY_OK);
  assert(G.screen == SCR_GRID && G.t_active && G.t_team == 1 && G.t_state == 0);
  int seen[17] = {0};
  for (int o = 0; o < 8; o++)
    for (int h = 0; h < 2; h++) seen[G.rounds[o][h]]++;
  for (int t = 0; t < 16; t++) assert(seen[t] == 1);
  draw_frame(&G);
  for (int leg = 0; leg < 4 && G.screen != SCR_TITLE; leg++) {
    steps(&G, 1, 0);
    steps(&G, 1, KEY_OK);
    assert(G.screen == SCR_PLAY && G.pl[1].skill == (uint8_t)(G.t_state + 1 - (G.t_round == 15)));
    go(&G);
    G.match_t = G.end_t - .05f;
    G.score[0] = 21;
    G.score[1] = leg == 2 ? 30 : 10; /* loses the semifinal */
    for (int i = 0; i < 200 && G.screen == SCR_PLAY; i++) game_frame(&G, 0);
    assert(G.screen == SCR_RESULT);
    draw_frame(&G);
    steps(&G, 1, 0);
    steps(&G, 1, KEY_OK);
    if (G.result_final) {
      draw_frame(&G);
      steps(&G, 1, 0);
      steps(&G, 1, KEY_OK);
    } else {
      assert(G.screen == SCR_GRID);
      draw_frame(&G);
    }
  }
  assert(G.place == 3 && !G.t_active && G.rounds[16][1] == 1);
  assert(G.save.best_total > 0);
  /* the saved tournament comes back after leaving midway */
  game_init(&G);
  assert(!G.t_active);
  G.screen = SCR_ONE;
  G.one_cur = 0;
  steps(&G, 1, 0);
  steps(&G, 1, KEY_OK);
  steps(&G, 1, 0);
  steps(&G, 1, KEY_OK);
  uint8_t opp = G.t_opp;
  steps(&G, 1, 0);
  steps(&G, 1, KEY_HOME);
  game_init(&G);
  assert(G.t_active && G.t_opp == opp);
  printf("  [ok] tournament: draw, four legs, third place, saved midway\n");
}

static void test_two_players(void) {
  game_init(&G);
  G.menu_cur = 1;
  steps(&G, 1, 0);
  steps(&G, 1, KEY_OK);
  assert(G.screen == SCR_SELECT && G.mode == MODE_2P);
  steps(&G, 1, KEY_DOWN);
  steps(&G, 1, 0);
  steps(&G, 1, KEY_DOWN);
  steps(&G, 1, 0);
  steps(&G, 1, KEY_LEFT); /* P1 + P2 vs CPU */
  steps(&G, 1, 0);
  steps(&G, 1, KEY_OK);
  assert(G.screen == SCR_PLAY && G.np == 4 && G.pl[0].ctrl == CTRL_P1 && G.pl[1].ctrl == CTRL_P2);
  assert(G.pl[2].ctrl == CTRL_AI && G.pl[2].skill == 4);
  go(&G);
  float x0 = G.pl[0].x, x1 = G.pl[1].x;
  steps(&G, 20, KEY_P1_RIGHT | KEY_LEFT);
  assert(G.pl[0].x > x0 + 50 && G.pl[1].x < x1 - 50);
  draw_frame(&G);
  printf("  [ok] two players on one keypad\n");
}

static void test_save_and_py_recovery(void) {
  memset(s_files, 0, sizeof(s_files));
  SaveData a, b;
  save_defaults(&a);
  a.wins = 12;
  a.cups = 3;
  a.best_total = 44000;
  a.fav_team = 15;
  a.t_active = 1;
  a.t_team = 4;
  a.rounds[3] = 9;
  assert(save_store(&a));
  assert(save_load(&b));
  assert(b.wins == 12 && b.cups == 3 && b.best_total == 44000 && b.fav_team == 15 && b.rounds[3] == 9);
  assert(s_files[0].used && strcmp(s_files[0].name, BSTAR_COPY_NAME) == 0 && !s_files[1].used);
  s_files[0].data[s_files[0].len / 2] ^= 0xFF;
  memset(&b, 0, sizeof(b));
  assert(!save_load(&b));
  printf("  [ok] save, reload, corruption rejected\n");
}

static void test_fuzz_and_home_exit(void) {
  uint32_t seed = 0x13579BDFu;
  const uint32_t ALL = KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN | KEY_OK | KEY_BACK | KEY_SHIFT | KEY_SUPER |
                       KEY_P1_LEFT | KEY_P1_RIGHT | KEY_P1_UP | KEY_P1_DOWN | KEY_P1_ACT | KEY_P1_SUPER | KEY_P2_SUPER;
  for (int sess = 0; sess < 300; sess++) {
    memset(s_files, 0, sizeof(s_files));
    game_init(&G);
    int kind = sess % 3;
    if (kind) {
      G.menu_cur = kind == 1 ? 2 : 1;
      steps(&G, 1, 0);
      steps(&G, 1, KEY_OK);
      steps(&G, 1, 0);
      if (kind == 2) {
        G.match_mode = (uint8_t)(sess % 9 / 3);
        steps(&G, 1, KEY_OK);
      }
    }
    for (int f = 0; f < 1200; f++) {
      seed = seed * 1664525u + 1013904223u;
      uint32_t k = (seed >> 9) & ALL;
      if (kind || (seed >> 28) < 12) k &= ~(uint32_t)KEY_BACK;
      game_frame(&G, k);
      if ((f % 150) == 0) draw_frame(&G);
      assert(G.np <= BS_MAXP);
      for (int i = 0; i < G.np; i++) assert(G.pl[i].x > -100 && G.pl[i].x < 900 && G.pl[i].y < 500 && G.pl[i].y > -900);
      assert(G.ball.x > -200 && G.ball.x < 1000);
    }
    game_frame(&G, KEY_HOME);
    assert(G.want_exit);
  }
  printf("  [ok] 300 random-key sessions in menus, matches and 2 player matches, and Home\n");
}

int main(void) {
  test_assets();
  test_physics();
  test_shots();
  test_match_flow();
  test_supers();
  test_tournament();
  test_two_players();
  test_save_and_py_recovery();
  test_fuzz_and_home_exit();
  printf("ALL BASKETBALL STARS TESTS PASSED!\n");
  return 0;
}
