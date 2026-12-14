/* Menus, the tournament (TournamentData) and saves around the match in match.c. */
#include "game.h"
#include "plat.h"
#include <string.h>

#define NONE 0xFF

/* ---- tournament ---- */

static void t_to_save(Game *g) {
  SaveData *s = &g->save;
  s->t_active = g->t_active;
  s->t_state = g->t_state;
  s->t_team = g->t_team;
  s->t_player = g->t_player;
  s->t_mode = g->t_mode;
  s->t_diff = g->t_diff;
  s->t_round = g->t_round;
  s->t_pos = g->t_pos;
  s->t_opp = g->t_opp;
  s->t_scores = g->t_scores;
  s->t_points = g->t_points;
  memcpy(s->rounds, g->rounds, sizeof(s->rounds));
  memcpy(s->results, g->results, sizeof(s->results));
}

static void t_from_save(Game *g) {
  const SaveData *s = &g->save;
  g->t_active = s->t_active && s->t_state < 4;
  g->t_state = s->t_state;
  g->t_team = s->t_team;
  g->t_player = s->t_player;
  g->t_mode = s->t_mode;
  g->t_diff = s->t_diff;
  g->t_round = s->t_round;
  g->t_pos = s->t_pos;
  g->t_opp = s->t_opp;
  g->t_scores = s->t_scores;
  g->t_points = s->t_points;
  memcpy(g->rounds, s->rounds, sizeof(g->rounds));
  memcpy(g->results, s->results, sizeof(g->results));
  for (int i = 0; i < 18; i++)
    for (int k = 0; k < 2; k++)
      if (g->rounds[i][k] >= BS_TEAMS) g->rounds[i][k] = NONE;
  if (g->t_team >= BS_TEAMS || g->t_round >= 16 || g->t_opp >= BS_TEAMS) g->t_active = false;
}

static void persist(Game *g) {
  t_to_save(g);
  save_store(&g->save);
}

static void t_define_opponent(Game *g) {
  g->t_pos = g->rounds[g->t_round][0] == g->t_team ? 0 : 1;
  g->t_opp = g->rounds[g->t_round][g->t_pos ^ 1];
}

static void shuffle_half(Game *g, uint8_t *a, int e) {
  for (int s = e; s < e + 8; s++) {
    int n = e + (int)(8 * bs_rand(g));
    if (n > e + 7) n = e + 7;
    uint8_t t = a[s];
    a[s] = a[n];
    a[n] = t;
  }
}

static void t_new(Game *g) {
  uint8_t a[16];
  memset(g->rounds, NONE, sizeof(g->rounds));
  memset(g->results, 0, sizeof(g->results));
  g->t_team = g->team[0];
  g->t_player = g->pick[0];
  g->t_mode = g->match_mode;
  g->t_diff = g->difficulty;
  for (int s = 0; s < 16; s++) a[s] = (uint8_t)s;
  shuffle_half(g, a, 0);
  shuffle_half(g, a, 8);
  if (g->t_team > 15) {
    uint8_t n = bs_rand(g) <= .5f ? 7 : 15;
    for (int i = 0; i < 16; i++)
      if (a[i] == n) {
        a[i] = 16;
        break;
      }
  }
  for (int o = 0; o < 8; o++) {
    g->rounds[o][0] = a[2 * o];
    g->rounds[o][1] = a[2 * o + 1];
    if (a[2 * o] == g->t_team || a[2 * o + 1] == g->t_team) g->t_round = (uint8_t)o;
  }
  g->t_state = 0;
  g->t_scores = 0;
  g->t_points = 0;
  g->t_active = true;
  t_define_opponent(g);
}

static void t_vars(int state, int *start, int *end, bool *fin) {
  static const uint8_t S[4] = {0, 8, 12, 14}, E[4] = {8, 12, 14, 16};
  *start = S[state & 3];
  *end = E[state & 3];
  *fin = state >= 2;
}

/* generateResults: plays the round's other matches and moves winners (and in the last two rounds, losers) on. */
static bool t_results(Game *g, const uint8_t *ms) {
  int t, e;
  bool fin, n = true;
  t_vars(g->t_state, &t, &e, &fin);
  for (int a = 0; a < e - t; a++) {
    int o = a + t, r = e + a / 2, h = a % 2, l, c;
    if (ms && o == g->t_round) {
      if (g->rounds[o][0] == g->t_team) { g->results[o][0] = ms[0]; g->results[o][1] = ms[1]; }
      else { g->results[o][0] = ms[1]; g->results[o][1] = ms[0]; }
      if (ms[0] > ms[1]) {
        l = g->t_pos;
        c = g->t_pos ^ 1;
        n = true;
        g->t_round = (uint8_t)r;
      } else {
        l = g->t_pos ^ 1;
        c = g->t_pos;
        n = fin;
        if (fin) g->t_round = (uint8_t)(r + 1);
      }
    } else {
      if (bs_rand(g) <= .5f) { l = 0; c = 1; }
      else { l = 1; c = 0; }
      int w = 30 + (int)(20 * bs_rand(g)), d = 1 + (int)(10 * bs_rand(g));
      if (w > 49) w = 49;
      if (d > 10) d = 10;
      g->results[o][l] = (uint8_t)w;
      g->results[o][c] = (uint8_t)(w - d);
    }
    g->rounds[r][h] = g->rounds[o][l];
    if (fin && r + 1 < 18) g->rounds[r + 1][h] = g->rounds[o][c];
  }
  return n;
}

static int t_place(const Game *g) {
  if (g->t_team == g->rounds[16][0]) return 1;
  if (g->t_team == g->rounds[17][0]) return 2;
  if (g->t_team == g->rounds[16][1]) return 3;
  if (g->t_team == g->rounds[17][1]) return 4;
  return 5;
}

/* ScoresCalculator.calcScores */
static uint32_t calc_scores(const uint8_t *ms, int state, int diff, bool second) {
  int a = ms[0] > 50 ? 50 : ms[0], o = a - ms[1], r = 1000;
  if (o < 0) {
    o = 0;
    r = second ? 1000 : 500;
  }
  uint32_t h = (uint32_t)(1000 * state + r + 100 * a + 30 * o);
  if (diff == 1) h = h * 3 / 2;
  return h;
}

static void t_finish(Game *g) {
  g->place = (uint8_t)t_place(g);
  if (g->place == 1) g->save.cups++;
  if (g->t_scores > g->save.best_total) g->save.best_total = g->t_scores;
  g->t_active = false;
}

/* nextLeg, after the player's match of this round */
static void t_next_leg(Game *g) {
  uint8_t ms[2] = {g->score[0], g->score[1]};
  bool e = t_results(g, ms);
  g->t_state++;
  bool second = g->rounds[17][0] == g->t_team;
  g->match_score = calc_scores(ms, g->t_state, g->t_diff, second);
  g->t_scores += g->match_score;
  g->t_points += ms[0];
  g->place = 0;
  if (g->t_state == 4) {
    t_finish(g);
  } else if (e) {
    t_define_opponent(g);
  } else {
    while (g->t_state < 4) {
      t_results(g, NULL);
      g->t_state++;
    }
    t_finish(g);
  }
}

/* ---- menus ---- */

enum { R_TEAM0, R_PICK0, R_MODE, R_LEVEL, R_TEAM1, R_PICK1 };

int game_rows(const Game *g, uint8_t *out) {
  int n = 0;
  out[n++] = R_TEAM0;
  out[n++] = R_PICK0;
  out[n++] = R_MODE;
  if (g->mode == MODE_TOURNEY) out[n++] = R_LEVEL;
  else out[n++] = R_TEAM1;
  if (g->mode == MODE_2P) out[n++] = R_PICK1;
  return n;
}

int game_one_items(const Game *g, const char **out) {
  int n = 0;
  if (g->t_active) {
    out[n++] = "CONTINUE TOURNAMENT";
    out[n++] = "NEW TOURNAMENT";
  } else {
    out[n++] = "TOURNAMENT";
  }
  out[n++] = "RANDOM MATCH";
  out[n++] = "TRAINING";
  return n;
}

static uint8_t other_team(Game *g, uint8_t t) {
  uint8_t e = (uint8_t)(16 * bs_rand(g));
  if (e > 15) e = 15;
  if (e == t) e = e == 15 ? 14 : e + 1;
  return e;
}

static void start_match(Game *g, uint8_t mode) {
  g->mode = mode;
  if (mode == MODE_QUICK) {
    g->team[0] = (uint8_t)(16 * bs_rand(g)) % 16;
    g->team[1] = other_team(g, g->team[0]);
    g->pick[0] = bs_rand(g) <= .5f ? 0 : 1;
    g->pick[1] = bs_rand(g) <= .5f ? 0 : 1;
  } else if (mode == MODE_TRAIN) {
    g->team[0] = g->team[1] = (uint8_t)(16 * bs_rand(g)) % 16;
    g->pick[0] = bs_rand(g) <= .5f ? 0 : 1;
  } else if (mode == MODE_TOURNEY) {
    g->team[0] = g->t_team;
    g->pick[0] = g->t_player;
    g->team[1] = g->t_opp;
    g->pick[1] = bs_rand(g) <= .5f ? 0 : 1;
    g->match_mode = g->t_mode;
    g->t_state = g->t_state > 3 ? 3 : g->t_state;
  } else if (mode == MODE_RANDOM) {
    g->pick[1] = bs_rand(g) <= .5f ? 0 : 1;
  }
  match_start(g, mode);
  g->screen = SCR_PLAY;
}

static void select_open(Game *g, uint8_t mode) {
  g->mode = mode;
  g->sel_row = 0;
  g->team[0] = g->save.fav_team < BS_TEAMS ? g->save.fav_team : 0;
  g->pick[0] = g->save.fav_pick & 1;
  g->match_mode = mode == MODE_2P ? 0 : (g->save.fav_mm & 1);
  g->difficulty = g->save.fav_diff & 1;
  g->team[1] = mode == MODE_2P ? (g->team[0] == 1 ? 0 : 1) : other_team(g, g->team[0]);
  g->pick[1] = 0;
  g->screen = SCR_SELECT;
}

static void select_change(Game *g, int d) {
  uint8_t rows[6];
  int n = game_rows(g, rows);
  if (g->sel_row >= n) g->sel_row = 0;
  switch (rows[g->sel_row]) {
    case R_TEAM0: g->team[0] = (uint8_t)((g->team[0] + BS_TEAMS + d) % BS_TEAMS); break;
    case R_TEAM1: g->team[1] = (uint8_t)((g->team[1] + BS_TEAMS + d) % BS_TEAMS); break;
    case R_PICK0: g->pick[0] ^= 1; break;
    case R_PICK1: g->pick[1] ^= 1; break;
    case R_LEVEL: g->difficulty ^= 1; break;
    case R_MODE:
      if (g->mode == MODE_2P) g->match_mode = (uint8_t)((g->match_mode + 3 + d) % 3);
      else g->match_mode ^= 1;
      break;
  }
}

static void select_go(Game *g) {
  if (g->mode != MODE_2P) {
    g->save.fav_team = g->team[0];
    g->save.fav_pick = g->pick[0];
    g->save.fav_mm = g->match_mode;
    if (g->mode == MODE_TOURNEY) g->save.fav_diff = g->difficulty;
  }
  if (g->mode == MODE_TOURNEY) {
    t_new(g);
    persist(g);
    g->screen = SCR_GRID;
  } else {
    persist(g);
    start_match(g, g->mode);
  }
}

static void match_over(Game *g) {
  bool won = g->score[0] > g->score[1];
  if (g->mode != MODE_2P && g->mode != MODE_TRAIN) {
    if (won) g->save.wins++;
    else g->save.losses++;
    g->save.total_pts += g->score[0];
  }
  g->place = 0;
  g->match_score = 0;
  if (g->mode == MODE_TOURNEY) t_next_leg(g);
  persist(g);
  g->result_final = false;
  g->menu_cur = 0;
  g->screen = SCR_RESULT;
}

static int wrap(int v, int n) { return (v % n + n) % n; }

void game_init(Game *g) {
  memset(g, 0, sizeof(*g));
  g->rng = 0x2545F491u ^ (uint32_t)plat_ms();
  save_load(&g->save);
  t_from_save(g);
  g->screen = SCR_TITLE;
}

void game_frame(Game *g, uint32_t keys) {
  uint32_t pressed = keys & ~g->prev_keys;
  g->prev_keys = keys;
  g->tick++;
  if (pressed & KEY_HOME) {
    persist(g);
    g->want_exit = true;
    return;
  }
  int up = (pressed & KEY_UP) ? -1 : (pressed & KEY_DOWN) ? 1 : 0;
  int lr = (pressed & KEY_LEFT) ? -1 : (pressed & KEY_RIGHT) ? 1 : 0;
  bool ok = (pressed & KEY_OK) != 0, back = (pressed & KEY_BACK) != 0;

  switch (g->screen) {
    case SCR_TITLE:
      g->menu_cur = (uint8_t)wrap(g->menu_cur + up, 5);
      if (ok) {
        switch (g->menu_cur) {
          case 0: g->one_cur = 0; g->screen = SCR_ONE; break;
          case 1: select_open(g, MODE_2P); break;
          case 2: start_match(g, MODE_QUICK); break;
          case 3: g->ret_screen = SCR_TITLE; g->screen = SCR_HOWTO; break;
          default: g->screen = SCR_CREDITS; break;
        }
      }
      break;
    case SCR_ONE: {
      const char *items[4];
      int n = game_one_items(g, items);
      g->one_cur = (uint8_t)wrap(g->one_cur + up, n);
      if (back) g->screen = SCR_TITLE;
      else if (ok) {
        int k = g->one_cur + (g->t_active ? 0 : 1);
        if (k == 0) g->screen = SCR_GRID;
        else if (k == 1) select_open(g, MODE_TOURNEY);
        else if (k == 2) select_open(g, MODE_RANDOM);
        else start_match(g, MODE_TRAIN);
      }
      break;
    }
    case SCR_SELECT: {
      uint8_t rows[6];
      int n = game_rows(g, rows);
      g->sel_row = (uint8_t)wrap(g->sel_row + up, n);
      if (lr) select_change(g, lr);
      if (back) g->screen = g->mode == MODE_2P ? SCR_TITLE : SCR_ONE;
      else if (ok) select_go(g);
      break;
    }
    case SCR_GRID:
      if (back) g->screen = SCR_ONE;
      else if (ok) start_match(g, MODE_TOURNEY);
      break;
    case SCR_PLAY:
      if (back) {
        g->pause_cur = 0;
        g->screen = SCR_PAUSE;
        break;
      }
      match_step(g, keys, pressed);
      if (g->finished) match_over(g);
      break;
    case SCR_PAUSE:
      g->pause_cur = (uint8_t)wrap(g->pause_cur + up, 4);
      if (back) g->screen = SCR_PLAY;
      else if (ok) {
        if (g->pause_cur == 0) g->screen = SCR_PLAY;
        else if (g->pause_cur == 1) start_match(g, g->mode);
        else if (g->pause_cur == 2) { g->ret_screen = SCR_PAUSE; g->screen = SCR_HOWTO; }
        else { g->confirm_cur = 0; g->screen = SCR_CONFIRM; }
      }
      break;
    case SCR_CONFIRM:
      if (lr || up) g->confirm_cur ^= 1;
      if (back) g->screen = SCR_PAUSE;
      else if (ok) {
        if (g->confirm_cur) {
          persist(g);
          g->screen = SCR_TITLE;
        } else {
          g->screen = SCR_PAUSE;
        }
      }
      break;
    case SCR_RESULT:
      if (g->mode == MODE_TOURNEY) {
        if (ok || back) {
          if (g->place && !g->result_final) g->result_final = true;
          else if (g->place) g->screen = SCR_TITLE;
          else g->screen = back ? SCR_ONE : SCR_GRID;
        }
      } else {
        g->menu_cur = (uint8_t)wrap(g->menu_cur + up + lr, 2);
        if (back) g->screen = SCR_TITLE;
        else if (ok) {
          if (g->menu_cur == 0) start_match(g, g->mode);
          else g->screen = SCR_TITLE;
        }
      }
      break;
    case SCR_HOWTO:
      if (ok || back) g->screen = g->ret_screen;
      break;
    case SCR_CREDITS:
      if (ok || back) g->screen = SCR_TITLE;
      break;
  }
}
