/* A Retro Bowl game. The movement model is the original's: a push of my_accel a step, then 0.94 friction
 * (vertical pushes at 0.75), at 60 steps a second, in the field picture's pixels (half the original's units). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "plat.h"
#include "res.h"

Match m;

#define STEP_SEC 42 /* a game second every 0.7 s of play, like the original */
#define FRICTION 0.94f

static uint32_t rnd(void) {
  uint32_t x = m.rng ? m.rng : 0x2545F491u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return m.rng = x;
}
static int rn(int n) { return n > 0 ? (int)(rnd() % (uint32_t)n) : 0; }
static float rf(void) { return (float)(rnd() & 0xFFFF) / 65536.0f; }
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static float dist(float ax, float ay, float bx, float by) { return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }

/* 1..10: how hard the other team plays (Dynamic follows your results; Extreme = 10+) */
static int level(void) {
  static const uint8_t L[5] = {0, 3, 5, 8, 10};
  int d = m.c->diff <= 4 ? m.c->diff : 0;
  return d ? L[d] : m.c->dyn;
}

static void say(const char *a, const char *b, int steps) {
  snprintf(m.msg, sizeof m.msg, "%s", a);
  snprintf(m.msg2, sizeof m.msg2, "%s", b ? b : "");
  m.msg_t = steps;
}

/* ------------------------------------------------------------------ uniforms */
static uint16_t shade(uint16_t c, int num, int den) {
  int r = (c >> 11) * num / den, g = ((c >> 5) & 63) * num / den, b = (c & 31) * num / den;
  return (uint16_t)(r << 11 | g << 5 | b);
}

static void uniform(uint16_t *p, uint16_t helm, uint16_t shirt, uint16_t pants, uint16_t tert) {
  p[1] = helm;
  p[2] = tert;
  p[3] = shirt;
  p[4] = shade(shirt, 256, 300);
  p[5] = pants;
  p[6] = shade(pants, 256, 300);
  p[7] = tert;
  p[8] = shirt;
  p[9] = shade(shirt, 256, 300);
}

/* the original's clash rule: the away side swaps a colour that matches the home side's */
static void make_uniforms(void) {
  const TeamDef *us = &RB_TEAMS[m.c->team], *op = &RB_TEAMS[m.opp];
  const TeamDef *h = m.home ? us : op, *a = m.home ? op : us;
  uint16_t ah = a->helm, as = a->shirt, ap = a->pants;
  if (ah == h->helm) ah = as;
  if (as == h->shirt) as = ap;
  if (ap == h->pants) ap = ah;
  uint16_t *ph = m.pal[m.home ? 0 : 1], *pa = m.pal[m.home ? 1 : 0];
  uniform(ph, h->helm, h->shirt, h->pants, h->tert);
  uniform(pa, ah, as, ap, a->tert);
  for (int k = 1; k < 16; k++) m.ez_pal[k] = shade(h->shirt, k, 15);
}

/* ------------------------------------------------------------------ players */
static const uint8_t ROLE_POS[] = {POS_QB, POS_RB, POS_WR, POS_TE, POS_OL, POS_DL, POS_LB, POS_DB, POS_K, POS_K};

int game_star_index(int role, int nth) {
  int pos = ROLE_POS[role], seen = 0;
  for (int i = 0; i < m.c->nroster; i++) {
    const Star *s = &m.c->roster[i];
    if (s->pos != pos || s->injury || (s->flags & PF_RESTING)) continue;
    if (seen++ == nth) return i;
  }
  return -1;
}

static Man *add_man(int role, bool off, float x, float y, int nth) {
  Man *p = &m.men[m.nmen++];
  memset(p, 0, sizeof *p);
  p->role = (uint8_t)role;
  p->off = off;
  p->x = x;
  p->y = y;
  p->cover = p->foe = -1;
  p->flip = !off;
  p->skin = (uint8_t)rn(3);
  int team = off ? m.c->team : m.opp;
  int r = off ? league_off(m.c, team) : league_def(m.c, team);
  float lv = (float)level();
  int si = off ? game_star_index(role, nth) : -1;
  if (si >= 0) {
    const Star *s = &m.c->roster[si];
    float tired = s->cond < 50 ? 1 : 0, mood = attitude_of(s->morale) <= 1 ? 1 : 0;
    p->star = (uint8_t)(si + 1);
    p->spd = clampf(s->at[AT_SPD] - tired - mood, 1, 10);
    p->str = clampf(s->at[AT_STR] - mood, 1, 10);
    p->skl = clampf(s->at[AT_SKL] - mood, 1, 10);
    p->skin = (uint8_t)((s->first + s->last) % 3);
  } else {
    p->spd = p->str = p->skl = clampf((float)r * 0.8f, 1, 10);
  }
  /* the original's accelerations (world units), halved for the picture's pixels */
  float a;
  switch (role) {
    case R_QB: a = p->star ? 0.095f + 0.002f * p->spd : 0.065f + 0.002f * r; break;
    case R_RB: case R_WR: case R_TE:
      a = p->star ? 0.105f + 0.002f * p->spd * 2 : 0.085f + 0.002f * r;
      if (role == R_TE) a -= 0.01f;
      break;
    case R_OL: a = 0.045f + 0.002f * p->spd; break;
    case R_DL: a = (0.035f + 0.002f * r) * (0.9f + lv * 0.03f) * (m.c->diff == 4 ? 1.08f : 1.0f); break;
    default: a = (0.065f + 0.035f + 0.002f * r) * (0.88f + lv * 0.025f) * (m.c->diff == 4 ? 1.12f : 1.0f); break;
  }
  p->accel = a * 0.5f;
  if (off && si >= 0 && role >= R_RB && role <= R_TE) {
    p->stiff = (uint8_t)(rn(2) + (p->str >= 6) + (rn(10) < (int)p->str));
    p->jumps = (uint8_t)(rn(2) + (rn(10) < (int)p->spd));
  } else if (off && role == R_RB) {
    p->stiff = (uint8_t)rn(2);
  }
  return p;
}

static Man *carrier(void) { return m.carrier >= 0 ? &m.men[m.carrier] : NULL; }

/* routes are in the original's units, forward and toward the middle */
static const uint8_t WR_ROUTES[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
static const uint8_t BACK_ROUTES[] = {13, 14, 15};

static void setup_play(void) {
  m.nmen = 0;
  m.carrier = -1;
  memset(&m.ball, 0, sizeof m.ball);
  float x0 = YARD_X(m.los), mid = FIELD_MID;
  if (x0 > GOAL_OPP - 12) x0 = GOAL_OPP - 12;
  /* offense: QB, RB, 3 WR, TE, 5 OL */
  m.qb = m.nmen;
  add_man(R_QB, true, x0 - 12, mid, 0)->ball = 1;
  Man *rb = add_man(R_RB, true, x0 - 30, mid + (rn(2) ? 8 : -8), 0);
  rb->route = BACK_ROUTES[rn(3)];
  rb->rsign = rb->y < mid ? 1 : -1;
  static const float WY[3] = {-58, 58, -34};
  for (int i = 0; i < 3; i++) {
    Man *w = add_man(R_WR, true, x0 - (i == 2 ? 8 : 4), mid + WY[i], i);
    w->route = WR_ROUTES[rn(13)];
    w->rsign = WY[i] < 0 ? 1 : -1;
  }
  Man *te = add_man(R_TE, true, x0 - 6, mid + 32, 0);
  te->route = WR_ROUTES[3 + rn(10)];
  te->rsign = -1;
  for (int i = 0; i < 5; i++) add_man(R_OL, true, x0 - 5, mid - 22 + i * 11, i < 3 ? i : 0);
  /* defense: 4 DL, 3 LB, 2 CB, 2 S */
  int dl0 = m.nmen;
  for (int i = 0; i < 4; i++) add_man(R_DL, false, x0 + 7, mid - 18 + i * 12, 0);
  for (int i = 0; i < 3; i++) add_man(R_LB, false, x0 + 30, mid - 30 + i * 30, 0);
  add_man(R_DB, false, x0 + 22, mid + WY[0], 0)->cover = 2;
  add_man(R_DB, false, x0 + 22, mid + WY[1], 0)->cover = 3;
  add_man(R_DB, false, x0 + 70, mid - 36, 0)->cover = 4;
  add_man(R_DB, false, x0 + 70, mid + 36, 0)->cover = 5;
  m.men[dl0 + 4].cover = 4; /* linebackers: slot, back, the tight end */
  m.men[dl0 + 5].cover = 1;
  m.men[dl0 + 6].cover = 5;
  for (int i = 0; i < 5; i++) { /* each lineman takes a rusher, the fifth the middle linebacker */
    Man *ol = &m.men[6 + i];
    ol->foe = (int8_t)(dl0 + (i < 4 ? i : 5));
  }
  for (int i = 0; i < 4; i++) {
    Man *d = &m.men[dl0 + i];
    float olstr = m.men[6 + i].str;
    d->hold = (int16_t)(60 * (2.2f + (olstr - (float)level()) * 0.12f) + rn(40));
  }
  for (int i = 0; i < m.nmen; i++) m.men[i].anim = A_STAND;
  m.ball.x = m.men[m.qb].x;
  m.ball.y = m.men[m.qb].y;
  m.phase = PH_PRESNAP;
  m.t = 0;
  m.aimx = x0 + 90;
  m.aimy = mid;
  m.aimv = 0;
}

static void start_drive(float yard) {
  m.los = clampf(yard, 1, 99);
  m.down = 1;
  m.first = fminf(100, m.los + 10);
  m.two_pt = m.pat = false;
  m.is_return = false;
  m.opp_ball_next = false;
  m.next_los = 0;
  setup_play();
}

static void start_return(float land_yard, bool is_punt) {
  m.nmen = 0;
  m.carrier = 0;
  m.is_return = true;
  m.two_pt = m.pat = false;
  m.opp_ball_next = false;
  m.next_los = 0;
  m.los = clampf(land_yard, 2, 35);
  m.down = 1;
  m.first = fminf(100, m.los + 10);
  memset(&m.ball, 0, sizeof m.ball);
  float rx = YARD_X(m.los), mid = FIELD_MID;
  /* Returner (best RB or WR star) */
  Man *ret = add_man(R_RB, true, rx, mid, 0);
  ret->ball = 1;
  ret->anim = A_RUN;
  m.qb = 0;
  m.target = -1;
  /* 6 return blockers ahead */
  for (int i = 0; i < 6; i++) {
    float bx = rx + 35 + (i % 3) * 18;
    float by = mid - 50 + i * 20;
    Man *bl = add_man(R_OL, true, bx, by, i < 3 ? i : 0);
    bl->anim = A_RUN;
  }
  /* 8 coverage defenders charging downfield */
  int d0 = m.nmen;
  for (int i = 0; i < 8; i++) {
    float dx = fminf(GOAL_OPP - 20, rx + (is_punt ? 120 : 190) + (i & 1) * 26);
    float dy = FIELD_T + 14 + i * 20;
    Man *df = add_man(R_DB, false, dx, dy, 0);
    df->anim = A_RUN;
  }
  for (int i = 0; i < 6; i++) m.men[1 + i].foe = (int8_t)(d0 + i);
  m.ball.x = ret->x;
  m.ball.y = ret->y;
  m.phase = PH_RUN;
  m.t = 0;
  m.clock_run = true;
  say(is_punt ? "Punt Return" : "Kick Return", NULL, 55);
}

/* tests: a fresh play from a spot */
void game_spot(float yard, int down) {
  start_drive(yard);
  m.down = down;
}

/* ------------------------------------------------------------------ the clock */
static void end_quarter(void);

static void tick_clock(void) {
  if (++m.clock_sub < STEP_SEC) return;
  m.clock_sub = 0;
  if (m.clock > 0) m.clock--;
}

/* ------------------------------------------------------------------ the other team's drive */
static const char *const COMM_RUN[] = {"They run the ball", "They keep it on the ground", "The running back takes it"};
static const char *const COMM_PASS[] = {"They go for the pass", "They throw the ball", "It's a passing play"};

static const char *def_star_name(int *idx) {
  static char nm[32];
  int best = -1;
  for (int i = 0; i < m.c->nroster; i++) {
    const Star *s = &m.c->roster[i];
    if (s->pos < POS_DL || s->pos > POS_DB || s->injury) continue;
    if (best < 0 || rn(2)) best = i;
  }
  *idx = best;
  if (best < 0) return NULL;
  char n[26];
  star_name(&m.c->roster[best], n, sizeof n);
  snprintf(nm, sizeof nm, "[%s] %s", POS_TLA[m.c->roster[best].pos], n);
  return nm;
}

static void comm(const char *s) {
  if (m.ncomm == 4) {
    memmove(m.comm[0], m.comm[1], sizeof m.comm[0] * 3);
    m.ncomm = 3;
  }
  snprintf(m.comm[m.ncomm++], sizeof m.comm[0], "%s", s);
}

static void start_opp_drive(int their_yard) {
  m.phase = PH_OPP;
  m.t = 0;
  m.ncomm = 0;
  m.sim_step = 0;
  m.sim_yard = clampi(their_yard, 1, 99);
  m.sim_plays = 2 + rn(3);
  /* how the drive ends: their offense against your defense */
  int off = league_off(m.c, m.opp), def = league_def(m.c, m.c->team), lv = level();
  int r = rn(100) - (off - def) * 5 - (lv - 5) * 5 - (m.c->diff == 4 ? 8 : 0);
  m.sim_end = r < 26 ? 0 : r < 44 ? 1 : r < 58 ? 3 : 2; /* 0 TD, 1 FG, 2 punt, 3 turnover */
  char b[40];
  const char *tla = RB_TEAMS[m.opp].tla;
  if (m.sim_yard > 80) snprintf(b, sizeof b, "%s in the red zone", tla);
  else if (m.sim_yard > 50) snprintf(b, sizeof b, "%s on the %d", tla, 100 - m.sim_yard);
  else if (m.sim_yard == 50) snprintf(b, sizeof b, "%s at midfield", tla);
  else snprintf(b, sizeof b, "%s on their own %d", tla, m.sim_yard);
  comm(b);
  m.clock_run = false;
}


static void opp_step(bool skip) {
  if (!skip && ++m.t < 95) return;
  m.t = 0;
  char b[56];
  const char *tla = RB_TEAMS[m.opp].tla;
  if (m.sim_step < m.sim_plays) {
    comm(rn(2) ? COMM_RUN[rn(3)] : COMM_PASS[rn(3)]);
    int target = m.sim_end == 0 ? 100 : m.sim_end == 1 ? 72 : 55;
    int left = target - m.sim_yard, steps = m.sim_plays - m.sim_step;
    m.sim_yard = clampi(m.sim_yard + left / (steps ? steps : 1) + rn(5) - 2, 1, 99);
    m.clock -= 15 + rn(12);
    m.sim_step++;
    if (m.clock <= 0) {
      m.clock = 0;
      m.sim_step = m.sim_plays + 1;
      comm("End of quarter");
      return;
    }
    if (m.sim_step < m.sim_plays || m.sim_end != 0) {
      if (m.sim_yard > 80) snprintf(b, sizeof b, "%s in the red zone", tla);
      else if (m.sim_yard > 50) snprintf(b, sizeof b, "%s on the %d", tla, 100 - m.sim_yard);
      else if (m.sim_yard == 50) snprintf(b, sizeof b, "%s has it in midfield", tla);
      else snprintf(b, sizeof b, "%s on their own %d", tla, m.sim_yard);
      comm(b);
    }
  } else if (m.sim_step == m.sim_plays) {
    int idx;
    const char *who;
    m.sim_step++;
    switch (m.sim_end) {
      case 0:
        snprintf(b, sizeof b, "%s score!", tla);
        comm(b);
        m.score[1] += 6;
        m.qs[1][clampi(m.quarter - 1, 0, 4)] += 6;
        if (rn(100) < 94) { m.score[1]++; m.qs[1][clampi(m.quarter - 1, 0, 4)]++; comm("Point after... Scored!"); }
        else comm("Point after... Missed!");
        break;
      case 1:
        snprintf(b, sizeof b, "%s with a %d yard field goal", tla, 117 - m.sim_yard);
        comm(b);
        if (rn(100) < 85) { m.score[1] += 3; m.qs[1][clampi(m.quarter - 1, 0, 4)] += 3; comm("Scored!"); }
        else comm("Missed!");
        break;
      case 3:
        who = def_star_name(&idx);
        if (who) {
          snprintf(b, sizeof b, rn(2) ? "%s intercepts!" : "%s forces fumble!", who);
          if (idx >= 0) m.gs.tackles[idx]++, m.gs.played[idx] = 1;
        } else {
          snprintf(b, sizeof b, rn(2) ? "Interception!" : "It's a fumble!");
        }
        comm(b);
        break;
      default:
        who = def_star_name(&idx);
        if (who) {
          snprintf(b, sizeof b, "%s makes the stop!", who);
          comm(b);
          if (idx >= 0) m.gs.tackles[idx]++, m.gs.played[idx] = 1;
        }
        snprintf(b, sizeof b, "%s punt", tla);
        comm(b);
        break;
    }
    if (m.clock < 0) m.clock = 0;
  } else {
    if (m.sudden && (m.sim_end == 0 || m.sim_end == 1) && m.score[0] != m.score[1]) { m.phase = PH_OVER; return; }
    int start = m.sim_end == 3 ? clampi(100 - m.sim_yard, 10, 70) : m.sim_end == 2 ? 12 + rn(18) : 6 + rn(10);
    if (m.clock <= 0) {
      m.next_los = m.sim_end == 3 ? start : 25;
      m.opp_ball_next = false;
      end_quarter();
      return;
    }
    if (m.sim_end == 2) start_return((float)start, true);       /* punt return! */
    else if (m.sim_end == 0 || m.sim_end == 1) start_return((float)start, false); /* kickoff return! */
    else start_drive((float)start);                             /* turnover spot */
  }
}

/* ------------------------------------------------------------------ quarters */
static void end_quarter(void) {
  if (m.quarter == 4 && m.score[0] != m.score[1]) { m.phase = PH_OVER; return; }
  if (m.quarter >= 5) {
    bool playoff = m.c->week > 18;
    if (!playoff || m.score[0] != m.score[1]) { m.phase = PH_OVER; return; }
  }
  m.phase = PH_BREAK;
  m.t = 0;
}

static void after_break(void) {
  int q = m.quarter;
  m.quarter = q < 5 ? q + 1 : 5;
  m.clock = m.c->qtr * 60;
  m.clock_sub = 0;
  m.clock_run = false;
  if (m.quarter == 3) { /* whoever deferred receives the second half kickoff */
    m.timeouts = m.c->year == 1 ? 0 : clampi(2 + (m.c->qtr > 2), 2, 3);
    m.audibles = -1;
    if (m.receive_2nd) start_return((float)(6 + rn(10)), false);
    else start_opp_drive(25);
    return;
  }
  if (m.quarter == 5) {
    m.sudden = true;
    start_drive(25);
    return;
  }
  if (m.opp_ball_next) start_opp_drive(100 - m.next_los);
  else if (m.phase == PH_BREAK) {
    float l = m.next_los ? (float)m.next_los : m.los;
    float f = m.first;
    int d = m.down;
    start_drive(l);
    if (m.next_los == 0) { m.first = f; m.down = d; }
  }
}

/* ------------------------------------------------------------------ the end of a play */
static void score_us(int pts) {
  m.score[0] += pts;
  m.qs[0][clampi(m.quarter - 1, 0, 4)] += pts;
}

static void credit(int role_idx, int yds, int td) {
  Man *p = &m.men[role_idx];
  if (!p->star) return;
  int i = p->star - 1;
  m.gs.yds[i] = (int16_t)(m.gs.yds[i] + yds);
  m.gs.td[i] = (uint8_t)(m.gs.td[i] + td);
}

static void after_play(void);

/* the play is dead: where, and why */
static void dead(float x, bool out, const char *why) {
  m.phase = PH_DEAD;
  m.t = 0;
  m.next_los = 0;
  m.opp_ball_next = false;
  float yard = (x - 150.0f) / 10.0f;
  m.clock_run = !out && strcmp(why, "Incomplete") != 0;
  if (m.two_pt) {
    say(yard >= 100 ? "Scored" : "Failed", NULL, 90);
    if (yard >= 100) score_us(2);
    m.two_pt = false;
    m.opp_ball_next = true;
    m.next_los = 75;
    m.offer_onside = (m.quarter == 4 && m.score[0] <= m.score[1]);
    return;
  }
  if (yard >= 100) {
    bool was_ret = m.is_return;
    m.is_return = false;
    say(was_ret ? "Return TD!" : "Touchdown", NULL, 110);
    score_us(6);
    m.tds++;
    Man *c = carrier();
    if (c) credit(m.carrier, 0, 1);
    if (c && !was_ret && c->role != R_QB && m.men[m.qb].star && m.target == m.carrier) credit(m.qb, 0, 1);
    for (int i = 0; i < m.nmen; i++)
      if (m.men[i].off && i != m.carrier && rn(3) == 0) m.men[i].anim = A_CELEB;
    if (c) c->anim = A_CELEB;
    if (m.sudden) { m.phase = PH_DEAD; m.next_los = -1; return; }
    m.choice = CH_PAT;
    return;
  }
  if (m.is_return) {
    m.is_return = false;
    m.los = clampf(yard, 10, 99);
    m.down = 1;
    m.first = fminf(100, m.los + 10);
    m.clock_run = false;
    say("Return", m.first >= 100 ? "1st & Goal" : "1st & 10", 75);
    return;
  }
  if (yard <= 0) {
    say("Safety", NULL, 100);
    m.score[1] += 2;
    m.qs[1][clampi(m.quarter - 1, 0, 4)] += 2;
    m.opp_ball_next = true;
    m.next_los = 70;
    return;
  }
  float gained = yard - m.los;
  m.los = clampf(yard, 1, 99);
  if (m.los >= m.first) {
    m.down = 1;
    m.first = fminf(100, m.los + 10);
    say(why, m.first >= 100 ? "1st & Goal" : "1st & 10", 90);
  } else if (m.down >= 4) {
    say(why, "Turnover on downs", 100);
    m.opp_ball_next = true;
    m.next_los = (int)m.los;
  } else {
    m.down++;
    char b[20];
    static const char *const D[] = {"1st", "2nd", "3rd", "4th"};
    int togo = (int)ceilf(m.first - m.los - 0.01f);
    if (m.first >= 100) snprintf(b, sizeof b, "%s & Goal", D[m.down - 1]);
    else snprintf(b, sizeof b, "%s & %d", D[m.down - 1], togo < 1 ? 1 : togo);
    say(why, b, 90);
  }
  (void)gained;
}

static void turnover(const char *why, float x) {
  m.phase = PH_DEAD;
  m.t = 0;
  say(why, "Turnover", 100);
  m.opp_ball_next = true;
  m.next_los = clampi((int)((x - 150) / 10), 1, 99);
  m.two_pt = false;
  m.clock_run = false;
}

/* what comes after the banner */
static void after_play(void) {
  m.msg_t = 0;
  if (m.next_los == -1 || (m.sudden && m.score[0] != m.score[1])) { m.phase = PH_OVER; return; }
  if (m.choice == CH_PAT && m.phase == PH_DEAD && !m.opp_ball_next) {
    m.phase = PH_CHOICE;
    m.choice_sel = 0;
    return;
  }
  if (m.clock <= 0) {
    end_quarter();
    return;
  }
  if (m.offer_onside) {
    m.offer_onside = false;
    m.choice = CH_ONSIDE;
    m.phase = PH_CHOICE;
    m.choice_sel = 0;
    return;
  }
  if (m.opp_ball_next) {
    start_opp_drive(100 - m.next_los);
    return;
  }
  setup_play();
  if (m.down == 4) {
    m.choice = CH_4TH;
    m.phase = PH_CHOICE;
    m.choice_sel = 0;
  }
}

/* ------------------------------------------------------------------ movement */
static void push(Man *p, float dx, float dy, float force) {
  float d = sqrtf(dx * dx + dy * dy);
  if (d < 0.01f) return;
  p->vx += dx / d * force * p->accel;
  p->vy += dy / d * force * p->accel * 0.75f;
}

static void seek(Man *p, float tx, float ty, float force) { push(p, tx - p->x, ty - p->y, force); }

static void move(Man *p) {
  p->vx *= FRICTION;
  p->vy *= FRICTION;
  p->x += p->vx;
  p->y += p->vy;
  p->x = clampf(p->x, 4, FIELD_W - 4);
  p->y = clampf(p->y, FIELD_T - 26, FIELD_B + 20);
  float sp = fabsf(p->vx) + fabsf(p->vy);
  if (p->anim == A_RUN || p->anim == A_STAND) p->anim = sp > 0.25f ? A_RUN : A_STAND;
  if (sp > 0.05f && p->anim != A_DIVE) p->flip = p->vx < -0.1f ? 1 : p->vx > 0.1f ? 0 : p->flip;
  p->t++;
}

static float start_x[MEN], start_y[MEN];

static void routes(void) {
  for (int i = 0; i < m.nmen; i++) {
    Man *p = &m.men[i];
    if (!p->off || p->role < R_RB || p->role > R_TE || m.carrier == i || p->anim == A_DOWN) continue;
    if (m.ball.flying && !m.ball.kicked && i == m.target) {
      seek(p, m.ball.tx, m.ball.ty, 1.2f);
      move(p);
      continue;
    }
    const RouteDef *r = &RB_ROUTES[p->route % ROUTE_COUNT];
    if (p->rpt < r->n) {
      float tx = start_x[i] + r->p[p->rpt].x * 0.5f, ty = start_y[i] + r->p[p->rpt].y * 0.5f * p->rsign;
      ty = clampf(ty, FIELD_T + 6, FIELD_B - 6);
      if (dist(p->x, p->y, tx, ty) < 6) p->rpt++;
      seek(p, tx, ty, 1);
    } else {
      push(p, 1, 0, 0.6f); /* keep going, then settle */
    }
    move(p);
  }
}

static void blockers(void) {
  bool run = m.phase == PH_RUN || m.phase == PH_HANDOFF;
  for (int i = 0; i < m.nmen; i++) {
    Man *p = &m.men[i];
    if (!p->off || p->role != R_OL) continue;
    if (p->foe >= 0) {
      Man *d = &m.men[p->foe];
      if (d->role == R_LB) { /* on a run he climbs to the linebacker and holds him a moment */
        if (run && d->hold == 0 && !p->rpt) { /* rpt: he has had his block */
          seek(p, d->x - 7, d->y, 1);
          if (dist(p->x, p->y, d->x, d->y) < 10) d->hold = (int16_t)(30 + rn(50) - level() * 2), p->rpt = 1;
        } else if (d->hold > 0) {
          seek(p, d->x - 7, d->y, 1);
        }
      } else if (d->hold > 0) {
        seek(p, d->x - 7, d->y, 1);
      }
    }
    move(p);
  }
}

/* the handoff: run blocks hold for less time than pass blocks */
static void run_blocks(void) {
  for (int i = 0; i < m.nmen; i++) {
    Man *d = &m.men[i];
    if (!d->off && d->role == R_DL && d->hold > 0) d->hold = (int16_t)(40 + rn(60) - level() * 3);
    if (!d->off && d->role == R_LB && rn(100) < (d->cover == 1 ? 75 : 35) - level() * 3) d->hold = (int16_t)(40 + rn(50));
  }
  for (int i = 0; i < m.nmen; i++)
    if (m.men[i].role == R_OL) m.men[i].rpt = 1;
}

/* the defense: rushers, cover men, then everyone at the ball */
static void defense(bool pocket) {
  Man *c = carrier();
  for (int i = 0; i < m.nmen; i++) {
    Man *d = &m.men[i];
    if (d->off) continue;
    if (d->anim == A_DOWN || d->anim == A_FALL) {
      if (++d->t > 90) { d->anim = A_STAND; d->t = 0; }
      move(d);
      continue;
    }
    if (d->anim == A_DIVE) {
      if (++d->t > 22) { d->anim = A_DOWN; d->t = 0; }
      d->x += d->vx;
      d->y += d->vy;
      d->vx *= 0.92f;
      d->vy *= 0.92f;
      continue;
    }
    float tx, ty, f = 1;
    bool air = m.ball.flying && !m.ball.kicked;
    if (air && d->role != R_DL && m.t > 12 - level() / 2 && dist(d->x, d->y, m.ball.tx, m.ball.ty) < 70) {
      tx = m.ball.tx; /* he reads the throw */
      ty = m.ball.ty;
    } else if (air && d->cover >= 0) {
      Man *w = &m.men[d->cover];
      tx = w->x + 4;
      ty = w->y;
    } else if (air) {
      tx = d->x;
      ty = d->y;
    } else if (c && !pocket && d->role != R_DL && m.phase == PH_RUN && m.target < 0 && m.t < 16 - level()) {
      tx = d->x; /* reading the run */
      ty = c->y;
      f = 0.6f;
    } else if (c && (!pocket || d->role == R_DL)) {
      if (d->hold > 0) { /* held up by a lineman */
        d->hold--;
        tx = d->x - 2;
        ty = d->y;
        f = 0.15f;
      } else { /* a pursuit angle: where he will be */
        float lead = clampf(dist(d->x, d->y, c->x, c->y) * 0.9f, 8, 45);
        tx = c->x + c->vx * lead;
        ty = c->y + c->vy * lead;
      }
    } else if (d->cover >= 0) {
      Man *w = &m.men[d->cover];
      tx = w->x + 4;
      if (d->role == R_LB && tx < YARD_X(m.los) + 20) tx = YARD_X(m.los) + 20; /* he keeps his depth */
      ty = w->y;
    } else {
      tx = d->x;
      ty = d->y;
    }
    seek(d, tx, ty, f);
    move(d);
    if (!c || m.phase == PH_DEAD) continue;
    float dd = dist(d->x, d->y, c->x, c->y);
    if (!pocket && d->hold <= 0 && dd < 22 && dd > 9 && rn(100) < 2 + level() / 3) { /* a diving tackle */
      d->anim = A_DIVE;
      d->t = 0;
      float lx = c->x + c->vx * 10 - d->x, ly = c->y + c->vy * 10 - d->y, ld = sqrtf(lx * lx + ly * ly) + 0.01f;
      d->vx = lx / ld * 2.6f;
      d->vy = ly / ld * 2.6f;
      d->flip = d->vx < 0;
    }
  }
}

/* a defender reaches the ball carrier */
static bool contact(void) {
  Man *c = carrier();
  if (!c || m.phase == PH_DEAD) return false;
  for (int i = 0; i < m.nmen; i++) {
    Man *d = &m.men[i];
    if (d->off || d->anim == A_DOWN || d->anim == A_FALL) continue;
    if (d->hold > 0 && m.phase == PH_RUN) continue; /* busy with his blocker */
    float dd = dist(d->x, d->y, c->x, c->y);
    if (dd > 6.5f) continue;
    if (c->anim == A_JUMP) continue;
    bool diving = d->anim == A_DIVE;
    if (c->hold > 0) { d->anim = A_FALL; d->t = 0; continue; } /* juked */
    if (!diving && c->stiff && rf() < 0.25f + c->str * 0.05f) {
      c->stiff--;
      c->anim = A_STIFF;
      c->t = 0;
      d->anim = A_FALL;
      d->t = 0;
      d->vx = 1.5f;
      say("Stiff Arm!", NULL, 40);
      continue;
    }
    if (diving && c->jumps && rf() < 0.3f + c->spd * 0.04f) {
      c->jumps--;
      c->anim = A_JUMP;
      c->t = 0;
      continue;
    }
    if (!diving && d->t > 0 && rf() < 0.08f + c->str * 0.025f - level() * 0.01f) { /* broken tackle */
      d->anim = A_FALL;
      d->t = 0;
      c->vx *= 0.6f;
      continue;
    }
    /* tackled: a tired carrier who doesn't dive may fumble */
    float fum = 0.012f;
    if (c->star) {
      const Star *s = &m.c->roster[c->star - 1];
      if (s->cond < 50) fum += 0.02f;
      fum -= s->at[AT_SKL] * 0.0008f;
    }
    c->anim = A_FALL;
    c->t = 0;
    d->anim = A_FALL;
    d->t = 0;
    if (rf() < fum && m.phase == PH_RUN) {
      if (c->star) m.gs.bad[c->star - 1]++;
      turnover("Fumble", c->x);
      return true;
    }
    return true;
  }
  return false;
}

/* ------------------------------------------------------------------ passing */
static float qb_arm(void) { return m.men[m.qb].str; }
static float qb_acc(void) { return m.men[m.qb].skl; }
static float throw_range(bool bullet) { return (130 + qb_arm() * 22) * (bullet ? 0.72f : 1.0f); }

static void throw_ball(bool bullet) {
  Man *q = &m.men[m.qb];
  float dx = m.aimx - q->x, dy = m.aimy - q->y, d = sqrtf(dx * dx + dy * dy);
  float range = throw_range(bullet);
  if (d > range) { dx *= range / d; dy *= range / d; d = range; }
  /* accuracy: a less accurate arm spreads the throw */
  float spread = (11.0f - qb_acc()) * (bullet ? 1.6f : 1.1f) * (0.4f + d / 300.0f);
  float ang = rf() * 6.2832f, r = rf() * spread;
  Ball *b = &m.ball;
  b->sx = q->x + 4;
  b->sy = q->y - 1;
  b->tx = q->x + dx + cosf(ang) * r;
  b->ty = q->y + dy + sinf(ang) * r * 0.75f;
  b->peak = bullet ? 6 + d * 0.06f : 10 + d * 0.22f;
  b->dur = (int16_t)(d / (bullet ? 5.2f : 3.4f) + 6);
  b->t = 0;
  b->flying = 1;
  b->bullet = bullet;
  q->ball = 0;
  q->anim = A_THROW;
  q->t = 0;
  m.carrier = -1;
  m.pass_att++;
  /* the receiver nearest the landing spot runs to it */
  float best = 1e9f;
  m.target = -1;
  for (int i = 0; i < m.nmen; i++) {
    Man *p = &m.men[i];
    if (!p->off || p->role < R_RB || p->role > R_TE) continue;
    float e = dist(p->x, p->y, b->tx, b->ty);
    if (e < best) { best = e; m.target = i; }
  }
  m.phase = PH_AIR;
  m.t = 0;
}

static void catch_or_not(void) {
  Ball *b = &m.ball;
  int rec = -1, dfn = -1;
  float rd = 1e9f, dd = 1e9f;
  for (int i = 0; i < m.nmen; i++) {
    Man *p = &m.men[i];
    if (p->anim == A_DOWN || p->anim == A_FALL || p->role == R_OL || p->role == R_QB) continue;
    float e = dist(p->x, p->y, b->x, b->y);
    if (p->off && e < rd) { rd = e; rec = i; }
    if (!p->off && e < dd) { dd = e; dfn = i; }
  }
  float reach = rec >= 0 ? 8 + m.men[rec].skl * 0.6f : 0;
  bool rec_ok = rec >= 0 && rd < reach;
  bool def_ok = dfn >= 0 && dd < 7 + level() * 0.3f;
  if (def_ok && (!rec_ok || dd < rd)) {
    if (rf() < 0.15f + level() * 0.02f) {
      m.ints++;
      if (m.men[m.qb].star) m.gs.bad[m.men[m.qb].star - 1]++;
      b->flying = 0;
      m.men[dfn].ball = 1;
      turnover("Interception", m.men[dfn].x);
      return;
    }
    if (!rec_ok || rf() < 0.5f) {
      b->flying = 0;
      dead(YARD_X(m.los), true, "Tipped");
      m.clock_run = false;
      return;
    }
  }
  if (rec_ok) {
    Man *r = &m.men[rec];
    float p = 0.62f + r->skl * 0.035f - (b->bullet ? 0.05f : 0) - (def_ok ? 0.2f : 0);
    if (m.weather == WX_RAIN) p -= 0.05f;
    if (rf() < p) {
      b->flying = 0;
      m.carrier = rec;
      r->ball = 1;
      r->anim = rd > 9 && r->skl >= 6 ? A_JUMP : A_RUN;
      r->t = 0;
      m.target = rec;
      m.pass_cmp++;
      m.phase = PH_RUN;
      m.t = 0;
      say("Caught", NULL, 35);
      return;
    }
    b->flying = 0;
    dead(YARD_X(m.los), true, "Dropped");
    m.clock_run = false;
    return;
  }
}

/* ------------------------------------------------------------------ kicking */
static int kick_distance(void) { return (int)(100 - m.los) + 17; }

static void start_kick(bool pat) {
  m.pat = pat;
  if (pat) m.los = 85;
  setup_play();
  /* the kicker and the holder, seven yards back */
  Man *k = &m.men[m.qb];
  k->role = R_K;
  k->anim = A_STAND;
  int ki = game_star_index(R_K, 0);
  float kx = YARD_X(m.los) - 70;
  k->x = kx - 10;
  k->y = FIELD_MID + 6;
  k->ball = 0;
  if (ki >= 0) { k->star = (uint8_t)(ki + 1); k->str = m.c->roster[ki].at[AT_STR]; k->skl = m.c->roster[ki].at[AT_SKL]; }
  else { k->star = 0; k->str = k->skl = 4; }
  Man *h = &m.men[1];
  h->role = R_HOLD;
  h->x = kx + 2;
  h->y = FIELD_MID;
  h->anim = A_PLACE;
  for (int i = 2; i < 6; i++) { m.men[i].x = YARD_X(m.los) - 6; m.men[i].y = FIELD_MID - 30 + i * 12; }
  m.ball.x = kx;
  m.ball.y = FIELD_MID;
  m.kick_dist = kick_distance();
  m.kpow = 0;
  m.kdir = 0;
  m.kdv = 1;
  m.phase = PH_KICK_POWER;
  m.t = 0;
}

/* where the kick crosses the end line, and if it's good */
static void kick(void) {
  Man *k = &m.men[m.qb];
  Ball *b = &m.ball;
  float range = (38 + k->str * 2.6f) * (0.45f + 0.55f * m.kpow);
  static const int8_t WX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, WY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
  float wind_side = (float)m.wind * WY[m.wind_dir] * 0.25f, wind_long = (float)m.wind * WX[m.wind_dir] * 0.25f;
  float dist_yd = (float)m.kick_dist;
  float off = m.kdir * 46 + wind_side * dist_yd * 0.12f; /* px from the middle at the posts */
  b->sx = b->x;
  b->sy = b->y;
  b->tx = 1253;
  b->ty = FIELD_MID + off;
  float reach = range + wind_long;
  b->peak = 36 + 30 * m.kpow;
  b->dur = (int16_t)((b->tx - b->sx) / 5.5f);
  if (reach < dist_yd) { /* short: it lands before the posts */
    b->tx = b->sx + (b->tx - b->sx) * reach / dist_yd;
    b->ty = b->sy + (b->ty - b->sy) * reach / dist_yd;
    b->dur = (int16_t)((b->tx - b->sx) / 5.5f);
    m.kick_result = reach > dist_yd - 4 ? 3 : 2; /* too low, short */
  } else if (fabsf(off) <= 15) {
    m.kick_result = 0;
  } else {
    m.kick_result = fabsf(off) <= 18 ? 4 : 1; /* doink, wide */
  }
  b->t = 0;
  b->flying = 1;
  b->kicked = 1;
  k->anim = A_KICK;
  k->t = 0;
  m.phase = PH_KICK_FLIGHT;
  m.t = 0;
}

static void kick_done(void) {
  static const char *const R[] = {"It's good", "No good", "No good", "Too Low", "Doink"};
  int r = m.kick_result;
  m.phase = PH_DEAD;
  m.t = 0;
  m.choice = -1;
  m.opp_ball_next = true;
  m.next_los = 75;
  m.clock_run = false;
  if (r == 0) {
    score_us(m.pat ? 1 : 3);
    int ki = game_star_index(R_K, 0);
    if (ki >= 0 && !m.pat) m.gs.yds[ki] = (int16_t)(m.gs.yds[ki] + m.kick_dist);
    if (m.sudden) m.next_los = -1;
    else if (m.quarter == 4 && m.score[0] <= m.score[1]) m.offer_onside = true;
  } else if (!m.pat) {
    m.next_los = clampi((int)m.los - 7, 20, 99); /* a missed field goal gives them the ball at the spot */
  } else if (m.quarter == 4 && m.score[0] <= m.score[1]) {
    m.offer_onside = true;
  }
  say(m.pat ? "Point After" : "Field Goal", R[r], 100);
  m.pat = false;
}

int game_onside_chance(void) {
  int ki = game_star_index(R_K, 0);
  return 14 + (ki >= 0 ? m.c->roster[ki].at[AT_SKL] : 2);
}

/* ------------------------------------------------------------------ the match */
void game_start(Career *c) {
  memset(&m, 0, sizeof m);
  m.c = c;
  m.rng = c->seed ^ (uint32_t)(c->year * 7919 + c->week * 104729);
  m.opp = league_opponent(c, &m.home);
  if (m.opp < 0) m.opp = (c->team + 1) % TEAM_COUNT;
  /* the original's weather: none in year 1, rain and snow from the home team's Teams.txt figures */
  const TeamDef *h = &RB_TEAMS[m.home ? c->team : m.opp];
  m.wind = (uint8_t)rn(10);
  m.wind_dir = (uint8_t)rn(8);
  if (c->diff == 1) m.wind = (uint8_t)clampi(rn(16), 0, 9);
  if (level() > 5) m.wind = (uint8_t)rn(6);
  if (c->year > 1 && h->roof != 1) {
    if (c->week < 12) { if (rn(200) < h->rain) m.weather = WX_RAIN; }
    else if (c->week <= 18) {
      if (rn(200) < h->rain) m.weather = WX_RAIN;
      else if (1 + rn(150) < h->snow) m.weather = WX_SNOW;
    } else {
      if (1 + rn(100) < h->snow) m.weather = WX_SNOW;
      else if (rn(200) < h->rain) m.weather = WX_RAIN;
    }
    if (m.weather == WX_SNOW) m.wind = 0;
  }
  if (h->roof == 1) m.wind = 0;
  make_uniforms();
  m.quarter = 1;
  m.clock = c->qtr * 60;
  m.timeouts = c->year == 1 ? 0 : clampi(2 + (c->qtr > 2), 2, 3);
  m.audibles = -1;
  for (int i = 0; i < c->nroster; i++) m.gs.played[i] = !c->roster[i].injury && !(c->roster[i].flags & PF_RESTING);
  /* 50/50 coin toss: winner chooses Receive or Defer */
  if (rn(2) == 0) {
    start_drive(25);
    m.phase = PH_CHOICE;
    m.choice = CH_TOSS;
    m.choice_sel = 0;
  } else {
    /* Opponent won the toss: 60% defer (we receive), 40% receive */
    if (rn(10) < 6) {
      m.receive_2nd = false;
      start_return((float)(6 + rn(10)), false);
      say("Toss Lost", "Opp deferred", 80);
    } else {
      m.receive_2nd = true;
      start_opp_drive(25);
      char tb[40];
      snprintf(tb, sizeof tb, "%s won toss and receive", RB_TEAMS[m.opp].tla);
      comm(tb);
    }
  }
  m.camx = YARD_X(25) - 128;
  m.camy = 18;
}

void game_save_snap(Career *c) {
  MatchSnap *sn = &c->snap;
  memset(sn, 0, sizeof *sn);
  if (m.phase == PH_OVER) return;
  sn->active = 1;
  sn->opp = (uint8_t)m.opp;
  sn->home = m.home ? 1 : 0;
  sn->weather = m.weather;
  sn->wind = m.wind;
  sn->wind_dir = m.wind_dir;
  sn->quarter = (uint8_t)clampi(m.quarter, 1, 5);
  sn->down = (uint8_t)clampi(m.down, 1, 4);
  sn->timeouts = (uint8_t)clampi(m.timeouts, 0, 3);
  sn->audibles = (uint8_t)(m.audibles < 0 ? 255 : clampi(m.audibles, 0, 10));
  sn->los = (uint8_t)clampi((int)m.los, 1, 99);
  sn->first = (uint8_t)clampi((int)m.first, 1, 100);
  sn->opp_ball_next = (m.phase == PH_OPP || m.opp_ball_next) ? 1 : 0;
  sn->sudden = m.sudden ? 1 : 0;
  sn->receive_2nd = m.receive_2nd ? 1 : 0;
  if (m.choice == CH_PAT || m.pat || m.two_pt) {
    sn->pending = 1;
    sn->opp_ball_next = 0;
  } else if (m.choice == CH_ONSIDE || m.offer_onside) {
    sn->pending = 2;
  } else if (m.choice == CH_TOSS) {
    sn->pending = 3;
  } else if (m.phase == PH_OPP) {
    sn->pending = 4;
    sn->sim_yard = (uint8_t)clampi(m.sim_yard, 1, 99);
    sn->sim_step = (uint8_t)clampi(m.sim_step, 0, 10);
    sn->sim_plays = (uint8_t)clampi(m.sim_plays, 1, 10);
    sn->sim_end = (uint8_t)clampi(m.sim_end, 0, 3);
  } else if (m.phase == PH_BREAK) {
    sn->pending = 5;
  }
  sn->next_los = (uint8_t)clampi(m.next_los, 0, 99);
  sn->clock = (uint16_t)clampi(m.clock, 0, 600);
  sn->score[0] = (uint8_t)clampi(m.score[0], 0, 255);
  sn->score[1] = (uint8_t)clampi(m.score[1], 0, 255);
  for (int s = 0; s < 2; s++)
    for (int q = 0; q < 5; q++) sn->qs[s][q] = (uint8_t)clampi(m.qs[s][q], 0, 255);
}

bool game_resume_snap(Career *c) {
  MatchSnap *sn = &c->snap;
  if (!sn->active) return false;
  memset(&m, 0, sizeof m);
  m.c = c;
  m.rng = c->seed ^ (uint32_t)(c->year * 7919 + c->week * 104729 + sn->clock * 31 + sn->quarter);
  m.opp = sn->opp < TEAM_COUNT ? sn->opp : (c->team + 1) % TEAM_COUNT;
  m.home = sn->home != 0;
  m.weather = sn->weather <= WX_SNOW ? sn->weather : WX_CLEAR;
  m.wind = sn->wind <= 9 ? sn->wind : 0;
  m.wind_dir = sn->wind_dir & 7;
  make_uniforms();
  m.quarter = clampi(sn->quarter, 1, 5);
  m.clock = sn->clock;
  m.timeouts = clampi(sn->timeouts, 0, 3);
  m.audibles = sn->audibles == 255 ? -1 : sn->audibles;
  m.sudden = sn->sudden != 0;
  m.receive_2nd = sn->receive_2nd != 0;
  m.score[0] = sn->score[0];
  m.score[1] = sn->score[1];
  for (int s = 0; s < 2; s++)
    for (int q = 0; q < 5; q++) m.qs[s][q] = sn->qs[s][q];
  for (int i = 0; i < c->nroster; i++) m.gs.played[i] = !c->roster[i].injury && !(c->roster[i].flags & PF_RESTING);
  m.choice = -1;
  if (sn->pending == 1) {
    start_drive(98);
    m.phase = PH_CHOICE;
    m.choice = CH_PAT;
    m.choice_sel = 0;
  } else if (sn->pending == 2) {
    start_drive(35);
    m.phase = PH_CHOICE;
    m.choice = CH_ONSIDE;
    m.choice_sel = 0;
  } else if (sn->pending == 3) {
    start_drive(25);
    m.phase = PH_CHOICE;
    m.choice = CH_TOSS;
    m.choice_sel = 0;
  } else if (sn->pending == 4) {
    m.phase = PH_OPP;
    m.t = 0;
    m.ncomm = 0;
    m.sim_yard = clampi(sn->sim_yard, 1, 99);
    m.sim_step = clampi(sn->sim_step, 0, 10);
    m.sim_plays = clampi(sn->sim_plays, 1, 10);
    m.sim_end = clampi(sn->sim_end, 0, 3);
    char b[48];
    const char *tla = RB_TEAMS[m.opp].tla;
    if (m.sim_yard > 80) snprintf(b, sizeof b, "%s in the red zone", tla);
    else if (m.sim_yard > 50) snprintf(b, sizeof b, "%s on the %d", tla, 100 - m.sim_yard);
    else if (m.sim_yard == 50) snprintf(b, sizeof b, "%s at midfield", tla);
    else snprintf(b, sizeof b, "%s on their own %d", tla, m.sim_yard);
    comm(b);
    m.clock_run = false;
  } else if (sn->pending == 5) {
    m.los = (float)clampi(sn->los, 1, 99);
    m.down = clampi(sn->down, 1, 4);
    m.first = (float)clampi(sn->first, 1, 100);
    m.next_los = sn->next_los;
    m.opp_ball_next = sn->opp_ball_next != 0;
    m.phase = PH_BREAK;
    m.t = 0;
    m.clock_run = false;
  } else if (sn->opp_ball_next) {
    start_opp_drive(100 - (sn->next_los ? sn->next_los : 75));
  } else {
    start_drive((float)clampi(sn->los, 1, 99));
    m.down = clampi(sn->down, 1, 4);
    m.first = (float)clampi(sn->first, 1, 100);
    if (m.down == 4) { m.choice = CH_4TH; m.phase = PH_CHOICE; m.choice_sel = 0; }
  }
  m.camx = clampf(YARD_X(m.los) - 128, 0, FIELD_W - 320);
  m.camy = 18;
  return true;
}

bool game_over(void) { return m.phase == PH_OVER; }

static void camera(void) {
  float fx, fy;
  Man *c = carrier();
  if (m.ball.flying) { fx = m.ball.x; fy = m.ball.y; }
  else if (c) { fx = c->x; fy = c->y; }
  else { fx = m.ball.x; fy = m.ball.y; }
  float tx = fx - 128;
  if (m.phase == PH_DROPBACK) tx = (m.men[m.qb].x + m.aimx) * 0.5f - 160;
  if (m.phase == PH_PRESNAP || m.phase == PH_CHOICE) tx = YARD_X(m.los) - 128;
  if (m.phase == PH_KICK_POWER || m.phase == PH_KICK_DIR) tx = fx - 100;
  if (m.phase == PH_KICK_FLIGHT) tx = fx - 160;
  tx = clampf(tx, 0, FIELD_W - 320);
  float ty = clampf(fy - 132, 0, ROOM_H - 240);
  float k = m.phase == PH_PRESNAP ? 0.2f : 0.1f;
  m.camx += (tx - m.camx) * k;
  m.camy += (ty - m.camy) * k;
}

static bool pressed(uint32_t k, uint32_t prev, uint32_t bit) { return (k & bit) && !(prev & bit); }

void game_step(uint32_t keys, uint32_t prev) {
  m.tick++;
  if (m.msg_t > 0) m.msg_t--;
  bool ok = pressed(keys, prev, KB_OK), sh = pressed(keys, prev, KB_SHIFT);
  bool al = pressed(keys, prev, KB_ALPHA), tool = pressed(keys, prev, KB_TOOL);
  bool up = pressed(keys, prev, KB_UP), dn = pressed(keys, prev, KB_DOWN);
  bool lt = pressed(keys, prev, KB_LEFT), rt = pressed(keys, prev, KB_RIGHT);
  Man *q = &m.men[m.qb];

  switch (m.phase) {
    case PH_PRESNAP:
      m.t++;
      if (m.clock_run && m.runoff < 15 * STEP_SEC) { tick_clock(); m.runoff++; }
      if (m.clock <= 0 && m.clock_run) { m.clock_run = false; end_quarter(); break; }
      if (tool && m.clock_run && m.timeouts > 0) {
        m.timeouts--;
        m.clock_run = false;
        say("Time Out", NULL, 60);
      }
      if (al && !m.two_pt && m.audibles != 0) {
        if (m.audibles < 0) {
          const Star *s = league_star_at(m.c, POS_QB);
          m.audibles = s ? clampi(1 + s->at[AT_SKL] / 4, 1, 3) : (m.c->year > 1 ? 1 : 0);
        }
        if (m.audibles > 0) {
          m.audibles--;
          setup_play();
          say("Audible", NULL, 45);
        }
      }
      if (ok || sh) {
        for (int i = 0; i < m.nmen; i++) { start_x[i] = m.men[i].x; start_y[i] = m.men[i].y; }
        m.clock_run = true;
        m.runoff = 0;
        if (sh) { m.phase = PH_HANDOFF; q->anim = A_HANDOFF; run_blocks(); }
        else { m.phase = PH_DROPBACK; q->anim = A_AIM; }
        q->t = 0;
        m.t = 0;
        m.target = -1;
      }
      break;

    case PH_DROPBACK: {
      m.t++;
      tick_clock();
      /* the quarterback drops back, then sets */
      if (m.t < 30) q->x -= 1.0f, q->t++;
      q->anim = A_AIM;
      float sp = m.aimv = fminf(m.aimv + 0.12f, 4.5f);
      bool held = false;
      if (keys & KB_UP) { m.aimy -= sp * 0.75f; held = true; }
      if (keys & KB_DOWN) { m.aimy += sp * 0.75f; held = true; }
      if (keys & KB_LEFT) { m.aimx -= sp; held = true; }
      if (keys & KB_RIGHT) { m.aimx += sp; held = true; }
      if (!held) m.aimv = 1.2f;
      m.aimy = clampf(m.aimy, FIELD_T - 10, FIELD_B + 10);
      m.aimx = clampf(m.aimx, q->x - 60, q->x + throw_range(false));
      bool back = m.aimx < q->x - 6;
      if ((ok || sh) && back) { /* aiming behind him: he runs it himself */
        m.carrier = m.qb;
        q->ball = 1;
        q->anim = A_RUN;
        m.phase = PH_RUN;
        m.t = 0;
        say("Scramble", NULL, 30);
      } else if ((ok || sh) && m.t > 8) {
        throw_ball(sh);
      }
      if (m.phase == PH_DROPBACK) {
        m.carrier = m.qb;
        routes();
        blockers();
        defense(true);
        m.ball.x = q->x;
        m.ball.y = q->y;
        if (contact()) {
          m.sacks++;
          if (q->star) m.gs.bad[q->star - 1]++;
          dead(q->x, false, "Sacked");
        }
      }
      break;
    }

    case PH_HANDOFF: {
      m.t++;
      tick_clock();
      Man *rb = &m.men[1];
      seek(rb, q->x + 2, q->y, 1);
      move(rb);
      if (m.t > 18 || dist(rb->x, rb->y, q->x, q->y) < 6) {
        q->ball = 0;
        q->anim = A_STAND;
        rb->ball = 1;
        m.carrier = 1;
        m.phase = PH_RUN;
        m.t = 0;
      }
      blockers();
      defense(true);
      break;
    }

    case PH_AIR: {
      m.t++;
      tick_clock();
      Ball *b = &m.ball;
      b->t++;
      float s = (float)b->t / b->dur;
      b->x = b->sx + (b->tx - b->sx) * s;
      b->y = b->sy + (b->ty - b->sy) * s;
      b->z = 6 + b->peak * 4 * s * (1 - s);
      if (q->anim == A_THROW && ++q->t > 12) q->anim = A_STAND;
      routes();
      blockers();
      defense(false);
      if (s >= 1.0f) {
        catch_or_not();
        if (m.phase == PH_AIR) {
          b->flying = 0;
          dead(YARD_X(m.los), true, "Incomplete");
          m.clock_run = false;
        }
      }
      break;
    }

    case PH_RUN: {
      m.t++;
      tick_clock();
      Man *c = carrier();
      if (!c) { dead(YARD_X(m.los), false, "Dead ball"); break; }
      if (c->hold > 0) c->hold--;
      if (c->anim == A_DIVE) {
        c->x += c->vx;
        c->y += c->vy;
        c->vx *= 0.9f;
        c->vy *= 0.9f;
        if (++c->t > 20) {
          c->anim = A_DOWN;
          int yds = (int)((c->x - YARD_X(m.los)) / 10);
          credit(m.carrier, yds, 0);
          if (c->role != R_QB && m.target == m.carrier) credit(m.qb, yds, 0), m.pass_yds += yds;
          else m.rush_yds += yds;
          dead(c->x, false, "Down");
        } else if (c->x >= GOAL_OPP) {
          dead(c->x + 10, false, "Touchdown");
        }
        break;
      }
      if (c->anim == A_JUMP || c->anim == A_STIFF) { if (++c->t > 24) { c->anim = A_RUN; c->t = 0; } }
      if (c->anim == A_CELEB || c->anim == A_STAND || c->anim == A_AIM || c->anim == A_THROW) c->anim = A_RUN;
      /* the carrier runs on his own; arrows steer, left holds back */
      float ax = 1, ay = 0;
      if (keys & KB_UP) ay = -1;
      if (keys & KB_DOWN) ay = 1;
      if (keys & KB_LEFT) ax = -1;
      else if (ay != 0) ax = 0.75f;
      if (ok && c->hold <= -20) { /* juke: a quick step aside that beats a tackle */
        float dir = ay != 0 ? ay : (c->y > FIELD_MID ? -1 : 1);
        c->vy += dir * 2.6f;
        c->hold = 10;
        say("Juke", NULL, 20);
      } else if (c->hold <= 0 && c->hold > -20) {
        c->hold--;
      }
      if (sh) { /* dive forward: the play ends where he lands, and he can't fumble */
        c->anim = A_DIVE;
        c->t = 0;
        c->vx = c->vx * 0.5f + 2.6f;
        break;
      }
      push(c, ax, ay, 1);
      move(c);
      if (c->anim == A_STAND) c->anim = A_RUN;
      if (c->x >= GOAL_OPP + 2) {
        int yds = (int)(100 - m.los);
        credit(m.carrier, yds, 0);
        if (c->role != R_QB && m.target == m.carrier) credit(m.qb, yds, 0), m.pass_yds += yds;
        else m.rush_yds += yds;
        dead(c->x + 10, false, "Touchdown");
        break;
      }
      if (c->y < FIELD_T || c->y > FIELD_B) {
        int yds = (int)((c->x - YARD_X(m.los)) / 10);
        credit(m.carrier, yds, 0);
        if (c->role != R_QB && m.target == m.carrier) credit(m.qb, yds, 0), m.pass_yds += yds;
        else m.rush_yds += yds;
        dead(c->x, true, "Out of bounds");
        m.clock_run = false;
        break;
      }
      m.ball.x = c->x;
      m.ball.y = c->y;
      routes();
      blockers();
      defense(false);
      if (contact() && m.phase == PH_RUN) {
        int yds = (int)((c->x - YARD_X(m.los)) / 10);
        credit(m.carrier, yds, 0);
        if (c->role != R_QB && m.target == m.carrier) credit(m.qb, yds, 0), m.pass_yds += yds;
        else m.rush_yds += yds;
        dead(c->x, false, "Tackled");
      }
      break;
    }

    case PH_DEAD:
      m.t++;
      for (int i = 0; i < m.nmen; i++) {
        Man *p = &m.men[i];
        if (p->anim == A_FALL && ++p->t > 14) { p->anim = A_DOWN; p->t = 0; }
        if (p->anim != A_DIVE && p->anim != A_FALL && p->anim != A_DOWN) {
          p->vx *= 0.9f;
          p->vy *= 0.9f;
          p->x += p->vx;
          p->y += p->vy;
          if (p->anim == A_RUN && fabsf(p->vx) + fabsf(p->vy) < 0.2f) p->anim = A_STAND;
        }
        p->t++;
      }
      if (m.ball.kicked) break;
      if ((m.t > 100 || (ok && m.t > 20))) after_play();
      break;

    case PH_CHOICE: {
      bool fg_ok = m.choice == CH_4TH && kick_distance() <= 62;
      if (lt || rt || up || dn) m.choice_sel ^= 1;
      if (ok) {
        if (m.choice == CH_TOSS) {
          m.choice = -1;
          if (m.choice_sel == 0) {
            m.receive_2nd = false;
            start_return((float)(6 + rn(10)), false);
          } else {
            m.receive_2nd = true;
            start_opp_drive(25);
          }
        } else if (m.choice == CH_ONSIDE) {
          m.choice = -1;
          if (m.choice_sel == 1) {
            int chance = game_onside_chance();
            if (rn(100) < chance) {
              m.opp_ball_next = false;
              m.los = 45;
              m.down = 1;
              m.first = 55;
              m.phase = PH_DEAD;
              m.t = 0;
              say("Onside Kick", "Recovered!", 90);
            } else {
              m.opp_ball_next = true;
              m.next_los = 45;
              m.phase = PH_DEAD;
              m.t = 0;
              say("Onside Kick", "Failed", 90);
            }
          } else {
            m.opp_ball_next = true;
            m.next_los = 75;
            start_opp_drive(25);
          }
        } else if (m.choice == CH_PAT) {
          m.choice = -1;
          if (m.choice_sel == 0) start_kick(true);
          else { m.two_pt = true; m.los = 98; m.down = 4; m.first = 100; setup_play(); }
        } else {
          m.choice = -1;
          if (m.choice_sel == 1) { m.phase = PH_PRESNAP; }
          else if (fg_ok) start_kick(false);
          else { /* punt: forty yards or so, the other team's ball */
            m.phase = PH_DEAD;
            m.t = 0;
            m.opp_ball_next = true;
            m.next_los = clampi((int)m.los + 38 + rn(10), 80, 99);
            if (m.next_los >= 99) m.next_los = 80;
            say("Punt", NULL, 80);
          }
        }
      }
      break;
    }

    case PH_KICK_POWER:
      m.t++;
      m.kpow += m.kdv * 0.022f;
      if (m.kpow >= 1) { m.kpow = 1; m.kdv = -1; }
      if (m.kpow <= 0) { m.kpow = 0; m.kdv = 1; }
      if (ok && m.t > 10) { m.phase = PH_KICK_DIR; m.t = 0; m.kdir = -1; m.kdv = 1; }
      break;

    case PH_KICK_DIR: {
      m.t++;
      float sp = 0.045f - m.men[m.qb].skl * 0.0025f; /* accuracy slows the swing */
      m.kdir += m.kdv * sp;
      if (m.kdir >= 1) { m.kdir = 1; m.kdv = -1; }
      if (m.kdir <= -1) { m.kdir = -1; m.kdv = 1; }
      if (ok && m.t > 6) kick();
      break;
    }

    case PH_KICK_FLIGHT: {
      Ball *b = &m.ball;
      Man *k = &m.men[m.qb];
      k->t++;
      b->t++;
      float s = fminf(1, (float)b->t / b->dur);
      b->x = b->sx + (b->tx - b->sx) * s;
      b->y = b->sy + (b->ty - b->sy) * s;
      b->z = 4 + b->peak * 4 * s * (1 - s) + (m.kick_result != 2 && m.kick_result != 3 ? 30 * s : 0);
      if (s >= 1 && ++m.t > 20) { b->flying = 0; b->kicked = 0; kick_done(); }
      break;
    }

    case PH_OPP:
      opp_step(ok && m.t > 10);
      if (m.phase == PH_OPP && m.clock <= 0 && m.sim_step > m.sim_plays) { /* the drive ran out the clock */
      }
      break;

    case PH_BREAK:
      m.t++;
      if ((ok && m.t > 15) || m.t > 300) after_break();
      break;

    case PH_OVER:
      break;
  }
  if (m.phase == PH_PRESNAP || m.phase == PH_DROPBACK || m.phase == PH_RUN || m.phase == PH_AIR ||
      m.phase == PH_DEAD || m.phase == PH_HANDOFF || m.phase == PH_KICK_FLIGHT || m.phase == PH_KICK_POWER ||
      m.phase == PH_KICK_DIR || m.phase == PH_CHOICE)
    camera();
}
