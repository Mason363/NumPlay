/* A match: the original's physics, moves, bots, supers and match flow, at its fixed 40 Hz step. */
#include "game.h"
#include "plat.h"
#include <math.h>
#include <string.h>

#define FLOOR 420.0f
#define BALL_R 18.0f
#define G_BALL 900.0f
#define G_PL 1350.0f
#define B1X 55.0f
#define B2X 745.0f
#define RIM_Y 200.0f
#define PL_Y 385.0f
#define MOVE 250.0f
#define MOVE_B 212.5f
#define STEAL_D 55.0f

enum { D_FULL, D_SIMPLE, D_NEG, D_AIUSE, D_USE };
enum { SIG_START_STEAL, SIG_STEAL, SIG_JUMPA, SIG_PUMP, SIG_DASH, SIG_STUN };
enum { TW_NONE, TW_DUNK, TW_MEGA, TW_MEGA_END, TW_ALLEY_OUT, TW_ALLEY_IN, TW_DASH };

typedef struct {
  float accuracy, dunk, jump_ball, rebound, attack, at_once, avoid, pump, react, dash, delay_dash, defence,
      jump_throw, steal, delay_steal, jump_pump, block, reb_fixed, reb_range, move_delay, cooldown;
} Skill;

static const Skill SKILLS[9] = {
  {.01f, .9f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 18},
  {.14f, .4f, .45f, .3f, .4f, .2f, .2f, .5f, .3f, 1, 5, .5f, .3f, .3f, 3, .8f, .2f, .35f, .1f, .1f, 48},
  {.12f, .45f, .45f, .35f, .4f, .3f, .3f, .5f, .4f, 1, 4.5f, .5f, .4f, .4f, 2.5f, .7f, .3f, .3f, .1f, .08f, 48},
  {.1f, .5f, .45f, .4f, .35f, .4f, .4f, .5f, .5f, 1, 4, .45f, .6f, .5f, 2, .6f, .4f, .25f, .1f, .06f, 35},
  {.08f, .6f, .4f, .5f, .3f, .5f, .5f, .5f, .6f, 1, 3, .3f, .8f, .6f, 1, .5f, .5f, .2f, .1f, .05f, 35},
  {.04f, .7f, .4f, .7f, .3f, .6f, .6f, .5f, .6f, 1, 3, .3f, 1, .7f, 1, .5f, .5f, .2f, .1f, .05f, 28},
  {.03f, .75f, .3f, .8f, .2f, .7f, .7f, .5f, .7f, 1, 2.5f, .2f, 1, .8f, 1, .4f, .5f, .15f, .1f, .05f, 28},
  {.02f, .8f, .2f, .9f, .1f, .8f, .8f, .5f, .8f, 1, 2, .1f, 1, .9f, 1, .3f, .8f, .1f, .1f, .05f, 28},
  {.01f, .9f, .1f, 1, .05f, .9f, .9f, .5f, .9f, 1, 2, .05f, 1, .9f, 1, .2f, 1, 0, .1f, .05f, 28},
};

/* PlayersData.hands: the skin tone of each of the 34 players */
const uint8_t BS_HANDS[34] = {2, 3, 1, 2, 2, 1, 2, 1, 2, 1, 1, 3, 3, 2, 1, 2, 3, 3, 1, 1, 2, 1, 1, 1, 1, 1, 1, 3, 1, 1, 1, 1, 2, 1};

const char *super_name(uint8_t id) {
  static const char *N[4] = {"MEGA DUNK", "SHIELD", "ALLEY-OOP", "SUPER DASH"};
  return N[id & 3];
}

float bs_rand(Game *g) {
  uint32_t x = g->rng ? g->rng : 0x6D2B79F5u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  g->rng = x;
  return (float)(x >> 8) * (1.0f / 16777216.0f);
}
#define RND() bs_rand(g)

static float fabsf_(float v) { return v < 0 ? -v : v; }
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

/* ---- delays (FullDelay, SimpleDelay, NegativeDelay, AIUseDelay, UseDelay) ---- */

static void d_init(Delay *d, uint8_t kind, float range, float fixed) {
  d->kind = kind;
  d->range = range;
  d->fixed = fixed;
  d->delta = -1;
  d->delay = 0;
  d->cool = 0;
}

static void d_activate(Game *g, Delay *d) {
  d->delta = 0;
  d->cool = 0;
  switch (d->kind) {
    case D_FULL: d->delay = d->fixed + RND() * d->range; break;
    case D_SIMPLE: d->delay = d->range * RND(); break;
    case D_NEG: {
      float disp = RND() * d->range;
      d->delay = d->fixed + (RND() <= .5f ? -1.0f : 1.0f) * disp;
      break;
    }
    case D_AIUSE: d->delay = RND() * d->range; break;
    default: d->delay = d->range; break;
  }
}

static int d_update(Delay *d, float t) {
  if (d->delta >= 0) {
    d->delta += t;
    if (d->delta >= d->delay) {
      d->delta = -1;
      return 1;
    }
    return 0;
  }
  if (d->cool > 0) {
    d->cool -= t;
    if (d->cool <= 0) {
      d->cool = 0;
      return -1;
    }
    return -2;
  }
  return -1;
}

static void d_reset(Delay *d) {
  d->delta = -1;
  d->cool = 0;
}

static void d_use(Delay *d) {
  d->delta = -1;
  d->cool = d->fixed;
}

static void d_skip(Delay *d) {
  d->delta = -1;
  d->cool = d->fixed / 2;
}

/* ---- animations: the original's lengths at 30 frames a second, their events and ends ---- */

static const float A_DUR[A_COUNT] = {
  22 / 30.f, 19 / 30.f, 8 / 30.f, 0, 9.1f / 30, 24 / 30.f, 15 / 30.f, 24 / 30.f, 13 / 30.f, 4 / 30.f,
  4 / 30.f, 10.45f / 30, 29.7f / 30, 15 / 30.f, 19 / 30.f, 6 / 30.f, 6 / 30.f, 5 / 30.f, 10 / 30.f, 5 / 30.f,
  0, 5 / 30.f,
};

static bool a_loops(uint8_t a) { return a == A_IDLE || a == A_RUN || a == A_HAPPY; }

static bool a_has_wb(uint8_t a) {
  return a == A_IDLE || a == A_RUN || a == A_DASH || a == A_LANDING || a == A_FLY || a == A_MD_START ||
         a == A_MD_MID || a == A_MD_END;
}

static float a_dur(const Player *p) {
  switch (p->anim) {
    case A_IDLE: return p->wb ? 13 / 30.f : 22 / 30.f;
    case A_RUN: return p->wb ? 13 / 30.f : 19 / 30.f;
    case A_LANDING: return p->wb ? 7 / 30.f : 9.1f / 30;
    case A_DASH: return p->wb ? 11 / 30.f : 10.45f / 30;
    default: return A_DUR[p->anim];
  }
}

static float a_event(uint8_t a) {
  switch (a) {
    case A_THROW_LAND: return 4 / 30.f;
    case A_DUNK1: return 18 / 30.f;
    case A_DUNK2: return 9 / 30.f;
    case A_DUNK3: return 14 / 30.f;
    case A_STEAL: return 8 / 30.f;
    case A_MEGA_END: return 4 / 30.f;
    default: return -1;
  }
}

static void pl_play(Player *p, uint8_t a) {
  bool wb = p->with_ball && a_has_wb(a);
  if (a != p->anim || wb != p->wb) {
    p->prev_anim = p->anim;
    p->anim = a;
    p->anim_t = 0;
  }
  p->wb = wb;
}

/* ---- the court's pieces ---- */

static int opp_count(const Game *g, const Player *p) {
  int n = 0;
  for (int i = 0; i < g->np; i++)
    if (g->pl[i].side != p->side) n++;
  return n;
}

static int find_pl(const Game *g, int side, int no) {
  for (int i = 0; i < g->np; i++)
    if (g->pl[i].side == side && g->pl[i].no == no) return i;
  return -1;
}

static Player *opp_of(Game *g, const Player *p, int no) {
  int i = find_pl(g, -p->side, no);
  return i >= 0 ? &g->pl[i] : NULL;
}

static float marker_x(const Player *p) { return p->side == 1 ? 0 : BS_W; }
static float three_x(const Player *p) { return p->side == 1 ? 500 : BS_W - 500; }
static float paint0(const Player *p) { return p->side == 1 ? 100 : BS_W - 200; }
static float paint1(const Player *p) { return p->side == 1 ? 200 : BS_W - 100; }
static float dunk_x(const Player *p) { return p->side == 1 ? 100 : BS_W - 100; }
static float sdunk_x(const Player *p) { return p->side == 1 ? 160 : BS_W - 160; }
static bool is_human(const Player *p) { return p->ctrl != CTRL_AI; }

static bool ball_in_game(const Game *g) {
  uint8_t s = g->ball.state;
  return s == BALL_SHOOTING || s == BALL_BASKET || s == BALL_DUNK || s == BALL_BLOCK;
}

static void show_msg(Game *g, int kind);
static void ball_set_state(Game *g, uint8_t st, int side, int no, bool force);
static void pl_move(Player *p, int t);
static void pl_make_throw(Game *g, Player *p);
static void end_match(Game *g);
static void ai_signal(Game *g, int type, int side, int no);

/* ---- MatchProcessor ---- */

static void mp_clear(Game *g) {
  g->can_score = true;
  g->upper = false;
}

static void mp_shoot(Game *g, int side, bool human, int type) {
  mp_clear(g);
  g->shot_side = (int8_t)side;
  g->shot_human = human;
  g->throw_type = (uint8_t)type;
  g->block_side = 0;
  g->block_human = false;
}

static void mp_block(Game *g, int side, bool human) {
  mp_clear(g);
  g->block_side = (int8_t)side;
  g->block_human = human;
}

static void process_event(Game *g, int e) {
  if (e < 9 && e != 4 && e != 5) show_msg(g, e);
}

static void set_emotions(Game *g, int t);

static void core_score(Game *g, int t, int pts, bool human, int type) {
  if (g->ended) return;
  int n = t == -1 ? 1 : 0;
  g->score[n] = (uint8_t)(g->score[n] + pts > 255 ? 255 : g->score[n] + pts);
  if (type == 1 || type == 7 || type == 8) g->shake = 6;
  if (g->training) {
    g->fade_phase = 1;
    g->fade_t = 0;
    set_emotions(g, 0);
  } else {
    g->restart_side = (int8_t)t;
    g->scored = true;
    g->by_human = human;
    if (!g->waiting) {
      process_event(g, type);
      g->fade_phase = 1;
      g->fade_t = 0;
      set_emotions(g, -t);
    }
  }
  if (n == 0 && !g->training) {
    if (type == 0) g->save.total_threes++;
    if (type == 1 || type == 7 || type == 8) g->save.total_dunks++;
  }
}

static void mp_sensor(Game *g, int which, int side) {
  if (!g->can_score) return;
  if (which == 0) {
    g->upper = true;
  } else if (g->upper) {
    int e;
    if (g->block_side == -side) {
      e = 2;
      g->shot_human = g->block_human;
      g->throw_type = 2;
    } else {
      e = g->throw_type == 0 ? 3 : 2;
    }
    g->can_score = false;
    core_score(g, side, e, g->shot_human, g->throw_type);
  } else {
    g->can_score = false;
  }
}

/* ---- messages (MessageInfo.show2) ---- */

static void show_msg(Game *g, int t) {
  const char *s = "", *n = "";
  if (t == 0) {
    if (RND() <= .5f) { s = "THREE!!!"; n = "PO-O-O-INT!!!"; }
    else { s = "FROM"; n = "DOWNTOWN"; }
  } else if (t == 1) {
    static const char *D[4] = {"JAM!!!", "DUUUNK!!!", "FLUSH!!!", "STUFF!!!"};
    s = D[(int)(RND() * 4) & 3];
  } else if (t == 2) { s = "FROM"; n = "BLOCK!!!"; }
  else if (t == 3) { s = "BUZZER"; n = "BEATER!!!"; }
  else if (t == 6) { s = "SCORE!!!"; }
  else if (t == 7) { s = "MEGA"; n = "DU-U-U-NK!!!"; }
  else if (t == 8) { s = "ALLEY-"; n = "O-O-OP!!!"; }
  else if (t == 11) { s = "OVERTIME"; }
  else if (t == 10) { s = "TIME!!!"; }
  else return;
  g->msg1 = s;
  g->msg2 = n;
  g->msg_t = 0.72f;
  g->msg_kind = (uint8_t)t;
}

/* ---- the ball ---- */

static void ball_remove(Game *g) {
  Ball *b = &g->ball;
  b->in_phys = false;
  b->in_alley = false;
  b->vx = b->vy = 0;
  b->av = 0;
  b->rot = 0;
  b->visible = false;
}

static void ball_return(Game *g) {
  Ball *b = &g->ball;
  b->in_phys = true;
  b->in_alley = false;
  b->visible = true;
  b->touch = 0;
  b->owner = -1;
}

static void calc_vel(float t, float e, float i, float s, float a, float *vx, float *vy) {
  float o = e - (s - a);
  if (o < 1) o = 1;
  float r = -sqrtf(2 * G_BALL * o);
  float h = -r / G_BALL, l = sqrtf(2 * a / G_BALL);
  *vx = (i - t) / (h + l) * 1.035f;
  *vy = r;
}

static void calc_throw_vel(Game *g, float x, float y, float off, float *vx, float *vy) {
  float s, n;
  if (g->ball.side == 1) { s = B1X + off; n = x; }
  else { s = B2X + off; n = BS_W - x; }
  float a = n <= 150 ? 70 : n <= 250 ? 100 : n <= 350 ? .3f * n + 40 : n <= 540 ? 150 : 130;
  float sg = RND() <= .5f ? -1.0f : 1.0f;
  a *= 1 + .1f * sg * RND();
  if (a > 185) a = 185;
  calc_vel(x, y, s, RIM_Y, a, vx, vy);
}

static float calc_dispersion(Game *g, float t, float e, float i, float s) {
  float n, a;
  if (e < 235) n = 0;
  else if (e >= 295) n = .1f;
  else n = (1 - (295 - e) / 60) * .1f;
  a = t <= 100 ? 0 : t <= 200 ? .01f : t <= 300 ? .02f : t <= 400 ? .03f : t <= 490 ? .04f : t <= 540 ? .01f : .07f;
  float r = RND() < .5f ? -1.0f : 1.0f;
  float h = r * (.01f + n + a + s + i) * RND();
  return fabsf_(h) <= .02f ? 1 : h < -.08f ? 2 : h > .08f ? 3 : 1 + h;
}

static void ball_shoot(Game *g, int side, float x, float y, float pvx, float acc) {
  Ball *b = &g->ball;
  b->side = (int8_t)side;
  b->x = x;
  b->y = y;
  float ax, ay;
  calc_throw_vel(g, x, y, 0, &ax, &ay);
  float o = side == 1 ? x : BS_W - x;
  float r = fabsf_(pvx) / MOVE_B * .1f;
  float h = calc_dispersion(g, o, y, r, acc);
  if (h < 2) { b->vx = ax * h; b->vy = ay; }
  else if (h == 2) calc_throw_vel(g, x, y, 30.0f * side, &b->vx, &b->vy);
  else calc_throw_vel(g, x, y, -30.0f * side, &b->vx, &b->vy);
  b->rot = 0;
  b->av = side * (5 + 10 * RND());
  ball_set_state(g, BALL_SHOOTING, 2, 0, false);
  ball_return(g);
}

static bool ball_dunk(Game *g, int side, float chance) {
  Ball *b = &g->ball;
  b->side = (int8_t)side;
  bool ok;
  if (RND() <= chance) {
    b->x = side == 1 ? B1X + 17 : B2X - 17;
    b->vx = -260.0f * side;
    ok = true;
  } else {
    b->x = side == 1 ? B1X : B2X;
    b->vx = -550.0f * side;
    ok = false;
  }
  b->y = 170;
  b->vy = 400;
  b->rot = 0;
  b->av = 0;
  ball_set_state(g, BALL_DUNK, 2, 0, false);
  ball_return(g);
  return ok;
}

static bool ball_take(Game *g, int side, int no, bool force) {
  Ball *b = &g->ball;
  if (!force && (b->state == BALL_SHOOTING || b->state == BALL_INHANDS)) return false;
  ball_remove(g);
  b->side = (int8_t)side;
  b->owner = (int8_t)find_pl(g, side, no);
  ball_set_state(g, BALL_INHANDS, side, no, force);
  return true;
}

static void ball_from_hands(Game *g, float x, float y, float dir) {
  Ball *b = &g->ball;
  ball_set_state(g, BALL_DOWN, 2, 0, false);
  b->x = x;
  b->y = y;
  b->vx = 150 * dir;
  b->vy = -100;
  ball_return(g);
}

static void ball_apply_steal(Game *g, float x, float y, float e, float i) {
  Ball *b = &g->ball;
  ball_set_state(g, BALL_STEAL, 2, 0, false);
  b->x = x;
  b->y = y;
  b->vx = i * (400 + e * 200);
  b->vy = -100;
  ball_return(g);
}

/* ---- the players ---- */

static void pl_remove_block(Player *p) { p->block_shape = false; }

static void pl_unblock(Player *p) {
  p->block_body = false;
  p->blocked_pump = false;
  p->can_take = true;
}

static void pl_remove_phys(Player *p) {
  p->can_act = false;
  p->vx = p->vy = 0;
  p->in_phys = false;
}

static void pl_return_phys(Player *p, float x, float y) {
  p->x = x;
  p->y = y;
  p->in_phys = true;
  p->can_take = false;
  p->tween = TW_NONE;
  p->scale = 1;
  p->on_floor = false;
}

static void pl_tween(Player *p, uint8_t kind, float x1, float y1, float dur) {
  p->tween = kind;
  p->tx0 = p->x;
  p->ty0 = p->y;
  p->tx1 = x1;
  p->ty1 = y1;
  p->tdur = dur > 0.001f ? dur : 0.001f;
  p->tt = 0;
}

static void pl_take_ball(Player *p) {
  p->with_ball = true;
  float x = p->x;
  bool under = p->side == -1 ? (x > 600 && x < 700) : (x > 100 && x < 200);
  p->can_throw = under || p->grounded;
  if (under) p->point_of_throw = x;
  pl_play(p, p->anim);
}

static bool pl_free_ball(Player *p) {
  if (!p->with_ball) return false;
  p->with_ball = false;
  if (p->grounded) pl_play(p, A_IDLE);
  else {
    p->can_act = false;
    pl_play(p, A_FLY);
  }
  return true;
}

static void pl_move(Player *p, int t) {
  if (t == -1 || t == 1) {
    p->friction_off = true;
    p->friction_low = false;
    p->vx = t * (p->with_ball ? MOVE_B : MOVE);
    if (p->grounded && p->anim != A_RUN) pl_play(p, A_RUN);
  } else {
    p->friction_off = false;
    p->friction_low = false;
    if (t == 0) {
      if (p->grounded && p->anim != A_IDLE) pl_play(p, A_IDLE);
      else p->vx *= .95f;
    } else if (t == 2) {
      p->vx = 0;
    } else if (t == 3) {
      p->friction_low = true;
    } else if (t == 4) {
      p->vx = 0;
    }
  }
}

static void pl_use_block(Player *p) {
  p->can_take = false;
  p->block_shape = true;
}

static void pl_make_jump(Game *g, Player *p, bool attack) {
  if (!attack) {
    p->attack_jump = false;
    if (p->need_block) pl_use_block(p);
  } else {
    p->point_of_throw = p->x;
    p->attack_jump = true;
    p->can_throw = true;
  }
  pl_play(p, A_FLY);
  if (attack) ai_signal(g, SIG_JUMPA, p->side, p->no);
  p->vy = -600;
  p->grounded = false;
}

static void pl_make_dunk(Player *p, int n) {
  pl_remove_phys(p);
  float ms = n == 2 ? 350 : n == 3 ? 480 : 520;
  pl_play(p, (uint8_t)(A_DUNK1 + n - 1));
  pl_tween(p, TW_DUNK, dunk_x(p), 180, ms / 1.3333f / 1000);
}

static void pl_make_throw(Game *g, Player *p) {
  p->with_ball = false;
  p->attack_jump = false;
  p->can_do_action = false;
  float x = p->x, y = p->y;
  if (x >= paint0(p) && x <= paint1(p) && y <= 280) {
    pl_make_dunk(p, 1 + (int)(2 * RND() + .5f));
  } else if ((x - paint0(p)) * p->side < 0 && y <= 300) {
    pl_make_dunk(p, 1);
  } else {
    float off = 35;
    if (p->grounded) {
      p->point_of_throw = p->x;
      off = 20;
    } else {
      pl_play(p, A_FLY);
    }
    p->can_take = p->grounded;
    ball_shoot(g, p->side, x - p->side * off, y - 50, p->vx, SKILLS[p->skill].accuracy);
  }
  int type = (p->point_of_throw - three_x(p)) * p->side >= 0 ? 0 : 6;
  mp_shoot(g, p->side, is_human(p), type);
}

static void pl_end_dunk(Game *g, Player *p) {
  bool ok = ball_dunk(g, p->side, SKILLS[p->skill].dunk);
  mp_shoot(g, p->side, is_human(p), ok ? 1 : 9);
  pl_return_phys(p, dunk_x(p), 180);
}

static void pl_make_steal(Game *g, Player *p) {
  if (opp_count(g, p) == 0) return;
  pl_move(p, 3);
  ai_signal(g, SIG_START_STEAL, p->side, p->no);
  pl_play(p, A_STEAL);
  p->can_act = false;
  p->can_take = false;
}

static int pl_check_stolen(const Player *p, float t, int e) {
  if (!p->grounded) return -1;
  float n, a;
  if (e == 1) { n = t; a = t + STEAL_D; }
  else { n = t - STEAL_D; a = t; }
  float o = p->x;
  return (o >= n && o <= a) ? (int)fabsf_(o - t) : -1;
}

static bool pl_be_stolen(Game *g, Player *p, float t, bool drop) {
  bool had = p->with_ball;
  pl_move(p, 0);
  pl_play(p, A_STUN);
  p->can_act = false;
  if (p->blocked_pump) pl_unblock(p);
  p->can_take = false;
  if (p->with_ball) {
    p->with_ball = false;
    if (drop) {
      float s = p->x - t;
      ball_apply_steal(g, p->x, p->y, fabsf_(s) / STEAL_D, s > 0 ? 1.0f : -1.0f);
    }
  }
  ai_signal(g, SIG_STUN, p->side, p->no);
  return had;
}

static void core_steal(Game *g, Player *by) {
  if (g->training || g->super_on) return;
  int face = by->face_right ? 1 : -1;
  if (g->single) {
    Player *o = opp_of(g, by, 0);
    if (o && pl_check_stolen(o, by->x, face) >= 0) pl_be_stolen(g, o, by->x, true);
  } else {
    Player *o0 = opp_of(g, by, 0), *o1 = opp_of(g, by, 1);
    int a = o0 ? pl_check_stolen(o0, by->x, face) : -1;
    if (a < 0) {
      if (o1 && pl_check_stolen(o1, by->x, face) >= 0) pl_be_stolen(g, o1, by->x, true);
    } else {
      int o = o1 ? pl_check_stolen(o1, by->x, face) : -1;
      if (o > 0 && o < a) pl_be_stolen(g, o1, by->x, true);
      else pl_be_stolen(g, o0, by->x, true);
    }
  }
}

static void pl_try_steal(Game *g, Player *p) {
  p->can_do_action = false;
  ai_signal(g, SIG_STEAL, p->side, p->no);
  core_steal(g, p);
}

static void pl_start_super(Game *g, Player *p) {
  p->ready_super = false;
  p->super_shot = true;
  p->energy = 0;
  g->super_on = true;
}

static void pl_end_super(Game *g, Player *p) {
  p->super_shot = false;
  g->super_on = false;
}

static void pl_make_mega(Game *g, Player *p) {
  p->can_act = false;
  p->face_right = p->side == -1;
  float dx = p->x - sdunk_x(p), dy = p->y - 150;
  float e = sqrtf(dx * dx + dy * dy) / 700 / 1.3333f;
  if (e < .3f) e = .3f;
  pl_remove_phys(p);
  pl_play(p, A_MEGA);
  pl_tween(p, TW_MEGA, sdunk_x(p), 150, e);
  (void)g;
}

static void pl_continue_super_dunk(Player *p) {
  pl_play(p, A_MEGA_END);
  pl_tween(p, TW_MEGA_END, dunk_x(p) + 20.0f * p->side, 210, .1f);
}

static void pl_end_super_dunk(Game *g, Player *p) {
  p->with_ball = false;
  ball_dunk(g, p->side, 1);
  mp_shoot(g, p->side, is_human(p), p->super_id == 0 ? 7 : 8);
  pl_return_phys(p, dunk_x(p), 180);
  pl_end_super(g, p);
}

static void pl_start_alley(Game *g, Player *p) {
  Ball *b = &g->ball;
  b->alley_player = (int8_t)(p - g->pl);
  b->side = p->side;
  b->x = p->x - 20.0f * p->side;
  b->y = p->y - 30;
  b->rot = 0;
  calc_vel(b->x, b->y, sdunk_x(p), 150, 150, &b->vx, &b->vy);
  b->in_phys = false;
  b->in_alley = true;
  b->visible = true;
  b->owner = -1;
  p->with_ball = false;
  if (!p->grounded) pl_play(p, A_FLY);
}

static void tele_at(Game *g, float x, float y) {
  int k = g->tele_t[0] > 0 ? 1 : 0;
  g->tele_t[k] = .2f;
  g->tele_x[k] = x;
  g->tele_y[k] = y;
}

static void pl_continue_alley(Game *g, Player *p) {
  tele_at(g, p->x, p->y);
  pl_remove_phys(p);
  pl_tween(p, TW_ALLEY_OUT, p->x, p->y, .4f);
}

static void pl_make_shield(Game *g, Player *p) {
  int k = p->side == -1 ? 0 : 1;
  g->shield_on[k] = true;
  g->shield_t[k] = 0;
  pl_end_super(g, p);
}

static void pl_make_alley(Game *g, Player *p) {
  p->can_act = false;
  pl_move(p, 4);
  p->can_take = false;
  p->face_right = marker_x(p) - p->x > 0;
  if (p->grounded) pl_play(p, A_THROW_LAND);
  else pl_start_alley(g, p);
}

static void pl_make_super_dash(Game *g, Player *p) {
  float t = -1;
  int n = opp_count(g, p);
  for (int e = 0; e < n; e++) {
    Player *o = opp_of(g, p, e);
    if (o && o->with_ball) t = o->x;
  }
  p->dash_hit = 0;
  p->dash_mate = -1;
  int mate = g->single ? -1 : find_pl(g, p->side, p->no == 0 ? 1 : 0);
  if (t < 0) {
    if (g->ball.in_phys) t = g->ball.x;
    if (mate >= 0) {
      if (g->pl[mate].with_ball) t = g->pl[mate].x;
      p->dash_mate = (int8_t)mate;
    }
  }
  float i = p->x;
  float to = p->with_ball ? (p->side == 1 ? 150 : 650) : (t < i ? 150 : 650);
  p->super_dash = true;
  p->can_act = false;
  p->attack_jump = false;
  float dx = i - to, dy = p->y - 385;
  float d = sqrtf(dx * dx + dy * dy) / 600 / 1.3333f;
  pl_remove_phys(p);
  pl_play(p, A_MD_START);
  p->dash_x = to;
  p->dash_right = to > i;
  pl_tween(p, TW_DASH, to, 385, d);
}

static void pl_on_dash_update(Game *g, Player *p) {
  float t = p->x;
  int n = opp_count(g, p);
  for (int e = 0; e < n; e++) {
    Player *o = opp_of(g, p, e);
    if (!o || (p->dash_hit & (1u << e))) continue;
    if ((p->dash_right && t > o->x) || (!p->dash_right && t < o->x)) {
      p->dash_hit |= (uint8_t)(1u << e);
      if (pl_be_stolen(g, o, t, false)) {
        g->ball.owner = (int8_t)(p - g->pl);
        ball_set_state(g, BALL_INHANDS, p->side, p->no, true);
      }
    }
  }
  if (!p->with_ball) {
    Ball *b = &g->ball;
    if (b->in_phys) {
      if ((p->dash_right && t > b->x) || (!p->dash_right && t < b->x)) ball_take(g, p->side, p->no, true);
    } else if (p->dash_mate >= 0) {
      Player *m = &g->pl[p->dash_mate];
      if ((p->dash_right && t > m->x) || (!p->dash_right && t < m->x)) {
        p->dash_mate = -1;
        if (pl_free_ball(m)) {
          g->ball.owner = (int8_t)(p - g->pl);
          ball_set_state(g, BALL_INHANDS, p->side, p->no, true);
        }
      }
    }
  }
}

static bool pl_super(Game *g, Player *p, bool t) {
  if (!t || !p->ready_super || g->super_on) return false;
  switch (p->super_id) {
    case 0:
      if (!p->with_ball) return false;
      pl_start_super(g, p);
      pl_make_mega(g, p);
      return true;
    case 1:
      pl_start_super(g, p);
      pl_make_shield(g, p);
      return true;
    case 2:
      if (!p->with_ball) return false;
      pl_start_super(g, p);
      pl_make_alley(g, p);
      return true;
    default:
      pl_start_super(g, p);
      pl_make_super_dash(g, p);
      return true;
  }
}

static void pl_make_dash(Game *g, Player *p, int t) {
  if (t == 0 || !p->ready_dash || !p->grounded) return;
  p->can_act = false;
  pl_play(p, A_DASH);
  ai_signal(g, SIG_DASH, p->side, p->no);
  p->friction_off = true;
  p->vx = 1.7f * MOVE * t;
}

static void ctl_on_dash_end(Player *p);

static void pl_end_dash(Game *g, Player *p) {
  if (p->ctrl == CTRL_AI && p->with_ball) ctl_on_dash_end(p);
  p->friction_off = false;
  p->can_act = true;
  p->ready_dash = false;
  d_activate(g, &p->dash_delay);
}

static void ctl_on_block(Game *g, Player *p);

static void pl_set_block(Game *g, Player *p) {
  p->can_act = true;
  p->blocked_pump = true;
  p->block_body = true;
  ctl_on_block(g, p);
}

static void pl_block_or_pump(Game *g, Player *p, bool t) {
  if (!t || !p->grounded) return;
  pl_move(p, 2);
  p->can_act = false;
  if (p->with_ball) {
    pl_play(p, A_PUMP_START);
    ai_signal(g, SIG_PUMP, p->side, p->no);
  } else {
    p->can_take = false;
    pl_play(p, A_BLOCK_START);
  }
}

static void pl_release_block_pump(Player *p, bool t) {
  if (!t) return;
  p->can_act = false;
  if (p->with_ball) pl_play(p, A_PUMP_END);
  else {
    pl_play(p, A_BLOCK_END);
    pl_unblock(p);
  }
}

static void pl_action(Game *g, Player *p, bool t) {
  if (!t || !p->can_do_action) return;
  if (p->with_ball) {
    if (p->can_throw) {
      if (p->grounded) {
        pl_move(p, 2);
        p->can_act = false;
        pl_play(p, A_THROW_LAND);
      } else {
        pl_make_throw(g, p);
      }
    }
  } else if (p->grounded) {
    pl_make_steal(g, p);
  }
}

static void ctl_on_ground(Game *g, Player *p);

static void pl_ground(Game *g, Player *p) {
  if (p->restarting) {
    p->restarting = false;
  } else if (p->emotion || p->anim == A_STUN) {
    p->grounded = true;
    p->can_throw = true;
  } else if (p->super_dash) {
    p->super_dash = false;
    pl_play(p, A_IDLE);
    p->grounded = true;
    p->can_act = true;
  } else {
    p->can_act = false;
    pl_move(p, 0);
    if (p->with_ball) {
      if (p->attack_jump) {
        pl_make_throw(g, p);
        p->can_take = true;
      } else {
        p->can_throw = true;
        ctl_on_ground(g, p);
      }
    } else {
      pl_remove_block(p);
      ctl_on_ground(g, p);
      p->can_take = true;
      p->can_throw = true;
    }
    p->grounded = true;
    p->vy = 0;
    pl_play(p, A_LANDING);
  }
}

static void pl_set_emotion(Game *g, Player *p, int t) {
  p->can_take = false;
  p->emotion = true;
  pl_move(p, 2);
  if (p->with_ball) {
    p->with_ball = false;
    ball_from_hands(g, p->x, p->y, p->face_right ? 1.0f : -1.0f);
  }
  pl_play(p, p->side == t ? A_HAPPY : p->side == -t ? A_SAD : A_IDLE);
  p->can_act = false;
}

static void set_emotions(Game *g, int t) {
  for (int i = 0; i < g->np; i++) pl_set_emotion(g, &g->pl[i], t);
}

static void anim_complete(Game *g, Player *p) {
  switch (p->anim) {
    case A_THROW_LAND:
    case A_BLOCK_END:
    case A_LANDING:
      p->can_act = !p->super_shot;
      pl_play(p, A_IDLE);
      break;
    case A_STEAL:
    case A_STUN:
      p->can_act = true;
      p->can_take = true;
      pl_play(p, A_IDLE);
      break;
    case A_MEGA_END:
      p->can_take = true;
      pl_play(p, A_IDLE);
      break;
    case A_DASH:
      pl_play(p, A_RUN);
      pl_end_dash(g, p);
      break;
    case A_BLOCK_START:
      pl_set_block(g, p);
      break;
    case A_PUMP_START:
      p->blocked_pump = true;
      p->can_act = true;
      break;
    case A_PUMP_END:
      p->blocked_pump = false;
      p->can_act = true;
      pl_play(p, A_IDLE);
      break;
    case A_MD_START:
      pl_play(p, A_MD_MID);
      break;
    case A_MD_END:
      pl_play(p, A_IDLE);
      break;
    default: break;
  }
}

static void anim_event(Game *g, Player *p) {
  switch (p->anim) {
    case A_STEAL: pl_try_steal(g, p); break;
    case A_THROW_LAND:
      if (p->super_shot) pl_start_alley(g, p);
      else pl_make_throw(g, p);
      break;
    case A_MEGA_END: pl_end_super_dunk(g, p); break;
    case A_DUNK1:
    case A_DUNK2:
    case A_DUNK3: pl_end_dunk(g, p); break;
    default: break;
  }
}

static void pl_anim(Game *g, Player *p, float dt) {
  uint8_t a = p->anim;
  float d = a_dur(p);
  float t0 = p->anim_t, t1 = t0 + dt;
  p->anim_t = t1;
  float ev = a_event(a);
  if (ev >= 0 && t0 < ev && t1 >= ev) {
    anim_event(g, p);
    if (p->anim != a) return;
  }
  if (d > 0 && !a_loops(a) && t0 < d && t1 >= d) anim_complete(g, p);
  if (d > 0 && a_loops(a) && t1 >= d) p->anim_t = t1 - d;
}

/* ---- bots (BaseAIController, AIController, AIController2) ---- */

static Player *ai_opp(Game *g, Player *p) {
  int i = p->ai.opponent;
  return (i >= 0 && i < g->np) ? &g->pl[i] : &g->pl[0];
}

static void ai_reset_currents(Player *p) {
  p->c_move = 0;
  p->c_jump = false;
  p->c_action = false;
  p->c_dash = 0;
}

static void ai_reset_avoid(Player *p) {
  p->ai.avoid_jump = false;
  p->ai.avoid_move = 0;
}

static void ai_reset_base(Player *p) {
  AI *a = &p->ai;
  d_reset(&a->attack_jump);
  d_reset(&a->attack);
  d_reset(&a->defence);
  d_reset(&a->move);
  d_reset(&a->steal);
  ai_reset_avoid(p);
}

static void ai_reset_all(Player *p) {
  d_reset(&p->ai.dash);
  ai_reset_base(p);
}

static void ai_init(Player *p, bool second) {
  AI *a = &p->ai;
  const Skill *s = &SKILLS[p->skill];
  memset(a, 0, sizeof(*a));
  d_init(&a->jump_ball, D_NEG, .5f, s->jump_ball);
  d_init(&a->attack, D_FULL, .41f, s->attack);
  d_init(&a->attack_jump, D_SIMPLE, s->at_once, 0);
  d_init(&a->dash, D_AIUSE, .1f, s->delay_dash);
  d_init(&a->defence, D_SIMPLE, s->defence, 0);
  d_init(&a->steal, D_AIUSE, .1f, .3f + s->delay_steal);
  d_init(&a->block, D_FULL, 0, .2f);
  d_init(&a->rebound, D_FULL, s->reb_range, s->reb_fixed);
  d_init(&a->move, D_FULL, s->move_delay, .05f);
  d_init(&a->mega, D_FULL, .5f, .5f);
  a->chance_three = .2f;
  if (p->side == 1) {
    a->zone_a0 = 120;
    a->zone_a1 = 350;
    a->zone_d0 = 300;
    if (p->no == 0) { a->base_end = 280; a->reb_att = 190; a->reb_def = 610; }
    else { a->base_end = 400; a->reb_att = 150; a->reb_def = 680; }
  } else {
    a->zone_a0 = BS_W - 120;
    a->zone_a1 = BS_W - 350;
    a->zone_d0 = BS_W - 700;
    if (p->no == 0) { a->base_end = 580; a->reb_att = 610; a->reb_def = 190; }
    else { a->base_end = 400; a->reb_att = 650; a->reb_def = 120; }
  }
  if (second) {
    a->defense_point = p->side == -1 ? 250 : BS_W - 250;
    a->chance_three *= .4f;
  }
  a->opponent = -1;
}

static float ai_move_to(Player *p, float t) {
  float i = p->x - t;
  return fabsf_(i) <= 20 ? 0 : (i > 0 ? -1 : 1);
}

static bool ai_close_behind(Game *g, Player *p, float t) {
  float e = (p->x - ai_opp(g, p)->x) * p->side;
  return e > 0 && e <= t;
}

static bool ai_in_range_behind(Game *g, Player *p) {
  float i = (p->x - ai_opp(g, p)->x) * p->side;
  return i > 0 && i >= 40 && i <= 180;
}

static bool ai_close_to_basket(Game *g, Player *p, float t) {
  float e = (p->x - ai_opp(g, p)->x) * p->side;
  return e < 0 && e + t >= 0;
}

static void ai_set_attack_point(Game *g, Player *p, float t, float e, bool rel) {
  AI *a = &p->ai;
  if (t != 0) {
    a->attack_point = t;
    a->jump_point = e;
    if (p->side == -1 && rel) a->attack_point = BS_W - t;
  } else {
    float ap;
    if ((p->x - 450) * p->side > 0 && RND() <= a->chance_three) ap = 510;
    else if (RND() <= .7f) ap = 120 + 200 * RND();
    else ap = 320 + 160 * RND();
    float jp = ap <= 200 ? ap + 100 : ap;
    if (p->side == -1) {
      ap = BS_W - ap;
      jp = BS_W - jp;
    }
    a->attack_point = ap;
    a->jump_point = jp;
  }
}

static int ai_rebound_zone(Player *p) {
  float t = p->x;
  if ((t - p->ai.zone_a0) * p->side <= 0) return -1;
  if ((t - p->ai.zone_a1) * p->side >= 0) return 1;
  return 0;
}

static void ai_own_hands_base(Game *g, Player *p) {
  AI *a = &p->ai;
  if (p->super_id == 0 && p->ready_super) d_activate(g, &a->mega);
  ai_reset_base(p);
  ai_reset_currents(p);
  a->strategy = 2;
  int e = ai_rebound_zone(p);
  if (e == -1) {
    a->at_once = !p->grounded;
    ai_set_attack_point(g, p, 150, p->x, true);
  } else if (e == 0) {
    a->at_once = !p->grounded;
    ai_set_attack_point(g, p, p->x, p->x, false);
  } else {
    ai_set_attack_point(g, p, 0, 0, false);
    a->at_once = fabsf_(p->x - a->attack_point) < 50 ? !p->grounded : false;
  }
  if (a->at_once) a->can_jump = false;
}

static void ctl_own_hands(Game *g, Player *p, int no) {
  if (p->ctrl != CTRL_AI) return;
  AI *a = &p->ai;
  if (a->defense_point != 0) {
    Player *o = opp_of(g, p, no);
    if (o) a->opponent = (int8_t)(o - g->pl);
    if (p->no == no) ai_own_hands_base(g, p);
    else {
      ai_reset_base(p);
      ai_reset_currents(p);
      a->strategy = 4;
      a->reb_point = a->reb_att;
    }
  } else {
    ai_own_hands_base(g, p);
  }
}

static void ctl_opp_hands(Game *g, Player *p, int no) {
  if (p->ctrl != CTRL_AI) return;
  AI *a = &p->ai;
  ai_reset_base(p);
  ai_reset_currents(p);
  a->at_once = false;
  a->pumped = false;
  a->strategy = 0;
  if (a->defense_point != 0) {
    Player *o = opp_of(g, p, no);
    if (o) a->opponent = (int8_t)(o - g->pl);
    if (p->no != no) a->strategy = 5;
  }
}

static void ctl_own_shoot(Player *p) {
  if (p->ctrl != CTRL_AI) return;
  ai_reset_currents(p);
  p->ai.strategy = 4;
  p->ai.reb_point = p->ai.reb_att;
}

static void ctl_opp_shoot(Game *g, Player *p) {
  if (p->ctrl != CTRL_AI) return;
  ai_reset_currents(p);
  p->ai.strategy = 4;
  Player *o = ai_opp(g, p);
  p->c_jump = o->grounded && ai_close_behind(g, p, 120) && RND() <= SKILLS[p->skill].jump_throw;
  p->ai.reb_point = p->ai.reb_def;
}

static void ctl_others(Player *p) {
  if (p->ctrl == CTRL_AI) p->ai.strategy = 1;
}

static void ctl_on_ground(Game *g, Player *p) {
  if (p->ctrl != CTRL_AI) return;
  p->ai.pumped = false;
  if (p->with_ball && p->ai.at_once) {
    ai_reset_currents(p);
    d_activate(g, &p->ai.attack_jump);
  }
}

static void ctl_on_dash_end(Player *p) {
  if ((p->x - p->ai.attack_point) * p->side < 0) p->ai.attack_point = p->x - 10.0f * p->side;
}

static void ctl_on_block(Game *g, Player *p) {
  if (p->ctrl != CTRL_AI) return;
  p->c_block = false;
  d_activate(g, &p->ai.block);
}

static void ctl_restart(Game *g, Player *p, int e) {
  if (p->ctrl != CTRL_AI) return;
  AI *a = &p->ai;
  a->strategy = 3;
  if (e == 0) {
    if (a->defense_point != 0) {
      if (p->no == 0) d_activate(g, &a->jump_ball);
      Player *o = opp_of(g, p, p->no);
      if (o) a->opponent = (int8_t)(o - g->pl);
    } else {
      Player *o = opp_of(g, p, 0);
      if (o) a->opponent = (int8_t)(o - g->pl);
      d_activate(g, &a->jump_ball);
    }
  }
  a->down_time = 0;
  a->end_point = a->base_end;
  p->c_super = false;
  ai_reset_all(p);
  ai_reset_currents(p);
  p->c_block = false;
  a->pumped = false;
  a->pumps = 0;
  a->can_jump = true;
  a->at_once = false;
}

static void ai_try_avoid(Game *g, Player *p) {
  if (RND() <= SKILLS[p->skill].avoid || p->x > 600) {
    float t = RND();
    if (t <= .1f && p->anim != A_DASH && p->ready_dash) p->c_dash = (int8_t)-p->side;
    else if (t <= .4f && (p->side == 1 ? p->x < 600 : p->x > 200)) {
      p->ai.avoid_jump = true;
      d_reset(&p->ai.move);
    } else {
      p->ai.avoid_move = p->side;
    }
  }
}

static void ai_signal(Game *g, int type, int side, int no) {
  for (int k = 0; k < g->np; k++) {
    Player *q = &g->pl[k];
    if (q->ctrl != CTRL_AI) continue;
    AI *a = &q->ai;
    const Skill *s = &SKILLS[q->skill];
    switch (type) {
      case SIG_START_STEAL:
        if (q->side == -side) {
          Player *o = ai_opp(g, q);
          if (q->with_ball && q->grounded &&
              (ai_close_behind(g, q, 80) || (ai_close_behind(g, q, 140) && fabsf_(o->vx) > 200)))
            ai_try_avoid(g, q);
        } else {
          d_use(&a->steal);
        }
        break;
      case SIG_STEAL:
        if (q->side == -side) ai_reset_avoid(q);
        break;
      case SIG_JUMPA:
        if (q->side == side) {
          if (no == q->no) {
            ai_reset_avoid(q);
            d_activate(g, &a->attack);
            a->dir_fly = (int8_t)(q->x - a->attack_point >= 0 ? -1 : 1);
          }
        } else if (RND() <= s->jump_throw) {
          d_activate(g, &a->defence);
        }
        break;
      case SIG_PUMP:
        if (q->side == -side && q->can_act && ++a->pumps <= 3 && ai_close_behind(g, q, 90) && RND() <= s->jump_pump) {
          d_activate(g, &a->defence);
          d_reset(&a->steal);
          q->c_move = 0;
          a->pumped = true;
        }
        break;
      case SIG_DASH:
        if (q->side == side) d_reset(&a->attack);
        else if (a->strategy == 0 && q->can_act && ai_in_range_behind(g, q) && RND() <= s->block) {
          ai_reset_currents(q);
          ai_reset_all(q);
          q->c_block = true;
        }
        break;
      case SIG_STUN:
        if (q->side == side) ai_reset_all(q);
        break;
    }
  }
}

static void ai_try_steal(Game *g, Player *p) {
  Player *o = ai_opp(g, p);
  float ms = SKILLS[p->skill].steal;
  if (!o->grounded) return;
  if (ai_close_behind(g, p, 80)) {
    if (RND() <= ms) d_activate(g, &p->ai.steal);
    else d_skip(&p->ai.steal);
  } else if (ai_close_to_basket(g, p, 45)) {
    if (RND() <= 1.5f * ms) d_activate(g, &p->ai.steal);
    else d_skip(&p->ai.steal);
  }
}

static int ai_move_in_attack(Player *p) {
  AI *a = &p->ai;
  float t = ai_move_to(p, a->jump_point);
  if (t == 0) {
    a->attack_jump_flag = true;
    t = a->jump_point == a->attack_point ? 2 : ai_move_to(p, a->attack_point);
  } else {
    a->attack_jump_flag = false;
    t = ai_move_to(p, a->attack_point);
  }
  return (int)t;
}

static void ai_update(Game *g, Player *p, float t) {
  AI *a = &p->ai;
  const Skill *s = &SKILLS[p->skill];
  p->c_dash = 0;
  int e = d_update(&a->attack_jump, t);
  if (e >= 0) {
    if (e == 1) {
      p->c_move = 0;
      p->c_jump = true;
      p->c_action = false;
      a->can_jump = true;
    } else {
      p->c_move = a->avoid_move;
      p->c_jump = a->avoid_jump;
    }
    return;
  }
  Player *o = ai_opp(g, p);
  float px = p->x, ox = o->x;
  Ball *b = &g->ball;
  switch (a->strategy) {
    case 0: { /* defence */
      int st = d_update(&a->steal, t), mv = d_update(&a->move, t);
      if (a->pumped) {
        p->c_move = 0;
      } else {
        if (p->grounded) {
          if (mv == -1) {
            float tg;
            if ((ox - a->end_point) * p->side < 0) tg = a->end_point;
            else tg = o->grounded ? ox + p->side * 60.0f : ox + p->side * 50.0f;
            p->c_move = (int8_t)ai_move_to(p, tg);
            d_activate(g, &a->move);
          }
        } else {
          p->c_move = (int8_t)ai_move_to(p, ox + p->side * 50.0f);
        }
        if (st == -1) ai_try_steal(g, p);
      }
      p->c_jump = d_update(&a->defence, t) == 1 && fabsf_(px - ox) <= 180;
      p->c_action = st == 1;
      if (!p->c_action && !p->c_jump && p->c_move == 0) {
        a->down_time += BS_STEP;
        if (a->down_time >= 5) {
          a->end_point = p->side == 1 ? 0 : BS_W;
          a->down_time = 0;
        }
      } else {
        a->down_time = 0;
      }
      break;
    }
    case 1: { /* ball fight */
      float bx = b->x;
      float i = bx - px >= 0 ? 10 : -10;
      int sr = d_update(&a->rebound, t);
      p->c_move = (int8_t)ai_move_to(p, bx + i);
      p->c_jump = false;
      if (b->state != BALL_BOUNCE && b->state != BALL_SHOOTING) {
        bool zone = fabsf_(px - bx) < 60 && fabsf_(p->y - b->y) > 70;
        if (b->state == BALL_BASKET) {
          if (sr == -1 && zone) d_activate(g, &a->rebound);
          else p->c_jump = sr == 1 && RND() < s->rebound && zone;
        } else {
          p->c_jump = zone;
        }
      }
      p->c_action = false;
      break;
    }
    case 2: /* attack */
      if (p->with_ball) {
        if (d_update(&a->mega, t) == 1) {
          p->c_super = true;
        } else if (a->avoid_jump || a->avoid_move != 0) {
          p->c_move = a->avoid_move;
          p->c_jump = a->avoid_jump;
        } else if (p->grounded) {
          if (d_update(&a->move, t) == -1) {
            int mv = ai_move_in_attack(p);
            if (a->attack_jump_flag) {
              p->c_jump = true;
              p->c_move = (int8_t)mv;
            } else if ((px - ox) * p->side < 0) {
              if (mv == -p->side) {
                p->c_move = (int8_t)-p->side;
                p->c_jump = false;
              } else {
                p->c_move = (int8_t)mv;
                p->c_jump = true;
              }
            } else {
              p->c_jump = false;
              p->c_dash = 0;
              if (ai_close_behind(g, p, 100)) {
                bool under_own = p->side == 1 ? px > 700 : px < 100;
                if (under_own) {
                  if (p->ready_dash) {
                    p->c_dash = (int8_t)-p->side;
                    p->c_move = 0;
                  } else {
                    p->c_move = RND() <= .5f ? (int8_t)-p->side : 0;
                    d_activate(g, &a->move);
                  }
                } else if (RND() <= s->react) {
                  p->c_jump = false;
                  if (p->ready_dash && px >= a->zone_d0 && RND() <= s->dash) {
                    p->c_dash = (int8_t)-p->side;
                  } else {
                    p->c_move = RND() <= .5f ? 0 : p->side;
                    d_activate(g, &a->move);
                  }
                } else {
                  p->c_move = (int8_t)-p->side;
                  d_activate(g, &a->move);
                }
              } else {
                p->c_move = (int8_t)-p->side;
              }
            }
          }
        } else {
          p->c_move = (int8_t)((px - a->attack_point) * a->dir_fly > 0 ? a->dir_fly : 0);
          p->c_jump = false;
          p->c_action = d_update(&a->attack, t) == 1;
        }
      }
      break;
    case 3: /* jump ball */
      p->c_move = 0;
      p->c_jump = d_update(&a->jump_ball, t) == 1;
      p->c_action = false;
      break;
    case 4: /* rebound */
      if (p->c_jump) p->c_move = 0;
      else p->c_move = p->grounded ? (int8_t)ai_move_to(p, a->reb_point) : 0;
      break;
    case 5: { /* second defender */
      p->c_move = (int8_t)ai_move_to(p, a->defense_point);
      int st = d_update(&a->steal, t);
      if (st == -1) ai_try_steal(g, p);
      p->c_action = st == 1;
      p->c_jump = d_update(&a->defence, t) == 1 && ai_close_behind(g, p, 180);
      break;
    }
  }
}

/* ---- the human controllers (PlayerControllerGeneral, PlayerController, PlayerController2) ---- */

typedef struct { uint32_t left, right, up, down, act, sup, dash; } KeyMap;
static const KeyMap KM_ONE = {KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_OK, KEY_SUPER, KEY_SHIFT};
static const KeyMap KM_P1 = {KEY_P1_LEFT, KEY_P1_RIGHT, KEY_P1_UP, KEY_P1_DOWN, KEY_P1_ACT, KEY_P1_SUPER, 0};
static const KeyMap KM_P2 = {KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_OK, KEY_P2_SUPER, 0};

static const KeyMap *keymap(const Game *g, const Player *p) {
  if (g->mode != MODE_2P) return &KM_ONE;
  return p->ctrl == CTRL_P1 ? &KM_P1 : &KM_P2;
}

/* Double taps: a press within 460 ms of letting go of the same direction dashes. */
static float s_up_t[2][2];
static uint8_t s_double[2];
static uint32_t s_prev;

static void human_input(Game *g, uint32_t keys, uint32_t pressed) {
  g->clock += BS_STEP;
  float now = g->clock;
  uint32_t rel = s_prev & ~keys;
  s_prev = keys;
  for (int h = 0; h < 2; h++) {
    const KeyMap *k = h == 0 ? (g->mode == MODE_2P ? &KM_P1 : &KM_ONE) : &KM_P2;
    s_double[h] = 0;
    for (int d = 0; d < 2; d++) {
      uint32_t key = d == 0 ? k->left : k->right;
      if (rel & key) s_up_t[h][d] = now;
      if ((pressed & key) && now - s_up_t[h][d] < .46f && s_up_t[h][d] > 0) s_double[h] |= (uint8_t)(1u << d);
    }
  }
}

static void human_update(Game *g, Player *p, uint32_t keys, uint32_t pressed) {
  const KeyMap *k = keymap(g, p);
  int h = p->ctrl == CTRL_P2 ? 1 : 0;
  p->c_dash = 0;
  if (keys & k->left) {
    p->c_move = -1;
    if (s_double[h] & 1) p->c_dash = -1;
  } else if (keys & k->right) {
    p->c_move = 1;
    if (s_double[h] & 2) p->c_dash = 1;
  } else {
    p->c_move = 0;
  }
  if (k->dash && (pressed & k->dash)) p->c_dash = (int8_t)(p->c_move ? p->c_move : (p->face_right ? 1 : -1));
  p->c_jump = (keys & k->up) != 0;
  p->c_action = (keys & k->act) != 0;
  p->c_super = (keys & k->sup) != 0;
  p->c_block = (keys & k->down) != 0;
}

/* ---- per-step update of a player (PlayerObject.update) ---- */

static float mark_x(Game *g, Player *p) {
  if (p->mark == -2) return marker_x(p);
  if (p->mark == -1) return g->ball.x;
  return g->pl[p->mark].x;
}

static void pl_update(Game *g, Player *p, float t, uint32_t keys, uint32_t pressed) {
  if (p->anim != A_STEAL && !p->super_shot) p->face_right = mark_x(g, p) - p->x > 0;
  const KeyMap *k = keymap(g, p);
  if (!p->can_do_action) p->can_do_action = p->ctrl == CTRL_AI ? true : !(keys & k->act);
  if (!p->ready_dash) p->ready_dash = d_update(&p->dash_delay, t) == 1;
  if (p->emotion) return;
  if (!p->ready_super && !p->super_shot) {
    p->energy += t;
    if (p->energy >= p->cooldown) {
      p->energy = p->cooldown;
      p->ready_super = true;
    }
  }
  if (!p->can_act) return;
  if (p->ctrl == CTRL_AI) ai_update(g, p, t);
  else human_update(g, p, keys, pressed);
  if (p->blocked_pump) {
    bool rel = p->ctrl == CTRL_AI ? d_update(&p->ai.block, t) == 1 : !(keys & k->down);
    pl_release_block_pump(p, rel);
  } else {
    pl_move(p, p->c_move);
    if (p->c_jump && p->grounded) pl_make_jump(g, p, p->with_ball);
    pl_action(g, p, p->c_action);
    pl_make_dash(g, p, p->c_dash);
    pl_block_or_pump(g, p, p->c_block);
    pl_super(g, p, p->c_super);
  }
}

/* ---- the game core: who has the ball ---- */

static void core_in_hands(Game *g, int side, int no) {
  for (int i = 0; i < g->np; i++) {
    Player *q = &g->pl[i];
    if (q->side == side) {
      if (q->no == no) pl_take_ball(q);
      ctl_own_hands(g, q, no);
      q->mark = -2;
      q->need_block = false;
    } else {
      ctl_opp_hands(g, q, no);
      q->mark = (int8_t)find_pl(g, side, no);
      q->need_block = true;
    }
  }
}

static void core_shooting(Game *g, int side, int no) {
  (void)no;
  for (int i = 0; i < g->np; i++) {
    Player *q = &g->pl[i];
    if (q->side == side) {
      ctl_own_shoot(q);
      q->need_block = false;
    } else {
      ctl_opp_shoot(g, q);
      q->need_block = true;
    }
    q->mark = -1;
  }
}

static void core_others(Game *g) {
  for (int i = 0; i < g->np; i++) {
    Player *q = &g->pl[i];
    ctl_others(q);
    q->mark = -1;
    q->need_block = false;
    pl_remove_block(q);
  }
}

static void ball_set_state(Game *g, uint8_t st, int side, int no, bool force) {
  Ball *b = &g->ball;
  if (st == b->state && !force) return;
  if (side < 2) b->side = (int8_t)side;
  if (st == BALL_INHANDS) core_in_hands(g, b->side, no);
  else if (st == BALL_SHOOTING) core_shooting(g, b->side, no);
  else core_others(g);
  if (b->waiting && (st == BALL_BOUNCE || st == BALL_SCORE)) {
    b->waiting = false;
    if (g->waiting) {
      g->waiting = false;
      end_match(g);
    }
  }
  b->state = st;
}

/* ---- physics: the ball against the court's static pieces, the players' block shapes and sensors ---- */

static bool rect_hit(const Ball *b, float x0, float y0, float x1, float y1, float *nx, float *ny, float *pen) {
  float cx = clampf(b->x, x0, x1), cy = clampf(b->y, y0, y1);
  float dx = b->x - cx, dy = b->y - cy, d2 = dx * dx + dy * dy;
  if (d2 >= BALL_R * BALL_R) return false;
  if (d2 > 1e-6f) {
    float d = sqrtf(d2);
    *nx = dx / d;
    *ny = dy / d;
    *pen = BALL_R - d;
  } else {
    float l = b->x - x0, r = x1 - b->x, t = b->y - y0, bo = y1 - b->y, m = l;
    *nx = -1;
    *ny = 0;
    if (r < m) { m = r; *nx = 1; *ny = 0; }
    if (t < m) { m = t; *nx = 0; *ny = -1; }
    if (bo < m) { m = bo; *nx = 0; *ny = 1; }
    *pen = m + BALL_R;
  }
  return true;
}

static bool circ_hit(const Ball *b, float cx, float cy, float r, float *nx, float *ny, float *pen) {
  float dx = b->x - cx, dy = b->y - cy, d2 = dx * dx + dy * dy, rr = BALL_R + r;
  if (d2 >= rr * rr) return false;
  float d = sqrtf(d2);
  if (d < 1e-4f) { *nx = 0; *ny = -1; d = 0; }
  else { *nx = dx / d; *ny = dy / d; }
  *pen = rr - d;
  return true;
}

static void resolve(Ball *b, float nx, float ny, float pen, float e, float mu, float svx, float svy) {
  b->x += nx * pen;
  b->y += ny * pen;
  float rvx = b->vx - svx, rvy = b->vy - svy;
  float vn = rvx * nx + rvy * ny;
  if (vn >= 0) return;
  float jn = -(1 + e) * vn;
  float tx = -ny, ty = nx;
  float vt = rvx * tx + rvy * ty - b->av * BALL_R;
  float jt = clampf(-vt / 3, -mu * jn, mu * jn);
  b->vx += jn * nx + jt * tx;
  b->vy += jn * ny + jt * ty;
  b->av += -2 * jt / BALL_R;
}

static bool overlap(const Ball *b, float x0, float y0, float x1, float y1) {
  float cx = clampf(b->x, x0, x1), cy = clampf(b->y, y0, y1);
  float dx = b->x - cx, dy = b->y - cy;
  return dx * dx + dy * dy < BALL_R * BALL_R;
}

enum { T_FLOOR = 0, T_WALL_L, T_WALL_R, T_GLASS_L, T_GLASS_R, T_RIM0, T_SHIELD_L = 9, T_SHIELD_R, T_UP_L, T_DOWN_L,
       T_UP_R, T_DOWN_R, T_BLOCK = 16, T_HANDS = 20, T_BODY = 24 };

static bool shield_solid(const Game *g, int k) { return g->shield_on[k] && g->shield_t[k] >= .14f && g->shield_t[k] < 3.84f; }

static uint32_t ball_collide(Game *g, Ball *b) {
  uint32_t t = 0;
  float nx, ny, pen;
  static const float RIMS[4] = {25, 85, 715, 775};
  if (rect_hit(b, -50, FLOOR, 850, 480, &nx, &ny, &pen)) { resolve(b, nx, ny, pen, .7f, .775f, 0, 0); t |= 1u << T_FLOOR; }
  if (rect_hit(b, -80, -800, -40, 500, &nx, &ny, &pen)) { resolve(b, nx, ny, pen, .7f, .775f, 0, 0); t |= 1u << T_WALL_L; }
  if (rect_hit(b, 840, -800, 845, 500, &nx, &ny, &pen)) { resolve(b, nx, ny, pen, .7f, .775f, 0, 0); t |= 1u << T_WALL_R; }
  if (rect_hit(b, 0, 100, 12, 220, &nx, &ny, &pen)) { resolve(b, nx, ny, pen, .75f, .775f, 0, 0); t |= 1u << T_GLASS_L; }
  if (rect_hit(b, 788, 100, 800, 220, &nx, &ny, &pen)) { resolve(b, nx, ny, pen, .75f, .775f, 0, 0); t |= 1u << T_GLASS_R; }
  for (int i = 0; i < 4; i++)
    if (circ_hit(b, RIMS[i], RIM_Y, 7, &nx, &ny, &pen)) { resolve(b, nx, ny, pen, .675f, 1.095f, 0, 0); t |= 1u << (T_RIM0 + i); }
  if (shield_solid(g, 0) && rect_hit(b, 19, 190, 89, 200, &nx, &ny, &pen)) { resolve(b, nx, ny, pen, .5f, .775f, 0, 0); t |= 1u << T_SHIELD_L; }
  if (shield_solid(g, 1) && rect_hit(b, 709, 190, 779, 200, &nx, &ny, &pen)) { resolve(b, nx, ny, pen, .5f, .775f, 0, 0); t |= 1u << T_SHIELD_R; }
  for (int i = 0; i < g->np; i++) {
    Player *p = &g->pl[i];
    if (!p->in_phys) continue;
    if (p->block_shape && rect_hit(b, p->x - 5, p->y - 70, p->x + 5, p->y, &nx, &ny, &pen)) {
      resolve(b, nx, ny, pen, .675f, 1.095f, p->vx, p->vy);
      t |= 1u << (T_BLOCK + i);
    }
    if (p->block_body && rect_hit(b, p->x - 10, p->y - 35, p->x + 10, p->y + 35, &nx, &ny, &pen)) {
      resolve(b, nx, ny, pen, .5f, .775f, p->vx, p->vy);
      t |= 1u << (T_BODY + i);
    }
  }
  return t;
}

static void ball_physics(Game *g, float dt) {
  Ball *b = &g->ball;
  if (b->in_alley) {
    float t = dt * .9f;
    b->vy += G_BALL * t;
    b->x += b->vx * t;
    b->y += b->vy * t;
    return;
  }
  if (!b->in_phys) return;
  b->vy += G_BALL * dt;
  uint32_t touch = 0;
  const int N = 4;
  float h = dt / N;
  for (int s = 0; s < N; s++) {
    b->x += b->vx * h;
    b->y += b->vy * h;
    touch |= ball_collide(g, b);
  }
  b->rot += b->av * dt;
  if (b->rot > 6.2831853f) b->rot -= 6.2831853f;
  if (b->rot < 0) b->rot += 6.2831853f;
  if (overlap(b, 30, 190, 80, 195)) touch |= 1u << T_UP_L;
  if (overlap(b, 30, 215, 80, 220)) touch |= 1u << T_DOWN_L;
  if (overlap(b, 720, 190, 770, 195)) touch |= 1u << T_UP_R;
  if (overlap(b, 720, 215, 770, 220)) touch |= 1u << T_DOWN_R;
  for (int i = 0; i < g->np; i++) {
    Player *p = &g->pl[i];
    if (p->in_phys && overlap(b, p->x - 15, p->y - 40, p->x + 15, p->y + 40)) touch |= 1u << (T_HANDS + i);
  }
  uint32_t begin = touch & ~b->touch;
  b->touch = touch;
  if (!begin) return;

  if (begin & (1u << T_FLOOR)) {
    if (b->state != BALL_INHANDS) {
      ball_set_state(g, BALL_BOUNCE, 2, 0, false);
      b->vy = -400;
    }
  }
  if (begin & ((1u << T_WALL_L) | (1u << T_WALL_R)))
    if (b->state != BALL_INHANDS) ball_set_state(g, BALL_BOUNCE, 2, 0, false);
  if (begin & ((1u << T_GLASS_L) | (1u << T_GLASS_R) | (15u << T_RIM0))) ball_set_state(g, BALL_BASKET, 2, 0, false);
  for (int k = 0; k < 2; k++)
    if ((begin & (1u << (T_SHIELD_L + k))) && b->state != BALL_SCORE) {
      int side = k == 0 ? -1 : 1;
      b->vx = -side * (200 + 100 * RND());
      b->vy = -200 - 100 * RND();
      ball_set_state(g, BALL_BASKET, 2, 0, false);
    }
  for (int i = 0; i < g->np; i++)
    if (begin & (1u << (T_BLOCK + i))) {
      Player *p = &g->pl[i];
      if ((b->x - p->x) * b->side > 0) {
        ball_set_state(g, BALL_BLOCK, p->side, 0, false);
        mp_block(g, p->side, is_human(p));
      }
    }
  if (begin & (1u << T_UP_L)) mp_sensor(g, 0, -1);
  if (begin & (1u << T_UP_R)) mp_sensor(g, 0, 1);
  if (begin & (1u << T_DOWN_L)) { mp_sensor(g, 1, -1); ball_set_state(g, BALL_SCORE, 2, 0, false); }
  if (begin & (1u << T_DOWN_R)) { mp_sensor(g, 1, 1); ball_set_state(g, BALL_SCORE, 2, 0, false); }
  for (int i = 0; i < g->np; i++)
    if ((begin & (1u << (T_HANDS + i))) && b->in_phys) {
      Player *p = &g->pl[i];
      if (p->can_take) ball_take(g, p->side, p->no, false);
    }
}

static void pl_physics(Game *g, Player *p, float dt) {
  if (!p->in_phys) return;
  float ge = p->block_body ? 2 * G_PL : G_PL;
  p->vy += ge * dt;
  bool was = p->on_floor;
  p->x += p->vx * dt;
  p->y += p->vy * dt;
  bool on = false;
  if (p->y >= PL_Y) {
    p->y = PL_Y;
    if (p->vy > 0) p->vy = 0;
    on = true;
    float mu = p->friction_off ? 0 : p->friction_low ? .2828f : 1;
    float dv = mu * ge * dt;
    if (p->vx > dv) p->vx -= dv;
    else if (p->vx < -dv) p->vx += dv;
    else p->vx = 0;
  }
  if (p->x < 15) { p->x = 15; if (p->vx < 0) p->vx = 0; }
  if (p->x > 785) { p->x = 785; if (p->vx > 0) p->vx = 0; }
  p->on_floor = on;
  /* the block shape leaves when it reaches a basket's lower sensor */
  if (p->block_shape) {
    bool hit = (p->x + 5 > 30 && p->x - 5 < 80) || (p->x + 5 > 720 && p->x - 5 < 770);
    if (hit && p->y - 70 < 220 && p->y > 215) pl_remove_block(p);
  }
  if (on && !was) pl_ground(g, p);
}

static void pl_tween_step(Game *g, Player *p, float dt) {
  if (p->tween == TW_NONE) return;
  p->tt += dt;
  float k = p->tt / p->tdur;
  if (k > 1) k = 1;
  if (p->tween == TW_ALLEY_OUT) {
    p->scale = 1 - k;
  } else if (p->tween == TW_ALLEY_IN) {
    p->scale = k;
  } else {
    p->x = p->tx0 + (p->tx1 - p->tx0) * k;
    p->y = p->ty0 + (p->ty1 - p->ty0) * k;
  }
  if (p->tween == TW_DASH) pl_on_dash_update(g, p);
  if (k < 1) return;
  uint8_t kind = p->tween;
  p->tween = TW_NONE;
  switch (kind) {
    case TW_MEGA: pl_continue_super_dunk(p); break;
    case TW_ALLEY_OUT:
      p->x = sdunk_x(p);
      p->y = 150;
      p->face_right = p->side == -1;
      tele_at(g, p->x, p->y);
      ball_remove(g);
      g->ball.owner = (int8_t)(p - g->pl);
      p->with_ball = true;
      pl_play(p, A_MEGA);
      pl_tween(p, TW_ALLEY_IN, p->x, p->y, .4f);
      break;
    case TW_ALLEY_IN:
      p->scale = 1;
      pl_continue_super_dunk(p);
      break;
    case TW_DASH:
      pl_play(p, A_MD_END);
      p->can_throw = true;
      pl_return_phys(p, p->dash_x, 385);
      pl_end_super(g, p);
      break;
    default: break;
  }
}

/* ---- restarts and the match flow (MainGameCore) ---- */

static void pl_restart(Game *g, Player *p, int t) {
  p->restarting = false;
  p->emotion = false;
  p->grounded = true;
  p->can_take = true;
  p->can_do_action = true;
  p->need_block = false;
  p->blocked_pump = false;
  p->ready_dash = false;
  p->can_act = true;
  p->super_shot = false;
  p->super_dash = false;
  p->attack_jump = false;
  p->friction_off = p->friction_low = false;
  pl_remove_block(p);
  p->with_ball = false;
  if (t == 0) p->mark = -1;
  pl_unblock(p);
  ctl_restart(g, p, t);
  int e = (p->no == 0 && t == p->side) ? 1 : 0;
  if (p->no == 0) p->x = e ? (p->side == -1 ? 50 : BS_W - 50) : 400 + p->side * 30.0f;
  else p->x = 400 + 200.0f * p->side;
  p->y = PL_Y;
  p->vx = p->vy = 0;
  p->in_phys = true;
  p->tween = TW_NONE;
  p->scale = 1;
  p->on_floor = true;
  p->face_right = p->side == -1;
  pl_play(p, A_IDLE);
  d_activate(g, &p->dash_delay);
}

static void core_restart(Game *g, int e) {
  for (int i = 0; i < g->np; i++) pl_restart(g, &g->pl[i], e);
  Ball *b = &g->ball;
  if (e == 0) {
    b->vx = 0;
    b->vy = -500;
    b->state = BALL_UP;
    b->x = 400;
    b->y = 300;
    b->rot = 0;
    b->av = 0;
    b->alley_player = -1;
    ball_return(g);
  }
  g->super_on = false;
  b->in_alley = false;
  b->alley_player = -1;
  if (g->training) {
    ball_take(g, -1, 0, true);
  } else if (e != 0) {
    ball_take(g, e, 0, true);
  }
}

static void start_match(Game *g, bool first) {
  g->restart_side = g->training ? 1 : 0;
  g->playing = false;
  g->ended = false;
  g->waiting = false;
  g->ball.waiting = false;
  g->match_t = 0;
  g->count_t = 0;
  if (!g->training) g->end_t = first ? 60 : 15;
  if (first) g->score[0] = g->score[1] = 0;
  g->overtime = !first;
  g->shield_on[0] = g->shield_on[1] = false;
  core_restart(g, g->restart_side);
  g->fade = 1;
  g->fade_phase = 3;
  g->fade_t = 0;
  g->scored = true;
  g->msg_t = 0;
}

static void end_match(Game *g) {
  g->ended = true;
  int w = g->score[0] > g->score[1] ? -1 : g->score[0] < g->score[1] ? 1 : 0;
  int e = 10;
  g->overtime = false;
  if (w == 0) {
    e = 11;
    g->overtime = true;
  }
  set_emotions(g, w);
  if (g->scored) process_event(g, 3);
  else show_msg(g, e);
  g->end_wait = 0;
}

static void end_of_time(Game *g) {
  if (ball_in_game(g)) {
    g->waiting = true;
    g->ball.waiting = true;
    set_emotions(g, 0);
  } else {
    end_match(g);
  }
}

static void add_player(Game *g, int team_idx, uint8_t team, uint8_t pick, uint8_t no, uint8_t ctrl, uint8_t skill) {
  Player *p = &g->pl[g->np++];
  memset(p, 0, sizeof(*p));
  p->side = team_idx == 0 ? -1 : 1;
  p->no = no;
  p->team = team;
  p->head = (uint8_t)(2 * team + pick);
  p->body = (uint8_t)(2 * team + team_idx);
  p->hand = (uint8_t)(BS_HANDS[p->head] - 1);
  p->leg = p->head >= 32 ? 5 : (uint8_t)((p->head * 7 + 3) % 5);
  p->super_id = pick;
  p->ctrl = ctrl;
  p->skill = skill;
  if (ctrl != CTRL_AI && team >= 15) p->super_id = (uint8_t)(p->super_id + 2);
  p->cooldown = SKILLS[skill].cooldown;
  p->scale = 1;
  p->in_phys = true;
  d_init(&p->dash_delay, D_USE, 1, 0);
  if (ctrl == CTRL_AI) ai_init(p, !(g->single));
  p->mark = -1;
}

/* Sets up the players of the current mode (MatchData) and starts the match. */
void match_start(Game *g, uint8_t mode) {
  g->mode = mode;
  g->np = 0;
  memset(&g->ball, 0, sizeof(g->ball));
  g->ball.owner = -1;
  g->ball.alley_player = -1;
  g->training = mode == MODE_TRAIN;
  uint8_t mm = g->match_mode;
  if (mode == MODE_QUICK || mode == MODE_TRAIN) mm = 0;
  g->single = mm == 0;
  uint8_t t0 = g->team[0], t1 = g->team[1], k0 = g->pick[0] & 1, k1 = g->pick[1] & 1;
  if (mode == MODE_TRAIN) {
    add_player(g, 0, t0, k0, 0, CTRL_P1, 0);
  } else if (mode == MODE_2P) {
    if (mm == 0) {
      add_player(g, 0, t0, k0, 0, CTRL_P1, 0);
      add_player(g, 1, t1, k1, 0, CTRL_P2, 0);
    } else if (mm == 1) {
      add_player(g, 0, t0, k0, 0, CTRL_P1, 0);
      add_player(g, 0, t0, k0 ^ 1, 1, CTRL_AI, 4);
      add_player(g, 1, t1, k1, 0, CTRL_P2, 0);
      add_player(g, 1, t1, k1 ^ 1, 1, CTRL_AI, 4);
    } else {
      add_player(g, 0, t0, k0, 0, CTRL_P1, 0);
      add_player(g, 0, t0, k0 ^ 1, 1, CTRL_P2, 0);
      add_player(g, 1, t1, k1, 0, CTRL_AI, 4);
      add_player(g, 1, t1, k1 ^ 1, 1, CTRL_AI, 4);
    }
  } else {
    uint8_t sk = 3, mate = 3;
    if (mode == MODE_QUICK) sk = 2;
    if (mode == MODE_TOURNEY) {
      int e = 4 * g->t_diff + g->t_state + 1;
      if (g->t_state == 3 && (g->rounds[15][0] == g->t_team || g->rounds[15][1] == g->t_team)) e--;
      if (e > 8) e = 8;
      if (e < 1) e = 1;
      sk = (uint8_t)e;
      mate = 4;
    }
    add_player(g, 0, t0, k0, 0, CTRL_P1, 0);
    if (mm != 0) add_player(g, 0, t0, k0 ^ 1, 1, CTRL_AI, mate);
    add_player(g, 1, t1, k1, 0, CTRL_AI, sk);
    if (mm != 0) add_player(g, 1, t1, k1 ^ 1, 1, CTRL_AI, sk);
  }
  g->fade_phase = 0;
  g->finished = false;
  g->msg_t = 0;
  g->shake = 0;
  g->tele_t[0] = g->tele_t[1] = 0;
  start_match(g, true);
}

static void fade_step(Game *g, float dt) {
  float time = g->training ? .25f : .5f;
  if (g->fade_phase == 0) return;
  g->fade_t += dt;
  if (g->fade_phase == 1) {
    g->fade = 0;
    if (g->fade_t >= time) {
      g->fade_phase = 2;
      g->fade_t = 0;
    }
  } else if (g->fade_phase == 2) {
    g->fade = g->fade_t / time;
    if (g->fade_t >= time) {
      g->fade = 1;
      core_restart(g, g->training ? 1 : g->restart_side);
      g->fade_phase = 3;
      g->fade_t = 0;
    }
  } else {
    g->fade = 1 - g->fade_t / time;
    if (g->fade_t >= time) {
      g->fade = 0;
      g->fade_phase = 0;
      g->scored = false;
    }
  }
}

void match_step(Game *g, uint32_t keys, uint32_t pressed) {
  const float dt = BS_STEP;
  human_input(g, keys, pressed);
  fade_step(g, dt);
  if (g->msg_t > 0) g->msg_t -= dt;
  if (g->shake) g->shake--;
  for (int k = 0; k < 2; k++)
    if (g->tele_t[k] > 0) g->tele_t[k] -= dt;
  if (g->finished) return;
  if (!g->playing) {
    g->count_t += dt;
    if ((int)(3 * g->count_t) >= 4) g->playing = true;
    return;
  }
  /* physics */
  for (int i = 0; i < g->np; i++) pl_physics(g, &g->pl[i], dt);
  ball_physics(g, dt);
  /* objects */
  Ball *b = &g->ball;
  if (b->alley_player >= 0 && b->vy > 0) {
    Player *p = &g->pl[b->alley_player];
    b->alley_player = -1;
    pl_continue_alley(g, p);
  }
  for (int i = 0; i < g->np; i++) {
    Player *p = &g->pl[i];
    pl_tween_step(g, p, dt);
    pl_update(g, p, dt, keys, pressed);
    pl_anim(g, p, dt);
  }
  for (int k = 0; k < 2; k++)
    if (g->shield_on[k]) {
      g->shield_t[k] += dt;
      if (g->shield_t[k] >= 4.34f) g->shield_on[k] = false;
    }
  if (g->ended) {
    g->end_wait += dt;
    if (g->end_wait > 1.5f) {
      if (g->overtime) start_match(g, false);
      else g->finished = true;
    }
  } else if (!g->waiting && !g->scored && !g->training && !g->super_on) {
    g->match_t += dt;
    if (g->match_t >= g->end_t) {
      g->match_t = g->end_t;
      end_of_time(g);
    }
  }
}
