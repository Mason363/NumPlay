/* Retro Bowl's league: Schedule17.txt seasons, Teams.txt ratings, the 14-team playoffs, star players and staff. */
#include <stdio.h>
#include <string.h>
#include "league.h"
#include "res.h"

const char *const POS_TLA[POS_COUNT] = {"QB", "RB", "WR", "TE", "OL", "DL", "LB", "DB", "K"};
const char *const POS_NAME[POS_COUNT] = {"Quarterback", "Running Back", "Wide Receiver", "Tight End",
                                         "Offensive Lineman", "Defensive Lineman", "Linebacker", "Defensive Back",
                                         "Kicker"};
const char *const SKILL_NAME[POS_COUNT] = {"Throwing", "Catching", "Catching", "Catching", "Blocking",
                                           "Tackling", "Tackling", "Tackling", "Kicking"};
static const char *const ATTITUDE[7] = {"Toxic", "Bad", "Poor", "Ok", "Good", "Great", "Exceptional"};
/* how many stars a position can have */
static const uint8_t POS_MAX[POS_COUNT] = {1, 2, 3, 2, 3, 3, 3, 3, 1};

uint32_t lrand(Career *c) {
  uint32_t x = c->seed ? c->seed : 0x9E3779B9u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return c->seed = x;
}
int lrand_n(Career *c, int n) { return n > 0 ? (int)(lrand(c) % (uint32_t)n) : 0; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

int attitude_of(int m) { return clampi(m / 15, 0, 6); }
const char *attitude_name(int m) { return ATTITUDE[attitude_of(m)]; }
int condition_of(int c) { return c <= 0 ? 0 : clampi(1 + c / 17, 1, 6); }

int league_star_value(const Star *s) {
  int sum = s->at[0] + s->at[1] + s->at[2] + s->at[3];
  if (s->pos == POS_QB || s->pos == POS_K) sum = s->at[AT_STR] + s->at[AT_SKL] * 2 + s->at[AT_STM];
  return clampi((sum + 2) / 4, 1, 10);
}

static int salary_of(int v) { return clampi(5 + v * v * 12 / 5, 5, 250); }

static void star_make(Career *c, Star *s, int pos, int q) {
  memset(s, 0, sizeof *s);
  s->pos = (uint8_t)pos;
  s->age = (uint8_t)(21 + lrand_n(c, 9));
  s->first = (uint16_t)lrand_n(c, NAMES_FIRST);
  s->last = (uint16_t)lrand_n(c, NAMES_LAST);
  for (int i = 0; i < 4; i++) s->at[i] = (uint8_t)clampi(q + lrand_n(c, 5) - 2, 1, 10);
  s->pot = (uint8_t)clampi(league_star_value(s) + lrand_n(c, 4), 1, 10);
  s->level = 1;
  s->cond = 100;
  s->morale = (uint8_t)(60 + lrand_n(c, 25));
  s->years = (uint8_t)(1 + lrand_n(c, 4));
  s->salary = (uint8_t)salary_of(league_star_value(s));
}

void star_name(const Star *s, char *out, int n) {
  snprintf(out, (size_t)n, "%c. %s", res_first_name(s->first)[0], res_last_name(s->last));
}
void coach_name(const Coach *h, char *out, int n) {
  snprintf(out, (size_t)n, "%s %s", res_first_name(h->first), res_last_name(h->last));
}

const char *coach_trait_name(uint8_t trait) {
  static const char *const TN[TRAIT_COUNT] = {"", "Likeable", "Talent", "Physio", "Fan Fav"};
  return trait < TRAIT_COUNT ? TN[trait] : "";
}

static void coach_make(Career *c, Coach *h, int q) {
  h->first = (uint16_t)lrand_n(c, NAMES_FIRST);
  h->last = (uint16_t)lrand_n(c, NAMES_LAST);
  h->rating = (uint8_t)clampi(q + lrand_n(c, 3) - 1, 1, 10);
  h->age = (uint8_t)(38 + lrand_n(c, 25));
  h->years = (uint8_t)(1 + lrand_n(c, 3));
  h->trait = (uint8_t)(lrand_n(c, 100) < 60 ? (1 + lrand_n(c, TRAIT_COUNT - 1)) : TRAIT_NONE);
}

static void refresh_hires(Career *c) {
  for (int s = 0; s < 2; s++)
    for (int k = 0; k < HIRE_MAX; k++) coach_make(c, &c->hire[s][k], 3 + k * 2 + lrand_n(c, 2));
}

static void refresh_fa(Career *c) {
  c->nfa = FA_MAX;
  for (int i = 0; i < FA_MAX; i++) star_make(c, &c->fa[i], lrand_n(c, POS_COUNT), 3 + lrand_n(c, 5));
  c->fa_week = c->week;
}

static void refresh_draft(Career *c) {
  c->ndraft = DRAFT_MAX;
  c->scouted = 0;
  for (int i = 0; i < DRAFT_MAX; i++) {
    Star *s = &c->draft[i];
    star_make(c, s, lrand_n(c, POS_COUNT), 6 - c->draft_round + lrand_n(c, 3));
    s->age = (uint8_t)(21 + lrand_n(c, 3));
    s->pot = (uint8_t)clampi(league_star_value(s) + 1 + lrand_n(c, 5) - c->draft_round, 1, 10);
    s->years = 4;
    s->salary = (uint8_t)clampi(salary_of(league_star_value(s)) / 2, 5, 250);
    s->flags = PF_ROOKIE;
  }
}

static void prepare_offseason(Career *c) {
  c->draft_round = 1;
  c->scout_left = 4;
  c->jobs_done = 0;
  int wins = c->rec[c->team].w;
  c->fired = (uint8_t)(wins <= 3 ? 1 : 0);
  for (int i = 0; i < 3; i++) {
    int t = (c->team + 1 + lrand_n(c, TEAM_COUNT - 1)) % TEAM_COUNT;
    for (int k = 0; k < i; k++)
      if (c->job_offers[k] == (uint8_t)t) t = (t + 1) % TEAM_COUNT;
    if (t == c->team) t = (t + 1) % TEAM_COUNT;
    c->job_offers[i] = (uint8_t)t;
  }
  refresh_draft(c);
}

void career_new(Career *c, int team, uint32_t seed) {
  memset(c, 0, sizeof *c);
  c->has = 1;
  c->team = (uint8_t)team;
  c->year = 1;
  c->week = 1;
  c->diff = 0;
  c->qtr = 2;
  c->fans = 30;
  c->fac[0] = c->fac[1] = c->fac[2] = 1;
  c->fac_week[0] = c->fac_week[1] = c->fac_week[2] = 255;
  c->dyn = 5;
  c->cc = 3;
  c->cap = 1500;
  c->seed = seed ? seed : 1;
  for (int w = 0; w < WEEKS; w++) c->res[w][0] = c->res[w][1] = 255;
  const TeamDef *t = &RB_TEAMS[team];
  coach_make(c, &c->oc, t->off / 2 + 1);
  coach_make(c, &c->dc, t->def / 2 + 1);
  /* the stars you inherit: the original starts you with a handful of key players */
  static const uint8_t START[] = {POS_QB, POS_RB, POS_WR, POS_WR, POS_TE, POS_DL, POS_LB, POS_DB};
  for (unsigned i = 0; i < sizeof START; i++) {
    int q = 2 + ((START[i] <= POS_OL ? t->off : t->def) + 1) / 3;
    star_make(c, &c->roster[c->nroster++], START[i], q);
  }
  c->picks[0] = c->picks[1] = c->picks[2] = 1;
  refresh_fa(c);
  refresh_hires(c);
}

/* ------------------------------------------------------------------ schedule */
static int sched_game(const Career *c, int week, int team, bool *home) {
  const uint8_t *p = res_section(SEC_SCHEDULE) + 2 * 272 * c->sched_year;
  for (int i = 0; i < 272; i++) {
    uint16_t v = rd16(p + 2 * i);
    if ((v & 31) + 1 != week) continue;
    int a = (v >> 5) & 31, h = (v >> 10) & 31;
    if (a == team) { if (home) *home = false; return h; }
    if (h == team) { if (home) *home = true; return a; }
  }
  return -1;
}

static void sorted_conf(const Career *c, int conf, uint8_t out[16]);

static bool alive(const Career *c, int t) { return (c->alive >> t) & 1u; }

/* our playoff opponent this round, from the 7 seeds of our conference */
static int playoff_pair(const Career *c, int team, int week, bool *home) {
  if (!alive(c, team)) return -1;
  int conf = RB_TEAMS[team].conf;
  if (week == WK_BOWL) {
    for (int t = 0; t < 32; t++)
      if (t != team && alive(c, t) && RB_TEAMS[t].conf != conf) { if (home) *home = true; return t; }
    return -1;
  }
  uint8_t list[7];
  int n = 0;
  for (int s = 0; s < 7; s++)
    if (alive(c, c->seeds[conf * 7 + s])) list[n++] = c->seeds[conf * 7 + s];
  int me = -1;
  for (int i = 0; i < n; i++)
    if (list[i] == team) me = i;
  if (me < 0) return -1;
  int opp;
  if (week == WK_WILDCARD) {
    if (me == 0) return -1; /* the top seed rests */
    opp = list[n - me];     /* 2v7, 3v6, 4v5 */
  } else {
    opp = list[n - 1 - me];
  }
  if (home) *home = me < n - 1 - me || (week == WK_WILDCARD && me < n - me);
  return opp == team ? -1 : opp;
}

int league_opponent(const Career *c, bool *home) {
  if (c->week <= 18) return sched_game(c, c->week, c->team, home);
  if (c->week <= WK_BOWL) return playoff_pair(c, c->team, c->week, home);
  return -1;
}

const char *league_week_name(int week) {
  static const char *const N[] = {"Wild Card", "Divisional", "Conference", "Retro Bowl", "Offseason"};
  static char buf[12];
  if (week >= WK_WILDCARD) return N[clampi(week - WK_WILDCARD, 0, 4)];
  snprintf(buf, sizeof buf, "Week %d", week);
  return buf;
}

/* ------------------------------------------------------------------ ratings */
const Star *league_star_at(const Career *c, int pos) {
  const Star *best = NULL;
  for (int i = 0; i < c->nroster; i++) {
    const Star *s = &c->roster[i];
    if (s->pos != pos || s->injury || (s->flags & PF_RESTING)) continue;
    if (!best || league_star_value(s) > league_star_value(best)) best = s;
  }
  return best;
}

static int side_rating(const Career *c, bool off) {
  const Coach *h = off ? &c->oc : &c->dc;
  int sum = 0;
  for (int i = 0; i < c->nroster; i++) {
    const Star *s = &c->roster[i];
    if (s->injury || (s->flags & PF_RESTING) || s->pos == POS_K) continue;
    if ((s->pos <= POS_OL) != off) continue;
    int v = league_star_value(s);
    if (s->cond < 40) v -= 2;
    if (attitude_of(s->morale) <= 1) v -= 2;
    sum += v > 0 ? v : 0;
  }
  return clampi((20 + h->rating * 3 + sum * 10 / 8) / 10, 1, 10);
}
int league_off(const Career *c, int team) { return team == c->team ? side_rating(c, true) : RB_TEAMS[team].off; }
int league_def(const Career *c, int team) { return team == c->team ? side_rating(c, false) : RB_TEAMS[team].def; }

int league_payroll(const Career *c) {
  int sum = 0;
  for (int i = 0; i < c->nroster; i++) sum += c->roster[i].salary;
  return sum;
}

/* ------------------------------------------------------------------ results */
static void record(Career *c, int a, int b, int sa, int sb, bool regular) {
  if (regular) {
    Rec *ra = &c->rec[a], *rb = &c->rec[b];
    ra->pf = (uint16_t)(ra->pf + sa); ra->pa = (uint16_t)(ra->pa + sb);
    rb->pf = (uint16_t)(rb->pf + sb); rb->pa = (uint16_t)(rb->pa + sa);
    if (sa > sb) { ra->w++; rb->l++; }
    else if (sa < sb) { ra->l++; rb->w++; }
    else { ra->t++; rb->t++; }
  } else {
    c->alive &= ~(1u << (sa > sb ? b : a));
  }
}

/* a game between two other teams: ten drives each, touchdowns and field goals by rating */
static void sim_game(Career *c, int home, int away, int *sh, int *sa, bool must_win) {
  int pts[2] = {0, 0};
  int t[2] = {home, away};
  for (int k = 0; k < 2; k++) {
    int off = league_off(c, t[k]), def = league_def(c, t[1 - k]);
    for (int d = 0; d < 10; d++) {
      int r = lrand_n(c, 100) - (off - def) * 4 - (k == 0 ? 3 : 0);
      if (r < 22) pts[k] += 7;
      else if (r < 36) pts[k] += 3;
    }
  }
  if (pts[0] == pts[1] && (must_win || lrand_n(c, 4))) pts[lrand_n(c, 2)] += 3;
  *sh = pts[0];
  *sa = pts[1];
}

static void sim_week(Career *c, int week) {
  if (week <= 18) {
    const uint8_t *p = res_section(SEC_SCHEDULE) + 2 * 272 * c->sched_year;
    for (int i = 0; i < 272; i++) {
      uint16_t v = rd16(p + 2 * i);
      if ((v & 31) + 1 != week) continue;
      int a = (v >> 5) & 31, h = (v >> 10) & 31;
      if (a == c->team || h == c->team) continue;
      int sh, sa;
      sim_game(c, h, a, &sh, &sa, false);
      record(c, h, a, sh, sa, true);
    }
    return;
  }
  uint32_t done = 1u << c->team;
  for (int t = 0; t < 32; t++) {
    if (!alive(c, t) || (done >> t & 1u)) continue;
    bool home;
    int o = playoff_pair(c, t, week, &home);
    if (o < 0 || (done >> o & 1u)) continue;
    done |= 1u << t | 1u << o;
    int sh, sa, h = home ? t : o, a = home ? o : t;
    sim_game(c, h, a, &sh, &sa, true);
    record(c, h, a, sh, sa, false);
  }
}

static int win_key(const Career *c, int t) {
  const Rec *r = &c->rec[t];
  return (r->w * 2 + r->t) * 1024 + clampi(512 + r->pf - r->pa, 0, 1023);
}

void league_sorted_division(const Career *c, int conf, int div, uint8_t out[4]) {
  int n = 0;
  for (int t = 0; t < 32; t++)
    if (RB_TEAMS[t].conf == conf && RB_TEAMS[t].div == div) out[n++] = (uint8_t)t;
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && win_key(c, out[j]) > win_key(c, out[j - 1]); j--) {
      uint8_t x = out[j]; out[j] = out[j - 1]; out[j - 1] = x;
    }
}

int league_division_rank(const Career *c, int team) {
  uint8_t d[4];
  league_sorted_division(c, RB_TEAMS[team].conf, RB_TEAMS[team].div, d);
  for (int i = 0; i < 4; i++)
    if (d[i] == team) return i;
  return 3;
}

static void sorted_conf(const Career *c, int conf, uint8_t out[16]) {
  int n = 0;
  for (int t = 0; t < 32; t++)
    if (RB_TEAMS[t].conf == conf) out[n++] = (uint8_t)t;
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && win_key(c, out[j]) > win_key(c, out[j - 1]); j--) {
      uint8_t x = out[j]; out[j] = out[j - 1]; out[j - 1] = x;
    }
}

static void seed_playoffs(Career *c) {
  c->alive = 0;
  for (int conf = 0; conf < 2; conf++) {
    uint8_t *s = c->seeds + conf * 7, all[16];
    int n = 0;
    sorted_conf(c, conf, all);
    for (int i = 0; i < 16 && n < 4; i++) /* division winners first */
      if (league_division_rank(c, all[i]) == 0) s[n++] = all[i];
    for (int i = 0; i < 16 && n < 7; i++)
      if (league_division_rank(c, all[i]) != 0) s[n++] = all[i];
    for (int i = 0; i < 7; i++) c->alive |= 1u << s[i];
  }
}

int league_conf_seed(const Career *c, int team) {
  for (int i = 0; i < 14; i++)
    if (c->seeds[i] == team) return i % 7 + 1;
  return 0;
}

int league_live_conf_rank(const Career *c, int team) {
  uint8_t all[16];
  sorted_conf(c, RB_TEAMS[team].conf, all);
  for (int i = 0; i < 16; i++)
    if (all[i] == team) return i + 1;
  return 16;
}

/* ------------------------------------------------------------------ the week after a game */
static void weekly(Career *c) {
  int physio = (c->oc.trait == TRAIT_PHYSIO || c->dc.trait == TRAIT_PHYSIO) ? 10 : 0;
  for (int i = 0; i < c->nroster; i++) {
    Star *s = &c->roster[i];
    if (s->injury) {
      s->injury--;
      if (!s->injury) s->cond = 40;
      continue;
    }
    s->cond = (uint8_t)clampi(s->cond + 6 + c->fac[2] * 4 + physio + ((s->flags & PF_RESTING) ? 20 : 0), 1, 100);
    if (s->flags & PF_RESTING) s->morale = (uint8_t)clampi(s->morale + 3, 0, 100);
    s->flags &= (uint8_t)~PF_RESTING;
  }
  if (c->week >= c->fa_week + 4 || c->week < c->fa_week) refresh_fa(c);
}

static void new_season(Career *c);

void league_finish_game(Career *c, int us, int them, const GameStats *gs) {
  bool home;
  int opp = league_opponent(c, &home);
  bool won = us > them, lost = us < them;
  int wk = c->week;
  c->last_us = (uint8_t)us;
  c->last_them = (uint8_t)them;
  c->last_opp = (uint8_t)(opp < 0 ? 0 : opp);
  c->last_week = (uint8_t)wk;
  if (won) c->cw++;
  if (lost) c->cl++;
  if (opp >= 0) {
    if (wk <= 18) {
      c->res[wk - 1][0] = (uint8_t)us;
      c->res[wk - 1][1] = (uint8_t)them;
      record(c, c->team, opp, us, them, true);
    } else {
      record(c, c->team, opp, us, them, false);
    }
  }
  sim_week(c, wk);
  /* credits, fans, difficulty */
  if (won) c->cc = (uint16_t)(c->cc + (wk > 18 ? 2 : 1) + (wk == WK_BOWL ? 3 : 0));
  int fan_bonus = (c->oc.trait == TRAIT_FANFAV || c->dc.trait == TRAIT_FANFAV) ? 2 : 0;
  int fan = won ? 3 + c->fac[0] + fan_bonus : lost ? -(6 - c->fac[0]) : 0;
  c->fans = (uint8_t)clampi(c->fans + fan, 0, 100);
  if (won && c->dyn < 10) c->dyn++;
  if (lost && c->dyn > 1) c->dyn--;
  /* the stars: experience, condition, morale, injuries */
  int likeable = (c->oc.trait == TRAIT_LIKEABLE || c->dc.trait == TRAIT_LIKEABLE) ? 1 : 0;
  for (int i = 0; i < c->nroster; i++) {
    Star *s = &c->roster[i];
    s->morale = (uint8_t)clampi(s->morale + (won ? 4 : lost ? -4 : 0), 0, 100);
    if (!gs || !gs->played[i]) continue;
    float xp = 10;
    int y = gs->yds[i], td = gs->td[i];
    switch (s->pos) {
      case POS_QB: xp += td * 2.5f + y * 0.1f - gs->bad[i] * 2.5f; break;
      case POS_RB: xp += td * 5 + y * 0.3f - gs->bad[i] * 5; break;
      case POS_WR: case POS_TE: xp += td * 5 + y * 0.25f - gs->bad[i] * 5; break;
      case POS_K: xp += y * 0.4f; break;
      case POS_OL: xp += 10 - gs->bad[i] * 2.5f; break;
      default: xp += gs->tackles[i] * 5 + td * 5; break;
    }
    xp *= 1.0f + 0.15f * (c->fac[1] - 1) + (likeable ? 0.25f : 0.0f);
    if (xp < 0) xp = 0;
    s->xp = (uint16_t)(s->xp + (int)xp);
    while (s->xp >= s->level * 100) {
      s->xp = (uint16_t)(s->xp - s->level * 100);
      s->level++;
      s->points++;
    }
    s->s_yds = (uint16_t)(s->s_yds + (y > 0 ? y : 0));
    s->s_td = (uint16_t)(s->s_td + td);
    s->c_yds = (uint16_t)(s->c_yds + (y > 0 ? y : 0));
    s->c_td = (uint16_t)(s->c_td + td);
    int effort = 10 + (s->age > 30 ? s->age - 30 : 0) + clampi(wk * 6 / 10, 2, 10) - s->at[AT_STM];
    s->cond = (uint8_t)clampi(s->cond - effort, 1, 100);
    if (td || y > 80 || gs->tackles[i] > 2) s->morale = (uint8_t)clampi(s->morale + 3, 0, 100);
    int risk = s->cond < 30 ? 12 : s->cond < 60 ? 4 : 1;
    if (lrand_n(c, 100) < risk - c->fac[2] / 2) {
      s->injury = (uint8_t)(1 + lrand_n(c, 4 - c->fac[2] / 2 > 1 ? 4 - c->fac[2] / 2 : 1));
      s->cond = 0;
    }
  }
  /* on to the next week */
  if (wk < 18) {
    c->week++;
  } else if (wk == 18) {
    seed_playoffs(c);
    c->week = alive(c, c->team) ? WK_WILDCARD : WK_OFFSEASON;
  } else if (wk < WK_BOWL && alive(c, c->team)) {
    c->week++;
  } else {
    if (wk == WK_BOWL && won) c->bowls++;
    c->week = WK_OFFSEASON;
  }
  if (c->week == WK_OFFSEASON) {
    c->cc = (uint16_t)(c->cc + c->fans / 20);
    prepare_offseason(c);
  } else {
    weekly(c);
  }
}

void league_skip_week(Career *c) {
  if (c->week <= 18) {
    sim_week(c, c->week);
    if (c->week < 18) c->week++;
    else { seed_playoffs(c); c->week = alive(c, c->team) ? WK_WILDCARD : WK_OFFSEASON; }
  } else if (c->week < WK_OFFSEASON) {
    sim_week(c, c->week); /* our first-round bye */
    c->week++;
  }
  if (c->week == WK_OFFSEASON) {
    prepare_offseason(c);
  } else {
    weekly(c);
  }
}

/* ------------------------------------------------------------------ the front office */
int fac_cost(const Career *c, int f) { return c->fac[f] + 1; }
bool fac_upgrade(Career *c, int f) {
  int cost = fac_cost(c, f);
  if (c->fac[f] >= 5 || c->cc < cost || c->fac_week[f] == c->week) return false;
  c->cc = (uint16_t)(c->cc - cost);
  c->fac[f]++;
  c->fac_week[f] = c->week;
  for (int i = 0; i < c->nroster; i++) { /* an upgrade lifts the players at once */
    Star *s = &c->roster[i];
    if (f == 1) s->morale = (uint8_t)clampi(s->morale + 5, 0, 100);
    if (f == 2 && !s->injury) s->cond = (uint8_t)clampi(s->cond + 10, 0, 100);
  }
  if (f == 0) c->fans = (uint8_t)clampi(c->fans + 5, 0, 100);
  return true;
}

int coach_cost(const Coach *h) { return h->rating + 2; }
bool hire_coach(Career *c, int side, int k) {
  Coach *h = &c->hire[side][k];
  int cost = coach_cost(h);
  if (c->cc < cost) return false;
  c->cc = (uint16_t)(c->cc - cost);
  if (side == 0) c->oc = *h;
  else c->dc = *h;
  if (h->trait == TRAIT_TALENT) {
    for (int i = 0; i < c->nroster; i++) {
      bool is_off = c->roster[i].pos <= POS_OL;
      if ((side == 0 && is_off) || (side == 1 && !is_off)) {
        if (c->roster[i].pot < 10) c->roster[i].pot++;
        for (int a = 0; a < 4; a++)
          if (c->roster[i].at[a] < 10) { c->roster[i].at[a]++; break; }
      }
    }
  }
  coach_make(c, h, 2 + lrand_n(c, 7));
  return true;
}

int star_cc_cost(const Star *s) { return clampi(league_star_value(s) - 2, 1, 10); }
bool roster_has_room(const Career *c) { return c->nroster < ROSTER_MAX; }

int sign_star(Career *c, Star *s, int cc) {
  if (!roster_has_room(c)) return 1;
  if (league_payroll(c) + s->salary > c->cap) return 2;
  if (c->cc < cc) return 3;
  int n = 0;
  for (int i = 0; i < c->nroster; i++) n += c->roster[i].pos == s->pos;
  if (n >= POS_MAX[s->pos]) return 4;
  c->cc = (uint16_t)(c->cc - cc);
  c->roster[c->nroster++] = *s;
  return 0;
}

void cut_star(Career *c, int i) {
  if (i < 0 || i >= c->nroster) return;
  bool toxic = attitude_of(c->roster[i].morale) == 0;
  for (int k = i; k + 1 < c->nroster; k++) c->roster[k] = c->roster[k + 1];
  c->nroster--;
  for (int k = 0; k < c->nroster; k++) /* cutting a good player upsets the team */
    c->roster[k].morale = (uint8_t)clampi(c->roster[k].morale + (toxic ? 4 : -4), 0, 100);
}

int trade_pick_round(const Star *s) {
  int v = league_star_value(s);
  return v >= 8 ? 1 : v >= 5 ? 2 : 3;
}

bool trade_star(Career *c, int i) {
  if (i < 0 || i >= c->nroster || c->roster[i].injury) return false;
  int rd = trade_pick_round(&c->roster[i]);
  c->picks[rd - 1]++;
  for (int k = i; k + 1 < c->nroster; k++) c->roster[k] = c->roster[k + 1];
  c->nroster--;
  return true;
}

bool draft_scout(Career *c, int k) {
  if (k < 0 || k >= c->ndraft || c->scout_left == 0 || (c->scouted & (1u << k))) return false;
  c->scouted |= (uint8_t)(1u << k);
  c->scout_left--;
  return true;
}

void accept_job_offer(Career *c, int team) {
  if (team < 0 || team >= TEAM_COUNT) return;
  c->jobs_done = 1;
  c->fired = 0;
  if (team == c->team) return;
  /* Switch franchise while keeping coaching career totals, credits, bowls, and settings */
  uint8_t year = c->year, diff = c->diff, qtr = c->qtr, guide = c->guide, bowls = c->bowls, dyn = c->dyn;
  uint16_t cc = c->cc, cw = c->cw, cl = c->cl;
  uint32_t seed = c->seed;
  career_new(c, team, seed);
  c->year = year;
  c->week = WK_OFFSEASON;
  c->diff = diff;
  c->qtr = qtr;
  c->guide = guide;
  c->bowls = bowls;
  c->dyn = dyn;
  c->cc = cc;
  c->cw = cw;
  c->cl = cl;
  c->jobs_done = 1;
  c->draft_round = 1;
  c->scout_left = 4;
  refresh_draft(c);
}

bool spend_point(Career *c, int i, int a) {
  Star *s = &c->roster[i];
  if (!s->points || s->at[a] >= 10) return false;
  s->at[a]++;
  s->points--;
  return true;
}

int extend_cost(const Star *s) { return clampi(league_star_value(s) / 2, 1, 5); }
bool extend_star(Career *c, int i) {
  Star *s = &c->roster[i];
  int cost = extend_cost(s);
  if (s->years > 1 || c->cc < cost || attitude_of(s->morale) <= 1) return false;
  c->cc = (uint16_t)(c->cc - cost);
  s->years = (uint8_t)(s->years + 2);
  s->salary = (uint8_t)salary_of(league_star_value(s));
  return true;
}

/* ------------------------------------------------------------------ the draft and a new season */
static void next_round(Career *c) {
  if (c->draft_round < 3) {
    c->draft_round++;
    refresh_draft(c);
  } else {
    new_season(c);
  }
}

void draft_pick(Career *c, int k) {
  if (k < 0 || k >= c->ndraft || !c->picks[c->draft_round - 1]) return;
  if (sign_star(c, &c->draft[k], 0) != 0) return;
  c->picks[c->draft_round - 1]--;
  next_round(c);
}

void draft_skip(Career *c) {
  int r = c->draft_round;
  c->cc = (uint16_t)(c->cc + c->picks[r - 1] * (4 - r)); /* a pick sells for 4 - round credits */
  c->picks[r - 1] = 0;
  next_round(c);
}

static void new_season(Career *c) {
  c->draft_round = 0;
  c->year++;
  c->week = 1;
  c->sched_year = (uint8_t)((c->year - 1) % SCHED_YEARS);
  c->cap = (uint16_t)(c->cap + 50);
  memset(c->rec, 0, sizeof c->rec);
  for (int w = 0; w < WEEKS; w++) c->res[w][0] = c->res[w][1] = 255;
  c->alive = 0;
  c->picks[0] = c->picks[1] = c->picks[2] = 1;
  for (int i = 0; i < c->nroster; i++) {
    Star *s = &c->roster[i];
    s->age++;
    s->flags &= (uint8_t)~PF_ROOKIE;
    s->s_yds = s->s_td = 0;
    s->cond = 100;
    s->injury = 0;
    if (s->age >= 31) /* age takes its toll */
      for (int a = 0; a < 4; a++)
        if (lrand_n(c, 3) == 0 && s->at[a] > 1) s->at[a]--;
    if (s->years) s->years--;
    if (s->years == 0 || (s->age >= 34 && lrand_n(c, 3) == 0)) { /* contract over, or retired */
      cut_star(c, i--);
    }
  }
  if (--c->oc.years == 0) c->oc.years = 1;
  if (--c->dc.years == 0) c->dc.years = 1;
  refresh_fa(c);
  refresh_hires(c);
}
