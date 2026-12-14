/* Retro Bowl's screens in its own style: blue background, white boxes, grey buttons with a red focus. */
#include <stdio.h>
#include <string.h>
#include "draw.h"
#include "game.h"
#include "league.h"
#include "plat.h"
#include "res.h"
#include "save.h"
#include "ui.h"

enum {
  S_TITLE, S_TEAM, S_DIFF, S_GUIDE, S_HUB, S_ROSTER, S_PROFILE, S_OFFICE, S_HIRE, S_FA, S_STANDINGS, S_DRAFT,
  S_SETTINGS, S_CREDITS, S_MATCH, S_PAUSE, S_POST, S_DILEMMA, S_JOBS, S_ASK
};

static Career car;
static int scr, sel, sel2, page, pick_team, hire_side, profile, dil_id;
static int ask_kind, ask_arg, ask_back, ask_sel;
static const char *ask_q;
static char ask_buf[48], toast[48];
static uint32_t prev, step_prev, last_ms, acc;
static bool dirty, has_save;
static GameStats last_gs;
static int post_cc, post_won;

enum { ASK_QUIT_GAME, ASK_CUT, ASK_TRADE, ASK_SIGN, ASK_DRAFT, ASK_HIRE, ASK_FAC, ASK_NEW, ASK_SKIP_DRAFT };

static bool hit(uint32_t k, uint32_t bit) { return (k & bit) && !(prev & bit); }
static void go(int s) { scr = s; sel = 0; sel2 = 0; toast[0] = 0; dirty = true; }
static void save(void) { if (car.has) save_write(&car); }

static void ask(int kind, int arg, const char *q) {
  ask_kind = kind;
  ask_arg = arg;
  ask_back = scr;
  ask_sel = 1;
  snprintf(ask_buf, sizeof ask_buf, "%s", q);
  ask_q = ask_buf;
  scr = S_ASK;
  dirty = true;
}

static void nav(uint32_t k, int n) {
  if (n <= 0) return;
  if (hit(k, KB_UP)) sel = (sel + n - 1) % n;
  if (hit(k, KB_DOWN)) sel = (sel + 1) % n;
}

static const char *sign_error(int r) {
  static const char *const E[] = {"", "Roster full", "Over the salary cap", "Not enough credits", "Position full"};
  return E[r < 0 || r > 4 ? 0 : r];
}

/* ------------------------------------------------------------------ the match */
static void start_match(void) {
  car.snap.active = 0;
  game_start(&car);
  go(S_MATCH);
  acc = 0;
  step_prev = prev;
}

static void resume_match(void) {
  if (!game_resume_snap(&car)) { go(S_HUB); return; }
  car.snap.active = 0;
  go(S_MATCH);
  acc = 0;
  step_prev = prev;
}

static void finish_match(void) {
  car.snap.active = 0;
  int cc0 = car.cc;
  last_gs = m.gs;
  post_won = m.score[0] > m.score[1] ? 1 : m.score[0] < m.score[1] ? -1 : 0;
  league_finish_game(&car, m.score[0], m.score[1], &m.gs);
  post_cc = car.cc - cc0;
  save();
  go(S_POST);
}

static void forfeit_match(void) {
  car.snap.active = 0;
  int us = m.score[0] < m.score[1] ? m.score[0] : 0;
  int them = m.score[1] > us ? m.score[1] : 21;
  m.score[0] = us;
  m.score[1] = them;
  int cc0 = car.cc;
  last_gs = m.gs;
  post_won = -1;
  league_finish_game(&car, us, them, NULL);
  post_cc = car.cc - cc0;
  save();
  go(S_POST);
}

/* ------------------------------------------------------------------ input */
static void act_ask(bool yes) {
  scr = ask_back;
  dirty = true;
  if (!yes) return;
  int r;
  switch (ask_kind) {
    case ASK_QUIT_GAME: forfeit_match(); break;
    case ASK_CUT: cut_star(&car, ask_arg); save(); go(S_ROSTER); break;
    case ASK_TRADE:
      if (trade_star(&car, ask_arg)) { save(); go(S_ROSTER); snprintf(toast, sizeof toast, "Traded for pick"); }
      else snprintf(toast, sizeof toast, "Cannot trade injured player");
      break;
    case ASK_SIGN:
      r = sign_star(&car, &car.fa[ask_arg], star_cc_cost(&car.fa[ask_arg]));
      if (r) snprintf(toast, sizeof toast, "%s", sign_error(r));
      else {
        for (int i = ask_arg; i + 1 < car.nfa; i++) car.fa[i] = car.fa[i + 1];
        car.nfa--;
        snprintf(toast, sizeof toast, "Signed");
        if (sel >= car.nfa) sel = car.nfa ? car.nfa - 1 : 0;
        save();
      }
      break;
    case ASK_DRAFT: {
      int round = car.draft_round;
      r = sign_star(&car, &car.draft[ask_arg], 0);
      if (r) { snprintf(toast, sizeof toast, "%s", sign_error(r)); break; }
      car.nroster--; /* draft_pick signs him again */
      draft_pick(&car, ask_arg);
      save();
      go(car.draft_round ? S_DRAFT : S_HUB);
      if (car.draft_round != round && car.draft_round) snprintf(toast, sizeof toast, "Round %d", car.draft_round);
      break;
    }
    case ASK_SKIP_DRAFT:
      draft_skip(&car);
      save();
      go(car.draft_round ? S_DRAFT : S_HUB);
      break;
    case ASK_HIRE:
      if (!hire_coach(&car, hire_side, ask_arg)) snprintf(toast, sizeof toast, "Not enough credits");
      else { save(); go(S_OFFICE); snprintf(toast, sizeof toast, "Hired"); }
      break;
    case ASK_FAC:
      if (!fac_upgrade(&car, ask_arg)) snprintf(toast, sizeof toast, car.cc < fac_cost(&car, ask_arg) ? "Not enough credits" : "Once a week");
      else save();
      break;
    case ASK_NEW: go(S_TEAM); pick_team = car.has ? car.team : 0; break;
  }
}

static int hub_items(void) { return 5; }

static void hub_play(void) {
  if (car.snap.active) { resume_match(); return; }
  if (car.week >= WK_OFFSEASON) {
    if (!car.jobs_done) { go(S_JOBS); return; }
    go(S_DRAFT);
    return;
  }
  bool home;
  if (league_opponent(&car, &home) < 0) {
    league_skip_week(&car);
    save();
    dirty = true;
    return;
  }
  start_match();
}

#define DIL_COUNT 24
#define DIL_TRADE 23

static int pick_trade_target(void) {
  int qb = -1;
  for (int i = 0; i < car.nroster; i++) {
    if (car.roster[i].injury) continue;
    if (car.roster[i].pos != POS_QB) return i;
    if (qb < 0) qb = i;
  }
  return qb;
}

static int dilemma_index(void) {
  int d = dil_id % DIL_COUNT;
  if (d < 0) d += DIL_COUNT;
  if (d == DIL_TRADE && (car.week > 8 || pick_trade_target() < 0)) d = 0;
  return d;
}

static void apply_dilemma(int choice) {
  static const struct {
    int8_t cc_a, fans_a, mor_a, cond_a, xp_a;
    int8_t cc_b, fans_b, mor_b, cond_b, xp_b;
  } DIL[DIL_COUNT] = {
    { -1,  8,  0,  0,  0,   0, -4,  0,  0,  0 }, /* 0: Stadium rally */
    {  1,  0, -6,  0,  0,   0, -4,  6,  0,  0 }, /* 1: Player out late */
    {  0,  0,  0, -6, 25,   0,  0,  0,  8,  0 }, /* 2: Extra film & drills */
    {  2, -5,  0,  0,  0,   0,  5,  0,  0,  0 }, /* 3: Local sponsor ad */
    { -1,  0,  8,  0,  0,   0,  0, -5,  0,  0 }, /* 4: Team dinner */
    {  0,  6, -5,  0,  0,   0, -4,  6,  0,  0 }, /* 5: Media interview */
    {  1, -4,  0,  0,  0,   0,  4,  4,  0,  0 }, /* 6: Charity tickets */
    { -2,  0,  0, 12,  0,   0,  0,  0, -4,  0 }, /* 7: Recovery cryo */
    {  0,  5,  0, -5, 15,   0, -3,  0,  6,  0 }, /* 8: Open practice */
    {  2,  0, -8,  0,  0,   0,  0,  5,  0,  0 }, /* 9: Fine dress code */
    { -1,  0,  4,  0, 30,   0,  0, -2,  4,  0 }, /* 10: Guest trainer */
    {  0, -6,  8,  0,  0,   0,  6, -6,  0,  0 }, /* 11: Back QB in press */
    {  1,  0,  0, -8, 20,   0,  0,  4,  6,  0 }, /* 12: Tough pad session */
    { -1,  7,  4,  0,  0,   0, -5,  0,  0,  0 }, /* 13: Youth camp */
    {  2, -6, -3,  0,  0,   0,  6,  3,  0,  0 }, /* 14: Raise ticket price */
    {  0,  6,  3,  0,  0,   1, -5,  0,  0,  0 }, /* 15: Fan autograph day */
    { -1,  0,  0,  8,  0,   0,  0, -4,  0, 15 }, /* 16: Charter flight */
    {  1,  0, -5,  4,  0,   0,  0,  5, -4,  0 }, /* 17: Curfew check */
    {  0,  5,  0,  0, 15,   0, -3,  5,  0,  0 }, /* 18: Mic up captain */
    { -2,  8,  6,  0,  0,   0, -4,  0,  0,  0 }, /* 19: Upgrade lounge */
    {  1, -4,  0, -5, 20,   0,  4,  0,  6,  0 }, /* 20: Bonus scrimmage */
    {  0,  0,  7, -4,  0,   0,  0, -3,  7,  0 }, /* 21: Players meeting */
    {  2,  0, -6, -4,  0,   0,  5,  4,  0,  0 }, /* 22: TV promo shoot */
    {  0,  0,  0,  0,  0,   0,  0,  0,  0,  0 }, /* 23: AI trade offer */
  };
  int d = dilemma_index();
  if (d == DIL_TRADE) {
    int idx = pick_trade_target();
    if (choice == 0 && idx >= 0) {
      car.picks[1] = (uint8_t)(car.picks[1] < 9 ? car.picks[1] + 1 : 9);
      for (int i = idx; i + 1 < car.nroster; i++) car.roster[i] = car.roster[i + 1];
      car.nroster--;
      car.fans = (uint8_t)(car.fans > 4 ? car.fans - 4 : 0);
    } else {
      for (int i = 0; i < car.nroster; i++) {
        int nm = car.roster[i].morale + 4;
        car.roster[i].morale = (uint8_t)(nm > 100 ? 100 : nm);
      }
    }
    save();
    go(car.week >= WK_OFFSEASON && !car.jobs_done ? S_JOBS : S_HUB);
    return;
  }
  int cc = choice == 0 ? DIL[d].cc_a : DIL[d].cc_b;
  int fn = choice == 0 ? DIL[d].fans_a : DIL[d].fans_b;
  int mr = choice == 0 ? DIL[d].mor_a : DIL[d].mor_b;
  int cd = choice == 0 ? DIL[d].cond_a : DIL[d].cond_b;
  int xp = choice == 0 ? DIL[d].xp_a : DIL[d].xp_b;
  if (cc < 0 && (int)car.cc < -cc) cc = -(int)car.cc;
  car.cc = (uint16_t)((int)car.cc + cc);
  int nf = (int)car.fans + fn;
  car.fans = (uint8_t)(nf < 0 ? 0 : nf > 100 ? 100 : nf);
  for (int i = 0; i < car.nroster; i++) {
    int nm = (int)car.roster[i].morale + mr;
    car.roster[i].morale = (uint8_t)(nm < 0 ? 0 : nm > 100 ? 100 : nm);
    int nc = (int)car.roster[i].cond + cd;
    car.roster[i].cond = (uint8_t)(nc < 10 ? 10 : nc > 100 ? 100 : nc);
    if (xp > 0) car.roster[i].xp = (uint16_t)(car.roster[i].xp + xp);
  }
  save();
  go(car.week >= WK_OFFSEASON && !car.jobs_done ? S_JOBS : S_HUB);
}

static void input(uint32_t k) {
  int n;
  switch (scr) {
    case S_TITLE:
      n = 4;
      if (hit(k, KB_LEFT) || hit(k, KB_UP)) sel = (sel + n - 1) % n;
      if (hit(k, KB_RIGHT) || hit(k, KB_DOWN)) sel = (sel + 1) % n;
      if (sel == 0 && !has_save && (hit(k, KB_LEFT) || hit(k, KB_RIGHT) || hit(k, KB_UP) || hit(k, KB_DOWN)))
        sel = hit(k, KB_LEFT) || hit(k, KB_UP) ? 3 : 1;
      if (hit(k, KB_OK)) {
        if (sel == 0 && has_save) {
          if (car.snap.active) resume_match();
          else go(S_HUB);
        } else if (sel == 1) {
          if (has_save) ask(ASK_NEW, 0, "Start a new career?");
          else { go(S_TEAM); pick_team = 0; }
        } else if (sel == 2) { go(S_GUIDE); page = 0; }
        else if (sel == 3) go(S_CREDITS);
      }
      break;
    case S_TEAM:
      if (hit(k, KB_LEFT)) pick_team = (pick_team + 31) % 32;
      if (hit(k, KB_RIGHT)) pick_team = (pick_team + 1) % 32;
      if (hit(k, KB_UP)) pick_team = (pick_team + 28) % 32;
      if (hit(k, KB_DOWN)) pick_team = (pick_team + 4) % 32;
      if (hit(k, KB_OK)) { go(S_DIFF); sel = 0; }
      if (hit(k, KB_BACK)) go(S_TITLE);
      break;
    case S_DIFF:
      nav(k, 5);
      if (hit(k, KB_OK)) {
        int d = sel;
        int guide = car.guide;
        career_new(&car, pick_team, plat_millis() * 2654435761u + 1);
        car.diff = (uint8_t)d;
        car.guide = (uint8_t)guide;
        has_save = true;
        save();
        if (!car.guide) { go(S_GUIDE); page = 0; }
        else go(S_HUB);
      }
      if (hit(k, KB_BACK)) go(S_TEAM);
      break;
    case S_GUIDE:
      if (hit(k, KB_OK) || hit(k, KB_RIGHT)) {
        if (++page >= 4) {
          car.guide = 1;
          save();
          go(car.has ? S_HUB : S_TITLE);
        }
        dirty = true;
      }
      if (hit(k, KB_LEFT) && page > 0) page--, dirty = true;
      if (hit(k, KB_BACK)) { car.guide = 1; save(); go(car.has ? S_HUB : S_TITLE); }
      break;
    case S_HUB:
      nav(k, hub_items());
      if (hit(k, KB_OK)) {
        if (sel == 0) hub_play();
        else if (sel == 1) go(S_ROSTER);
        else if (sel == 2) go(S_OFFICE);
        else if (sel == 3) { go(S_STANDINGS); sel2 = RB_TEAMS[car.team].conf * 4 + RB_TEAMS[car.team].div; }
        else go(S_SETTINGS);
      }
      if (hit(k, KB_BACK)) { save(); go(S_TITLE); }
      break;
    case S_ROSTER:
      nav(k, car.nroster);
      if (hit(k, KB_OK) && car.nroster) { profile = sel; go(S_PROFILE); }
      if (hit(k, KB_BACK)) { go(S_HUB); sel = 1; }
      break;
    case S_PROFILE: {
      Star *s = &car.roster[profile];
      nav(k, 8);
      if (hit(k, KB_OK)) {
        if (sel < 4) {
          if (!spend_point(&car, profile, sel)) snprintf(toast, sizeof toast, s->points ? "Already 10" : "No points to spend");
          else { toast[0] = 0; save(); }
        } else if (sel == 4) {
          if (s->injury) snprintf(toast, sizeof toast, "Injured");
          else { s->flags ^= PF_RESTING; save(); }
        } else if (sel == 5) {
          if (s->years > 1) snprintf(toast, sizeof toast, "Contract has %d years left", s->years);
          else if (!extend_star(&car, profile)) snprintf(toast, sizeof toast, attitude_of(s->morale) <= 1 ? "He won't sign" : "Not enough credits");
          else { snprintf(toast, sizeof toast, "Extended"); save(); }
        } else if (sel == 6) {
          if (s->injury) snprintf(toast, sizeof toast, "Injured");
          else {
            char nm[24], q[48];
            star_name(s, nm, sizeof nm);
            snprintf(q, sizeof q, "Trade %s for Rd %d pick?", nm, trade_pick_round(s));
            ask(ASK_TRADE, profile, q);
          }
        } else {
          char nm[24], q[48];
          star_name(s, nm, sizeof nm);
          snprintf(q, sizeof q, "Cut %s?", nm);
          ask(ASK_CUT, profile, q);
        }
      }
      if (hit(k, KB_BACK)) { go(S_ROSTER); sel = profile; }
      break;
    }
    case S_OFFICE:
      nav(k, 6);
      if (hit(k, KB_OK)) {
        if (sel < 3) {
          if (car.fac[sel] >= 5) snprintf(toast, sizeof toast, "Fully upgraded");
          else if (car.fac_week[sel] == car.week) snprintf(toast, sizeof toast, "Once a week");
          else {
            char q[48];
            snprintf(q, sizeof q, "Upgrade for %d credits?", fac_cost(&car, sel));
            ask(ASK_FAC, sel, q);
          }
        } else if (sel < 5) { hire_side = sel - 3; go(S_HIRE); }
        else go(S_FA);
      }
      if (hit(k, KB_BACK)) { go(S_HUB); sel = 2; }
      break;
    case S_HIRE:
      nav(k, HIRE_MAX);
      if (hit(k, KB_OK)) {
        char nm[32], q[48];
        coach_name(&car.hire[hire_side][sel], nm, sizeof nm);
        snprintf(q, sizeof q, "Hire %s?", nm);
        ask(ASK_HIRE, sel, q);
      }
      if (hit(k, KB_BACK)) { go(S_OFFICE); sel = 3 + hire_side; }
      break;
    case S_FA:
      nav(k, car.nfa);
      if (hit(k, KB_OK) && car.nfa) {
        char nm[24], q[48];
        star_name(&car.fa[sel], nm, sizeof nm);
        snprintf(q, sizeof q, "Sign %s?", nm);
        ask(ASK_SIGN, sel, q);
      }
      if (hit(k, KB_BACK)) { go(S_OFFICE); sel = 5; }
      break;
    case S_STANDINGS:
      if (hit(k, KB_LEFT)) sel2 = (sel2 + 7) % 8, dirty = true;
      if (hit(k, KB_RIGHT)) sel2 = (sel2 + 1) % 8, dirty = true;
      if (hit(k, KB_BACK) || hit(k, KB_OK)) { go(S_HUB); sel = 3; }
      break;
    case S_DRAFT:
      nav(k, car.ndraft + 1);
      if (hit(k, KB_ALPHA) && sel < car.ndraft) {
        if (car.scouted & (1u << sel)) snprintf(toast, sizeof toast, "Already scouted");
        else if (!draft_scout(&car, sel)) snprintf(toast, sizeof toast, "No scouts left");
        else { snprintf(toast, sizeof toast, "Scouted potential!"); save(); }
      }
      if (hit(k, KB_OK)) {
        if (sel == car.ndraft) {
          char q[48];
          int r = car.draft_round;
          snprintf(q, sizeof q, "Skip round for %d credits?", car.picks[r - 1] * (4 - r));
          ask(ASK_SKIP_DRAFT, 0, q);
        } else {
          char nm[24], q[48];
          star_name(&car.draft[sel], nm, sizeof nm);
          snprintf(q, sizeof q, "Draft %s?", nm);
          ask(ASK_DRAFT, sel, q);
        }
      }
      if (hit(k, KB_BACK)) go(S_HUB);
      break;
    case S_SETTINGS:
      nav(k, 3);
      if (hit(k, KB_OK) || hit(k, KB_LEFT) || hit(k, KB_RIGHT)) {
        int d = hit(k, KB_LEFT) ? -1 : 1;
        if (sel == 0) car.diff = (uint8_t)((car.diff + 5 + d) % 5);
        else if (sel == 1) car.qtr = (uint8_t)(1 + (car.qtr - 1 + 3 + d) % 3);
        else if (hit(k, KB_OK)) ask(ASK_NEW, 0, "Start a new career?");
        save();
      }
      if (hit(k, KB_BACK)) { go(S_HUB); sel = 4; }
      break;
    case S_CREDITS:
      if (hit(k, KB_BACK) || hit(k, KB_OK)) { go(S_TITLE); sel = 3; }
      break;
    case S_PAUSE:
      nav(k, 2);
      if (hit(k, KB_BACK)) { scr = S_MATCH; dirty = true; }
      if (hit(k, KB_OK)) {
        if (sel == 0) { scr = S_MATCH; dirty = true; }
        else ask(ASK_QUIT_GAME, 0, "Forfeit this game?");
      }
      break;
    case S_POST:
      if (hit(k, KB_OK)) {
        uint32_t dh = car.seed ^ (uint32_t)car.week * 2654435761u ^ (uint32_t)car.year * 1597334677u;
        if (car.week >= WK_OFFSEASON && !car.jobs_done) {
          go(S_JOBS);
        } else if ((dh & 1u) == 0 && car.week < WK_OFFSEASON) {
          dil_id = (int)((dh >> 1) % DIL_COUNT);
          go(S_DILEMMA);
        } else {
          go(S_HUB);
        }
      }
      break;
    case S_DILEMMA:
      if (hit(k, KB_LEFT) || hit(k, KB_RIGHT) || hit(k, KB_UP) || hit(k, KB_DOWN)) sel ^= 1, dirty = true;
      if (hit(k, KB_OK)) apply_dilemma(sel);
      break;
    case S_JOBS: {
      int opts = car.fired ? 3 : 4;
      nav(k, opts);
      if (hit(k, KB_OK)) {
        int chosen = car.fired ? car.job_offers[sel] : (sel == 0 ? car.team : car.job_offers[sel - 1]);
        accept_job_offer(&car, chosen);
        save();
        go(S_DRAFT);
      }
      break;
    }
    case S_ASK:
      if (hit(k, KB_LEFT) || hit(k, KB_RIGHT) || hit(k, KB_UP) || hit(k, KB_DOWN)) ask_sel ^= 1, dirty = true;
      if (hit(k, KB_OK)) act_ask(ask_sel == 0);
      else if (hit(k, KB_BACK)) act_ask(false);
      break;
  }
}

/* ------------------------------------------------------------------ drawing */
static void header(const char *title) {
  if (gfx_y0 >= 22) return;
  dr_text(F_TECMO, 8, 7, title, C_YELLOW);
  if (car.has && scr != S_TITLE && scr != S_TEAM && scr != S_DIFF && scr != S_POST) {
    char b[16];
    snprintf(b, sizeof b, "%d", car.cc);
    int w = dr_text_w(F_TECMO, b);
    dr_text(F_TECMO, SCREEN_W - 8 - w, 7, b, C_WHITE);
    dr_spr(SPR_CREDIT, SCREEN_W - 26 - w, 6, false, NULL, 1);
  }
  gfx_fill(6, 21, SCREEN_W - 12, 2, C_WHITE);
}

static void coach_short(const Coach *co, char *out, int cap) {
  char full[40];
  coach_name(co, full, sizeof full);
  const char *sp = strchr(full, ' ');
  if (sp && sp[1]) snprintf(out, (size_t)cap, "%c. %s", full[0], sp + 1);
  else snprintf(out, (size_t)cap, "%s", full);
  while (out[0] && dr_text_w(F_SMALL, out) > 94) out[strlen(out) - 1] = 0;
}

static void row_focus(int x, int y, int w, int h, bool focus) {
  if (!focus) return;
  gfx_fill(x, y, w, h, RGB(125, 0, 0));
  gfx_fill(x, y, w, 1, C_RED);
  gfx_fill(x, y + h - 1, w, 1, C_RED);
  gfx_fill(x, y, 1, h, C_RED);
  gfx_fill(x + w - 1, y, 1, h, C_RED);
}

static void wrap(int f, int x, int y, int w, const char *s, color_t c) {
  char line[64];
  int n = 0, lh = dr_line_h(f) + 4;
  while (*s) {
    const char *e = s;
    int last = -1;
    n = 0;
    while (*e && *e != '\n' && n < 63) {
      line[n++] = *e;
      line[n] = 0;
      if (*e == ' ') last = n - 1;
      if (dr_text_w(f, line) > w) {
        if (last > 0) { n = last; e = s + last; }
        else { n--; e--; }
        break;
      }
      e++;
    }
    line[n] = 0;
    dr_text(f, x, y, line, c);
    y += lh;
    s = e;
    while (*s == ' ' || *s == '\n') s++;
  }
}

static void d_title(void) {
  dr_spr(SPR_TITLE, 0, 0, false, NULL, 1);
  static const char *const L[] = {"Continue", "New Game", "Guide", "Credits"};
  for (int i = 0; i < 4; i++) dr_button(6 + i * 78, 201, 74, 20, L[i], sel == i, i || has_save);
  dr_keyline("Arrows=Choose|OK=Select|Home=Quit");
}

static void helmet(int team, int x, int y, int scale) {
  uint16_t pal[12];
  dr_team_pal(pal, team, 0);
  dr_spr(SPR_HELMET, x, y, false, pal, scale);
}

static void d_team(void) {
  header("Choose your team");
  const TeamDef *t = &RB_TEAMS[pick_team];
  dr_box(20, 32, 280, 164, C_BACK);
  helmet(pick_team, 160, 84, 2);
  dr_spr(SPR_ARROW_L, 44, 84, false, NULL, 2);
  dr_spr(SPR_ARROW_R, 276, 84, false, NULL, 2);
  dr_text_c(F_BIG, 160, 136, t->name, C_WHITE);
  static const char *const CONF[2] = {"AFC", "NFC"}, *const DIV[4] = {"East", "West", "North", "South"};
  char b[32];
  snprintf(b, sizeof b, "%s %s", CONF[t->conf & 1], DIV[t->div & 3]);
  dr_text_c(F_SMALL, 160, 160, b, C_YELLOW);
  dr_text(F_SMALL, 60, 178, "Offense", C_OFF);
  dr_stars(116, 177, t->off);
  dr_text(F_SMALL, 172, 178, "Defense", C_DEF);
  dr_stars(228, 177, t->def);
  snprintf(b, sizeof b, "%d/32", pick_team + 1);
  dr_text_c(F_SMALL, 160, 206, b, C_WHITE);
  dr_keyline("Arrows=Team|OK=Choose|Back=Back");
}

static void d_diff(void) {
  header("Difficulty");
  static const char *const L[5] = {"Dynamic", "Easy", "Medium", "Hard", "Extreme"};
  dr_button_font(L, 5, 140);
  for (int i = 0; i < 5; i++) dr_button(90, 34 + i * 31, 140, 25, L[i], sel == i, true);
  dr_text_c(F_SMALL, 160, 198, sel == 4 ? "Extreme: elite 5-star opponents." : "Dynamic follows your results.", C_WHITE);
  dr_keyline("Arrows=Choose|OK=Start|Back=Back");
}

static void d_guide(void) {
  static const char *const T[] = {"Offense", "Passing", "Running", "Your team"};
  static const char *const B[] = {
      "Coin toss sets kickoff. Return kickoffs & punts with Arrows, OK juke, Shift dive.\n"
      "Pre-snap: OK to pass, Shift to hand off, Alpha for audible, Var/Toolbox for timeout.",
      "The quarterback drops back. Arrows move the aim. OK throws, Shift throws a fast low bullet.\n"
      "Aim behind him and press OK to scramble.",
      "Arrows steer the runner. OK jukes past a tackle, Shift dives forward.\n"
      "On 4th down choose a kick or go for it. Trailing in Q4 lets you try an onside kick.",
      "Win games for credits. Upgrade facilities, hire coaches with traits, trade stars for picks, and scout rookies in the draft.\n"
      "Back pauses. Home saves and quits."};
  header(T[page & 3]);
  dr_box(14, 32, 292, 176, C_BACK);
  wrap(F_SMALL, 26, 44, 268, B[page & 3], C_WHITE);
  char b[8];
  snprintf(b, sizeof b, "%d/4", page + 1);
  dr_text_c(F_SMALL, 160, 194, b, C_YELLOW);
  dr_keyline("OK=Next|Left=Previous|Back=Skip");
}

static void d_hub(void) {
  const TeamDef *t = &RB_TEAMS[car.team];
  char b[48];
  header(t->name);
  const Rec *r = &car.rec[car.team];
  snprintf(b, sizeof b, "Year %d  %s", car.year, league_week_name(car.week));
  dr_text(F_SMALL, 10, 28, b, C_WHITE);
  snprintf(b, sizeof b, "%d-%d-%d", r->w, r->l, r->t);
  dr_text_r(F_SMALL, 310, 28, b, C_WHITE);
  /* next game */
  dr_box(150, 40, 162, 92, C_BACK);
  bool home = true;
  int opp = car.week < WK_OFFSEASON ? league_opponent(&car, &home) : -1;
  if (car.week >= WK_OFFSEASON) {
    dr_text_c(F_TECMO, 231, 52, "Offseason", C_YELLOW);
    snprintf(b, sizeof b, "Draft round %d", car.draft_round ? car.draft_round : 1);
    dr_text_c(F_SMALL, 231, 76, b, C_WHITE);
    dr_spr(SPR_CUP, 231, 112, false, NULL, 1);
  } else if (opp < 0) {
    dr_text_c(F_TECMO, 231, 52, car.week > 18 ? "Playoff bye" : "Bye week", C_YELLOW);
    dr_text_c(F_SMALL, 231, 76, "No game this week", C_WHITE);
  } else {
    dr_text_c(F_SMALL, 231, 46, car.week > 18 ? league_week_name(car.week) : "Next Game", C_YELLOW);
    helmet(car.team, 188, 84, 1);
    helmet(opp, 274, 84, 1);
    dr_text_c(F_SMALL, 231, 84, home ? "vs" : "at", C_WHITE);
    dr_text_c(F_SMALL, 188, 110, t->tla, C_WHITE);
    dr_text_c(F_SMALL, 274, 110, RB_TEAMS[opp].tla, C_WHITE);
    const Rec *o = &car.rec[opp];
    snprintf(b, sizeof b, "%d-%d-%d", o->w, o->l, o->t);
    dr_text_c(F_SMALL, 274, 120, b, C_WHITE);
    snprintf(b, sizeof b, "%d-%d-%d", r->w, r->l, r->t);
    dr_text_c(F_SMALL, 188, 120, b, C_WHITE);
  }
  /* the club */
  dr_box(150, 134, 162, 80, C_BACK);
  snprintf(b, sizeof b, "Fans %d%%", car.fans);
  dr_text(F_SMALL, 160, 141, b, C_WHITE);
  snprintf(b, sizeof b, "Salary $%d.%dM / $%dM", league_payroll(&car) / 10, league_payroll(&car) % 10, car.cap / 10);
  dr_text(F_SMALL, 160, 154, b, C_WHITE);
  snprintf(b, sizeof b, "Offense");
  dr_text(F_SMALL, 160, 167, b, C_OFF);
  dr_stars(224, 166, league_off(&car, car.team));
  dr_text(F_SMALL, 160, 180, "Defense", C_DEF);
  dr_stars(224, 179, league_def(&car, car.team));
  if (car.last_week) {
    snprintf(b, sizeof b, "Last: %s %d-%d %s", car.last_us > car.last_them ? "W" : car.last_us < car.last_them ? "L" : "T",
             car.last_us, car.last_them, RB_TEAMS[car.last_opp].tla);
    dr_text(F_SMALL, 160, 197, b, C_YELLOW);
  }
  const char *play = car.week >= WK_OFFSEASON ? "Draft" : opp < 0 ? "Skip Week" : "Play";
  const char *L[5] = {play, "Roster", "Front Office", "Standings", "Settings"};
  dr_button_font(L, 5, 130);
  for (int i = 0; i < 5; i++) dr_button(10, 42 + i * 32, 130, 26, L[i], sel == i, true);
  dr_keyline("Arrows=Choose|OK=Select|Back=Title");
}

static int cond_icon(const Star *s) {
  int c = condition_of(s->cond); /* 0 injured .. 6 perfect */
  return c == 0 ? 0 : c <= 2 ? 1 : c == 3 ? 2 : c <= 5 ? 3 : 4;
}

static void star_row(const Star *s, int y, bool focus, int right_val, bool show_cost) {
  char b[32], nm[24];
  row_focus(6, y - 2, 308, 17, focus);
  dr_text(F_SMALL, 10, y + 2, POS_TLA[s->pos], C_YELLOW);
  star_name(s, nm, sizeof nm);
  dr_text(F_SMALL, 34, y + 2, nm, C_WHITE);
  dr_stars(140, y + 1, league_star_value(s));
  if (show_cost) {
    snprintf(b, sizeof b, "%dy $%d.%dM", s->age, s->salary / 10, s->salary % 10);
    dr_text(F_SMALL, 200, y + 2, b, C_WHITE);
    snprintf(b, sizeof b, "%d", right_val);
    dr_text_r(F_SMALL, 296, y + 2, b, C_WHITE);
    dr_spr(SPR_CREDIT, 305, y + 5, false, NULL, 1);
  } else {
    dr_spr(SPR_CONDITION + cond_icon(s), 210, y, false, NULL, 1);
    dr_spr(SPR_ATTITUDE + attitude_of(s->morale), 232, y, false, NULL, 1);
    if (s->injury) dr_text(F_SMALL, 252, y + 2, "Inj", C_DEF);
    else if (s->flags & PF_RESTING) dr_text(F_SMALL, 252, y + 2, "Rest", C_OFF);
    if (s->points) dr_spr(SPR_XP, 290, y, false, NULL, 1);
    if (s->flags & PF_ROOKIE) dr_spr(SPR_ROOKIE, 300, y, false, NULL, 1);
  }
}

static void d_roster(void) {
  header("Roster");
  for (int i = 0; i < car.nroster; i++) star_row(&car.roster[i], 30 + i * 19, sel == i, 0, false);
  if (!car.nroster) dr_text_c(F_SMALL, 160, 100, "No star players", C_WHITE);
  dr_keyline("Arrows=Choose|OK=Profile|Back=Back");
}

static void d_profile(void) {
  const Star *s = &car.roster[profile];
  char b[48], nm[24];
  star_name(s, nm, sizeof nm);
  header(nm);
  snprintf(b, sizeof b, "%s  Age %d  Level %d", POS_NAME[s->pos], s->age, s->level);
  dr_text(F_SMALL, 10, 28, b, C_WHITE);
  dr_stars(250, 27, league_star_value(s));
  static const char *const A[4] = {"Speed", "Strength", NULL, "Stamina"};
  for (int i = 0; i < 4; i++) {
    int y = 46 + i * 20;
    row_focus(6, y - 3, 200, 18, sel == i);
    dr_text(F_SMALL, 12, y + 1, A[i] ? A[i] : SKILL_NAME[s->pos], C_WHITE);
    dr_bar(90, y + 1, 100, 9, s->at[i], 10, C_YELLOW);
    snprintf(b, sizeof b, "%d", s->at[i]);
    dr_text(F_SMALL, 194, y + 1, b, C_WHITE);
  }
  dr_box(214, 40, 98, 82, C_BACK);
  dr_spr(SPR_XP, 222, 48, false, NULL, 1);
  snprintf(b, sizeof b, "%d/%d", s->xp, s->level * 100);
  dr_text(F_SMALL, 236, 49, b, C_WHITE);
  snprintf(b, sizeof b, "Points %d", s->points);
  dr_text(F_SMALL, 222, 64, b, s->points ? C_YELLOW : C_WHITE);
  dr_spr(SPR_CONDITION + cond_icon(s), 222, 78, false, NULL, 1);
  static const char *const C[7] = {"Injured", "Exhausted", "Tired", "Ok", "Good", "Great", "Perfect"};
  dr_text(F_SMALL, 240, 80, C[condition_of(s->cond)], C_WHITE);
  dr_spr(SPR_ATTITUDE + attitude_of(s->morale), 222, 94, false, NULL, 1);
  dr_text(F_SMALL, 240, 96, attitude_name(s->morale), C_WHITE);
  snprintf(b, sizeof b, "Contract %d yrs, $%d.%dM", s->years, s->salary / 10, s->salary % 10);
  dr_text(F_SMALL, 12, 132, b, C_WHITE);
  snprintf(b, sizeof b, "Season %d yds %d TD  Career %d yds %d TD", s->s_yds, s->s_td, s->c_yds, s->c_td);
  dr_text(F_SMALL, 12, 146, b, C_WHITE);
  if (s->injury) {
    snprintf(b, sizeof b, "Injured: out %d week%s", s->injury, s->injury > 1 ? "s" : "");
    dr_text(F_SMALL, 12, 160, b, C_DEF);
  }
  char ext[24], trd[20];
  snprintf(ext, sizeof ext, "Ext %d", extend_cost(s));
  snprintf(trd, sizeof trd, "Trade R%d", trade_pick_round(s));
  const char *L[4] = {(s->flags & PF_RESTING) ? "Play" : "Rest", ext, trd, "Cut"};
  dr_button_font(L, 4, 70);
  for (int i = 0; i < 4; i++) dr_button(10 + i * 76, 176, 70, 24, L[i], sel == 4 + i, true);
  if (toast[0]) dr_text_c(F_SMALL, 160, 208, toast, C_YELLOW);
  dr_keyline(sel < 4 ? "Arrows=Choose|OK=Spend point|Back=Back" : "Arrows=Choose|OK=Select|Back=Back");
}

static void d_office(void) {
  header("Front Office");
  static const char *const F[3] = {"Stadium", "Training Facilities", "Rehab Facilities"};
  char b[48];
  dr_text(F_SMALL, 10, 28, "Facilities", C_YELLOW);
  for (int i = 0; i < 3; i++) {
    int y = 42 + i * 22;
    row_focus(6, y - 3, 308, 19, sel == i);
    dr_text(F_SMALL, 12, y + 2, F[i], C_WHITE);
    dr_bar(158, y + 2, 60, 9, car.fac[i], 5, C_YELLOW);
    if (car.fac[i] < 5) snprintf(b, sizeof b, "Upgrade %d", fac_cost(&car, i));
    else snprintf(b, sizeof b, "Max");
    dr_text_r(F_SMALL, 296, y + 2, b, car.fac_week[i] == car.week ? 0x8410 : C_WHITE);
    if (car.fac[i] < 5) dr_spr(SPR_CREDIT, 305, y + 5, false, NULL, 1);
  }
  dr_text(F_SMALL, 10, 112, "Coordinators", C_YELLOW);
  const Coach *co[2] = {&car.oc, &car.dc};
  for (int i = 0; i < 2; i++) {
    int y = 126 + i * 22;
    row_focus(6, y - 3, 308, 19, sel == 3 + i);
    dr_text(F_SMALL, 12, y + 2, i ? "Defense" : "Offense", i ? C_DEF : C_OFF);
    coach_short(co[i], b, sizeof b);
    dr_text(F_SMALL, 72, y + 2, b, C_WHITE);
    const char *tr = coach_trait_name(co[i]->trait);
    if (tr[0]) dr_text(F_SMALL, 174, y + 2, tr, C_YELLOW);
    dr_stars(244, y + 1, co[i]->rating);
  }
  row_focus(6, 176, 308, 19, sel == 5);
  snprintf(b, sizeof b, "Free Agents (%d)", car.nfa);
  dr_text(F_SMALL, 12, 181, b, C_WHITE);
  if (toast[0]) dr_text_c(F_SMALL, 160, 202, toast, C_YELLOW);
  dr_keyline("Arrows=Choose|OK=Select|Back=Back");
}

static void d_hire(void) {
  header(hire_side ? "Defense Coach" : "Offense Coach");
  char b[40];
  const Coach *cur = hire_side ? &car.dc : &car.oc;
  coach_short(cur, b, sizeof b);
  dr_text(F_SMALL, 10, 30, "Now:", C_YELLOW);
  dr_text(F_SMALL, 44, 30, b, C_WHITE);
  dr_stars(240, 29, cur->rating);
  for (int i = 0; i < HIRE_MAX; i++) {
    const Coach *h = &car.hire[hire_side][i];
    int y = 56 + i * 24;
    row_focus(6, y - 4, 308, 20, sel == i);
    coach_short(h, b, sizeof b);
    dr_text(F_SMALL, 12, y + 2, b, C_WHITE);
    const char *tr = coach_trait_name(h->trait);
    if (tr[0]) dr_text(F_SMALL, 114, y + 2, tr, C_YELLOW);
    else { snprintf(b, sizeof b, "Age %d", h->age); dr_text(F_SMALL, 114, y + 2, b, C_WHITE); }
    dr_stars(198, y + 1, h->rating);
    snprintf(b, sizeof b, "%d", coach_cost(h));
    dr_text_r(F_SMALL, 296, y + 2, b, C_WHITE);
    dr_spr(SPR_CREDIT, 305, y + 5, false, NULL, 1);
  }
  if (toast[0]) dr_text_c(F_SMALL, 160, 200, toast, C_YELLOW);
  dr_keyline("Arrows=Choose|OK=Hire|Back=Back");
}

static void d_fa(void) {
  header("Free Agents");
  char b[40];
  snprintf(b, sizeof b, "Roster %d/%d   Salary $%d.%dM / $%dM", car.nroster, ROSTER_MAX, league_payroll(&car) / 10,
           league_payroll(&car) % 10, car.cap / 10);
  dr_text(F_SMALL, 10, 28, b, C_WHITE);
  for (int i = 0; i < car.nfa; i++) star_row(&car.fa[i], 46 + i * 20, sel == i, star_cc_cost(&car.fa[i]), true);
  if (!car.nfa) dr_text_c(F_SMALL, 160, 100, "No free agents this week", C_WHITE);
  if (toast[0]) dr_text_c(F_SMALL, 160, 200, toast, C_YELLOW);
  dr_keyline("Arrows=Choose|OK=Sign|Back=Back");
}

static void d_standings(void) {
  static const char *const CONF[2] = {"AFC", "NFC"}, *const DIV[4] = {"East", "West", "North", "South"};
  char b[64];
  int conf = sel2 / 4, div = sel2 % 4;
  snprintf(b, sizeof b, "%s %s", CONF[conf], DIV[div]);
  header("Standings");
  dr_text_c(F_TECMO, 160, 32, b, C_WHITE);
  dr_spr(SPR_ARROW_L, 90, 36, false, NULL, 1);
  dr_spr(SPR_ARROW_R, 230, 36, false, NULL, 1);
  dr_box(14, 50, 292, 104, C_BACK);
  dr_text(F_SMALL, 160, 58, "W", C_YELLOW);
  dr_text(F_SMALL, 184, 58, "L", C_YELLOW);
  dr_text(F_SMALL, 208, 58, "T", C_YELLOW);
  dr_text(F_SMALL, 232, 58, "PF", C_YELLOW);
  dr_text(F_SMALL, 266, 58, "PA", C_YELLOW);
  uint8_t d[4];
  league_sorted_division(&car, conf, div, d);
  for (int i = 0; i < 4; i++) {
    int t = d[i], y = 76 + i * 18;
    const Rec *r = &car.rec[t];
    if (t == car.team) row_focus(18, y - 3, 284, 16, true);
    gfx_fill(26, y, 10, 8, RB_TEAMS[t].helm);
    dr_text(F_SMALL, 42, y, RB_TEAMS[t].name, C_WHITE);
    snprintf(b, sizeof b, "%d", r->w);
    dr_text(F_SMALL, 160, y, b, C_WHITE);
    snprintf(b, sizeof b, "%d", r->l);
    dr_text(F_SMALL, 184, y, b, C_WHITE);
    snprintf(b, sizeof b, "%d", r->t);
    dr_text(F_SMALL, 208, y, b, C_WHITE);
    snprintf(b, sizeof b, "%d", r->pf);
    dr_text(F_SMALL, 232, y, b, C_WHITE);
    snprintf(b, sizeof b, "%d", r->pa);
    dr_text(F_SMALL, 266, y, b, C_WHITE);
  }
  if (car.week > 18) {
    dr_text(F_SMALL, 14, 162, "Playoffs", C_YELLOW);
    for (int c = 0; c < 2; c++)
      for (int s = 0; s < 7; s++) {
        int t = car.seeds[c * 7 + s];
        snprintf(b, sizeof b, "%d %s", s + 1, RB_TEAMS[t].tla);
        dr_text(F_SMALL, 14 + s * 42, 176 + c * 14, b, (car.alive >> t & 1u) ? C_WHITE : 0x8410);
      }
  } else {
    int rk = league_live_conf_rank(&car, car.team);
    snprintf(b, sizeof b, "Conference rank: #%d (top 7 make playoffs)", rk);
    dr_text_c(F_SMALL, 160, 172, b, rk <= 7 ? C_YELLOW : C_WHITE);
  }
  dr_keyline("Left/Right=Division|Back=Back");
}

static void d_draft(void) {
  char b[48];
  snprintf(b, sizeof b, "Draft Round %d", car.draft_round ? car.draft_round : 1);
  header(b);
  snprintf(b, sizeof b, "Roster %d/%d  Picks %d  Scouts %d", car.nroster, ROSTER_MAX,
           car.picks[(car.draft_round ? car.draft_round : 1) - 1], car.scout_left);
  dr_text(F_SMALL, 10, 28, b, C_WHITE);
  for (int i = 0; i < car.ndraft; i++) {
    const Star *s = &car.draft[i];
    int y = 42 + i * 18;
    char nm[24];
    bool sc = (car.scouted & (1u << i)) != 0;
    row_focus(6, y - 2, 308, 17, sel == i);
    dr_text(F_SMALL, 10, y + 2, POS_TLA[s->pos], C_YELLOW);
    star_name(s, nm, sizeof nm);
    dr_text(F_SMALL, 34, y + 2, nm, C_WHITE);
    dr_stars(138, y + 1, sc ? s->pot : league_star_value(s));
    if (sc) {
      snprintf(b, sizeof b, "POT %d.%d", s->pot / 2, (s->pot & 1) * 5);
      dr_text(F_SMALL, 206, y + 2, b, C_YELLOW);
    } else {
      snprintf(b, sizeof b, "Age %d", s->age);
      dr_text(F_SMALL, 206, y + 2, b, C_WHITE);
    }
    snprintf(b, sizeof b, "$%d.%dM", s->salary / 10, s->salary % 10);
    dr_text_r(F_SMALL, 308, y + 2, b, C_WHITE);
  }
  dr_button(90, 190, 140, 22, "Skip Round", sel == car.ndraft, true);
  if (toast[0]) dr_text_c(F_SMALL, 160, 179, toast, C_YELLOW);
  dr_keyline("Arrows=Choose|OK=Draft|Alpha=Scout|Back=Hub");
}

static void d_settings(void) {
  header("Settings");
  static const char *const D[5] = {"Dynamic", "Easy", "Medium", "Hard", "Extreme"};
  char b[32];
  char q[32];
  snprintf(b, sizeof b, "Difficulty: %s", D[car.diff <= 4 ? car.diff : 0]);
  snprintf(q, sizeof q, "Quarter: %d min", car.qtr);
  const char *L[3] = {b, q, "New Career"};
  dr_button_font(L, 3, 260);
  for (int i = 0; i < 3; i++) dr_button(30, 44 + i * 40, 260, 28, L[i], sel == i, true);
  dr_keyline("Arrows=Choose|OK=Change|Back=Back");
}

static void d_credits(void) {
  header("Credits");
  dr_box(14, 32, 292, 176, C_BACK);
  wrap(F_SMALL, 26, 44, 268,
       "Inspired by Retro Bowl by New Star Games, not affiliated with them.\n"
       "Pictures, team data, names and texts from the game's files.\n"
       "Fonts: Emulogic by Freaky Fonts, 8-bit Operator+ by GrandChaos9000.\n"
       "Made as part of NumPlay.",
       C_WHITE);
  dr_keyline("Back=Back");
}

static void d_pause(void) {
  gfx_fill_alpha(0, 0, SCREEN_W, SCREEN_H, C_BLACK, 150);
  dr_box(80, 60, 160, 110, C_BACK);
  dr_text_c(F_TECMO, 160, 70, "Paused", C_YELLOW);
  static const char *const P[2] = {"Resume", "Quit Game"};
  dr_button_font(P, 2, 120);
  dr_button(100, 92, 120, 26, P[0], sel == 0, true);
  dr_button(100, 128, 120, 26, P[1], sel == 1, true);
  dr_keyline("Arrows=Choose|OK=Select|Back=Resume");
}

static void d_post(void) {
  const char *t = post_won > 0 ? "Victory" : post_won < 0 ? "Defeat" : "Tie";
  if (car.last_week == WK_BOWL && post_won > 0) t = "Retro Bowl Champs!";
  header(t);
  int sx = (SCREEN_W - 208) / 2, sy = 30;
  dr_spr(SPR_SCOREBOARD, sx, sy, false, NULL, 1);
  static const int COLX[6] = {0, 64, 89, 114, 139, 164};
  char b[48];
  for (int side = 0; side < 2; side++) {
    int ry = sy + side * 43 + 9, team = side ? car.last_opp : car.team;
    dr_text_c(F_TECMO, sx + 32, ry + 1, RB_TEAMS[team].tla, C_WHITE);
    for (int q = 0; q < 4; q++) {
      int qv = m.qs[side][q] + (q == 3 ? m.qs[side][4] : 0);
      snprintf(b, sizeof b, "%d", qv);
      int qf = qv >= 10 ? F_SMALL : F_TECMO;
      dr_text_c(qf, sx + COLX[q + 1] + 12, ry + (qf == F_SMALL ? 3 : 1), b, C_WHITE);
    }
    snprintf(b, sizeof b, "%d", m.score[side]);
    dr_text_c(F_TECMO, sx + COLX[5] + 22, ry + 1, b, C_YELLOW);
    dr_text_c(F_SMALL, sx + 104, ry + 23, RB_TEAMS[team].name, C_WHITE);
  }
  snprintf(b, sizeof b, "Passing %d/%d, %d yds   Rushing %d yds", m.pass_cmp, m.pass_att, m.pass_yds, m.rush_yds);
  dr_text_c(F_SMALL, 160, 126, b, C_WHITE);
  snprintf(b, sizeof b, "Touchdowns %d  Interceptions %d  Sacks %d", m.tds, m.ints, m.sacks);
  dr_text_c(F_SMALL, 160, 140, b, C_WHITE);
  if (post_cc > 0) {
    snprintf(b, sizeof b, "+%d coaching credit%s", post_cc, post_cc > 1 ? "s" : "");
    dr_spr(SPR_CREDIT, 100, 157, false, NULL, 1);
    dr_text(F_SMALL, 116, 158, b, C_YELLOW);
  }
  if (car.week == WK_OFFSEASON && car.last_week >= 18) {
    const char *e = car.last_week == WK_BOWL && post_won > 0 ? "You won the Retro Bowl!" :
                    car.last_week == 18 ? "You didn't make the playoffs this year." : "Your season is over.";
    dr_text_c(F_SMALL, 160, 178, e, C_WHITE);
    if (car.last_week == WK_BOWL && post_won > 0) dr_spr(SPR_TROPHY, 160, 212, false, NULL, 1);
  } else if (car.week == WK_WILDCARD && car.last_week == 18) {
    dr_text_c(F_SMALL, 160, 178, "You made the playoffs!", C_WHITE);
  }
  dr_keyline("OK=Continue");
}

static void d_dilemma(void) {
  static const char *const Q[DIL_COUNT] = {
    "Fans want a stadium rally before next week's game.",
    "A star player was spotted out late before practice.",
    "Your coordinator asks for an extra film and drill day.",
    "A local sponsor offers coaching credits for an ad shoot.",
    "The locker room asks you to host a team dinner.",
    "Press asks who deserves credit for recent play.",
    "A youth charity asks for free game tickets.",
    "Training staff suggests cryo recovery tubs this week.",
    "Supporters ask for an open stadium practice.",
    "A veteran broke the team dress code on the bus.",
    "A retired legend offers a guest clinic for your roster.",
    "Media questions your starting QB after last week.",
    "Coordinators want a full-pads tackling session.",
    "The city asks your club to sponsor a youth camp.",
    "Owners want to raise ticket prices for next week.",
    "Supporters ask for a free autograph day after practice.",
    "Staff suggests a charter flight for the road trip.",
    "A rookie missed hotel curfew before the road game.",
    "Broadcasters ask to mic up your captain this week.",
    "Captains ask to upgrade the locker room lounge.",
    "Assistants want a live red-zone scrimmage session.",
    "Veterans want a players-only locker room meeting.",
    "A network offers credits for a late-night promo shoot.",
    "A rival team offers a 2nd-round draft pick for a star.",
  };
  static const char *const EA[DIL_COUNT] = {
    "Host: -1 CC, +Fans",
    "Fine: +1 CC, -Morale",
    "Drill: +XP, -Cond",
    "Accept: +2 CC, -Fans",
    "Host: -1 CC, +Morale",
    "Praise: +Fans, -Morale",
    "Sell: +1 CC, -Fans",
    "Rent: -2 CC, +Cond",
    "Open: +Fans, +XP, -Cond",
    "Fine: +2 CC, -Morale",
    "Hire: -1 CC, +Morale, +XP",
    "Back QB: +Morale, -Fans",
    "Pads: +1 CC, +XP, -Cond",
    "Fund: -1 CC, +Fans, +Morale",
    "Raise: +2 CC, -Fans, -Morale",
    "Host: +Fans, +Morale",
    "Fly: -1 CC, +Cond",
    "Fine: +1 CC, +Cond, -Morale",
    "Mic: +Fans, +XP",
    "Build: -2 CC, +Fans, +Morale",
    "Run: +1 CC, +XP, -Fans, -Cond",
    "Allow: +Morale, -Cond",
    "Film: +2 CC, -Morale, -Cond",
    "Trade: +Rd2 Pick, -Fans",
  };
  static const char *const EB[DIL_COUNT] = {
    "Skip: -Fans",
    "Back: +Morale, -Fans",
    "Rest: +Cond",
    "Skip: +Fans",
    "Skip: -Morale",
    "Back: +Morale, -Fans",
    "Give: +Fans, +Morale",
    "Skip: -Cond",
    "Close: +Cond, -Fans",
    "Warn: +Morale",
    "Pass: +Cond, -Morale",
    "Blame: +Fans, -Morale",
    "Light: +Cond, +Morale",
    "Pass: -Fans",
    "Keep: +Fans, +Morale",
    "Skip: +1 CC, -Fans",
    "Bus: +XP, -Morale",
    "Warn: +Morale, -Cond",
    "Skip: +Morale, -Fans",
    "Pass: -Fans",
    "Skip: +Fans, +Cond",
    "Rest: +Cond, -Morale",
    "Pass: +Fans, +Morale",
    "Keep: +Morale",
  };
  static const char *const A[DIL_COUNT] = {
    "Host", "Fine", "Drill", "Take", "Host", "Fans", "Sell", "Rent",
    "Open", "Fine", "Hire", "Back", "Pads", "Fund", "Raise", "Host",
    "Fly", "Fine", "Mic", "Build", "Run", "Allow", "Film", "Trade",
  };
  static const char *const B[DIL_COUNT] = {
    "Skip", "Back", "Rest", "Skip", "Skip", "Back", "Give", "Skip",
    "Close", "Warn", "Pass", "Blame", "Light", "Pass", "Keep", "Skip",
    "Bus", "Warn", "Skip", "Pass", "Skip", "Rest", "Pass", "Keep",
  };
  int d = dilemma_index();
  header(d == DIL_TRADE ? "Trade Offer" : "Coach Dilemma");
  dr_box(16, 36, 288, 160, C_BACK);
  char tb[96];
  const char *qtxt = Q[d];
  if (d == DIL_TRADE) {
    int ti = pick_trade_target();
    if (ti >= 0) {
      char nm[26];
      star_name(&car.roster[ti], nm, sizeof nm);
      snprintf(tb, sizeof tb, "Rival offers a 2nd-round pick for [%s] %s.", POS_TLA[car.roster[ti].pos], nm);
      qtxt = tb;
    }
  }
  wrap(F_SMALL, 28, 46, 264, qtxt, C_WHITE);
  dr_text_c(F_SMALL, 160, 102, EA[d], C_YELLOW);
  dr_text_c(F_SMALL, 160, 118, EB[d], C_GREY);
  const char *L[2] = {A[d], B[d]};
  dr_button_font(L, 2, 124);
  dr_button(28, 146, 124, 32, L[0], sel == 0, true);
  dr_button(168, 146, 124, 32, L[1], sel == 1, true);
  dr_keyline("Arrows=Choose|OK=Decide");
}

static void d_jobs(void) {
  header(car.fired ? "Fired! New Job" : "Job Offers");
  dr_text_c(F_SMALL, 160, 28, car.fired ? "The board let you go. Pick your next club." : "Stay with your club or take a new offer.", C_WHITE);
  int opts = car.fired ? 3 : 4;
  for (int i = 0; i < opts; i++) {
    int t = car.fired ? car.job_offers[i] : (i == 0 ? car.team : car.job_offers[i - 1]);
    int y = 50 + i * 36;
    row_focus(14, y - 4, 292, 30, sel == i);
    gfx_fill(22, y + 4, 14, 12, RB_TEAMS[t].helm);
    char b[40];
    snprintf(b, sizeof b, "%s%s", RB_TEAMS[t].name, (!car.fired && i == 0) ? " (Stay)" : "");
    dr_text(F_SMALL, 44, y + 6, b, C_WHITE);
    dr_text(F_SMALL, 198, y + 1, "O", C_OFF);
    dr_stars(210, y, RB_TEAMS[t].off);
    dr_text(F_SMALL, 198, y + 13, "D", C_DEF);
    dr_stars(210, y + 12, RB_TEAMS[t].def);
  }
  dr_keyline("Arrows=Choose|OK=Accept");
}

static void d_ask(void) {
  gfx_fill_alpha(0, 0, SCREEN_W, SCREEN_H, C_BLACK, 150);
  dr_box(40, 70, 240, 96, C_BACK);
  wrap(F_SMALL, 56, 84, 208, ask_q, C_WHITE);
  dr_button(60, 124, 90, 26, "Yes", ask_sel == 0, true);
  dr_button(170, 124, 90, 26, "No", ask_sel == 1, true);
  dr_keyline("Arrows=Choose|OK=Select|Back=No");
}

static void scene(void *ctx) {
  int s = scr == S_ASK ? ask_back : scr;
  if (s != S_TITLE) gfx_fill(0, gfx_y0, SCREEN_W, gfx_y1 - gfx_y0, C_BACK);
  switch (s) {
    case S_TITLE: d_title(); break;
    case S_TEAM: d_team(); break;
    case S_DIFF: d_diff(); break;
    case S_GUIDE: d_guide(); break;
    case S_HUB: d_hub(); break;
    case S_ROSTER: d_roster(); break;
    case S_PROFILE: d_profile(); break;
    case S_OFFICE: d_office(); break;
    case S_HIRE: d_hire(); break;
    case S_FA: d_fa(); break;
    case S_STANDINGS: d_standings(); break;
    case S_DRAFT: d_draft(); break;
    case S_SETTINGS: d_settings(); break;
    case S_CREDITS: d_credits(); break;
    case S_POST: d_post(); break;
    case S_DILEMMA: d_dilemma(); break;
    case S_JOBS: d_jobs(); break;
  }
  if (scr == S_ASK) d_ask();
  (void)ctx;
}

/* ------------------------------------------------------------------ the loop */
void ui_init(uint16_t *strip, void *scratch) {
  gfx_buf = strip;
  gfx_clip_x0 = 0;
  gfx_clip_x1 = SCREEN_W;
  save_scratch(scratch);
  has_save = save_load(&car);
  scr = S_TITLE;
  sel = has_save ? 0 : 1;
  dirty = true;
  last_ms = plat_millis();
}

bool ui_frame(uint32_t keys, uint32_t now) {
  uint32_t dt = now - last_ms;
  last_ms = now;
  if (hit(keys, KB_HOME)) {
    if (scr == S_MATCH || scr == S_PAUSE || (scr == S_ASK && ask_back == S_PAUSE)) {
      game_save_snap(&car);
    }
    save();
    return false;
  }
  if (scr == S_MATCH) {
    if (hit(keys, KB_BACK)) {
      scr = S_PAUSE;
      sel = 0;
      dirty = true;
    } else {
      acc += 3 * (dt > 100 ? 100 : dt);
      int steps = 0;
      while (acc >= 50 && steps < 4) { /* 60 steps a second */
        game_step(keys, step_prev);
        step_prev = keys;
        acc -= 50;
        steps++;
        if (game_over()) break;
      }
      if (steps == 4) acc = 0;
      if (steps) dirty = true;
      if (game_over()) finish_match();
    }
  } else if (keys != prev) {
    dirty = true;
    input(keys);
    if (scr == S_MATCH) step_prev = keys;
  }
  prev = keys;
  return true;
}

bool ui_dirty(void) { return dirty; }

static void match_pause_scene(void *ctx) {
  draw_match_strip();
  if (scr == S_ASK) d_ask();
  else d_pause();
  (void)ctx;
}

void ui_draw(void) {
  dirty = false;
  if (scr == S_MATCH) { draw_match(); return; }
  if (scr == S_PAUSE || (scr == S_ASK && ask_back == S_PAUSE)) {
    gfx_render(match_pause_scene, NULL, 0, SCREEN_H);
    return;
  }
  gfx_render(scene, NULL, 0, SCREEN_H);
}
