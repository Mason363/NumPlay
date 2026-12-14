/* A Retro Bowl game: you play offense, the other team's drives are simulated. 60 steps a second, like the original. */
#ifndef RB_GAME_H
#define RB_GAME_H
#include <stdbool.h>
#include <stdint.h>
#include "league.h"

/* the field, in the field picture's pixels: 10 a yard, goal lines at 150 and 1150 */
#define FIELD_W 1300
#define ROOM_H 270      /* the crowd (33 rows) above the field picture (237 rows) */
#define FIELD_Y 33
#define FIELD_T 68      /* sidelines */
#define FIELD_B 232
#define FIELD_MID 150
#define GOAL_OWN 150
#define GOAL_OPP 1150
#define YARD_X(y) (150.0f + (y) * 10.0f)

enum { R_QB, R_RB, R_WR, R_TE, R_OL, R_DL, R_LB, R_DB, R_K, R_HOLD };
enum { A_STAND, A_RUN, A_AIM, A_THROW, A_HANDOFF, A_DIVE, A_FALL, A_DOWN, A_GETUP, A_JUMP, A_STIFF, A_KICK,
       A_PLACE, A_CELEB };
enum {
  PH_PRESNAP, PH_DROPBACK, PH_HANDOFF, PH_AIR, PH_RUN, PH_DEAD, PH_CHOICE, PH_KICK_POWER, PH_KICK_DIR,
  PH_KICK_FLIGHT, PH_OPP, PH_BREAK, PH_OVER
};
enum { CH_4TH, CH_PAT, CH_TOSS, CH_ONSIDE };
enum { WX_CLEAR, WX_RAIN, WX_SNOW };

#define MEN 24

typedef struct {
  float x, y, vx, vy;
  float accel;          /* px a step, the original's my_accel halved */
  float str, skl, spd;  /* 1..10 */
  uint8_t role, off, star, skin;
  uint8_t anim, flip, route, rpt;
  int8_t rsign, cover, foe, ball;
  uint8_t stiff, jumps;
  int16_t t, hold;      /* animation steps; OL/DL engagement */
} Man;

typedef struct {
  float x, y, z;        /* z: height in px */
  float sx, sy, tx, ty; /* thrown from, to */
  float peak;
  int16_t t, dur;
  uint8_t flying, bullet, kicked;
} Ball;

typedef struct {
  Career *c;
  int opp;
  bool home;
  uint8_t weather, wind, wind_dir; /* wind: 0..9 mph, 8 directions */
  int phase, t;                   /* steps in the phase */
  int score[2], qs[2][5];         /* us, them; per quarter (5: overtime) */
  int quarter, clock, clock_sub;  /* seconds left in the quarter */
  bool clock_run;                 /* still running before the snap */
  int runoff;
  int down;
  float los, first;               /* yards from our goal line */
  int timeouts, audibles;
  bool two_pt, pat;               /* a conversion is being played */
  int choice, choice_sel;
  Man men[MEN];
  int nmen, carrier, qb, target;
  Ball ball;
  float aimx, aimy, aimv;
  float camx, camy;
  float kpow, kdir, kdv;          /* kick meters */
  int kick_dist, kick_result;
  char msg[28], msg2[28];
  int msg_t;
  char comm[4][56];               /* the other team's drive, line by line */
  int ncomm, sim_step, sim_plays, sim_yard, sim_end;
  bool opp_ball_next;             /* the other team gets the ball after this */
  int next_los;
  bool sudden;                    /* overtime: next score wins */
  bool receive_2nd;               /* true if we receive the 2nd half kickoff */
  bool is_return;                 /* true during kickoff/punt return */
  bool offer_onside;              /* true to offer Kickoff vs Onside after score in Q4 */
  uint32_t rng, tick;
  GameStats gs;
  int pass_att, pass_cmp, pass_yds, rush_yds, ints, sacks, tds;
  uint16_t pal[2][14];            /* team colours: us, them */
  uint16_t ez_pal[16];            /* end zones: the home team's colour */
} Match;

extern Match m;

void game_start(Career *c);
void game_save_snap(Career *c);
bool game_resume_snap(Career *c);
void game_step(uint32_t keys, uint32_t prev);
bool game_over(void);
int game_star_index(int role, int nth);
int game_onside_chance(void);
void game_spot(float yard, int down); /* tests: a fresh play from a spot */
#endif
