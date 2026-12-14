/* The career: teams, season, star players, staff, facilities. Saved in retrobowl.sav, copied in retrobowl_saves.py. */
#ifndef RB_SAVE_H
#define RB_SAVE_H
#include <stdbool.h>
#include <stdint.h>

#define RB_MAGIC 0x32424452u /* "RDB2" */
#define RB_VERSION 4u
#define RB_SAVE_NAME "retrobowl.sav"
#define RB_COPY_NAME "retrobowl_saves.py"

#define ROSTER_MAX 10
#define FA_MAX 6
#define DRAFT_MAX 8
#define HIRE_MAX 3
#define WEEKS 18 /* 17 games and a bye */

enum { POS_QB = 0, POS_RB, POS_WR, POS_TE, POS_OL, POS_DL, POS_LB, POS_DB, POS_K, POS_COUNT };
enum { AT_SPD = 0, AT_STR, AT_SKL, AT_STM }; /* skill: throwing, catching, blocking, tackling or kicking */
enum { PF_ROOKIE = 1, PF_RESTING = 2 };

typedef struct {
  uint8_t pos, age;
  uint16_t first, last; /* Names_F1.txt, Names_L.txt */
  uint8_t at[4];        /* 1..10 */
  uint8_t pot;          /* draft potential, in half stars */
  uint8_t level, points;/* XP level, attribute points to spend */
  uint16_t xp;          /* toward level * 100 */
  uint8_t cond;         /* 0..100, 0 = injured */
  uint8_t morale;       /* 0..100 */
  uint8_t years;        /* contract years left */
  uint8_t salary;       /* $0.1M */
  uint8_t flags, injury;/* weeks out */
  uint16_t s_yds, s_td; /* this season */
  uint16_t c_yds, c_td; /* career */
} Star;

typedef struct {
  uint16_t first, last;
  uint8_t rating, age, years, trait; /* rating 1..10 */
} Coach;

typedef struct {
  uint8_t w, l, t, pad;
  uint16_t pf, pa;
} Rec;

enum { TRAIT_NONE = 0, TRAIT_LIKEABLE, TRAIT_TALENT, TRAIT_PHYSIO, TRAIT_FANFAV, TRAIT_COUNT };

typedef struct {
  uint8_t active;
  uint8_t opp, home, weather, wind, wind_dir;
  uint8_t quarter, down, timeouts, audibles;
  uint8_t los, first, opp_ball_next, sudden, receive_2nd;
  uint8_t pending;      /* 0=normal, 1=PAT, 2=onside, 3=toss, 4=opp_drive */
  uint8_t sim_yard, sim_step, sim_plays, sim_end, next_los;
  uint16_t clock;
  uint8_t score[2];
  uint8_t qs[2][5];
} MatchSnap;

typedef struct {
  uint8_t team;         /* 0..31 */
  uint8_t year;         /* 1.. */
  uint8_t week;         /* 1..18 regular, 19 wild card, 20 divisional, 21 conference, 22 Retro Bowl, 23 offseason */
  uint8_t diff;         /* 0 dynamic, 1 easy, 2 medium, 3 hard, 4 extreme */
  uint8_t qtr;          /* quarter length 1..3 minutes */
  uint8_t guide;        /* first-run guide shown */
  uint8_t fans;         /* 0..100 */
  uint8_t fac[3];       /* stadium, training, rehab 1..5 */
  uint8_t fac_week[3];  /* week of the last upgrade */
  uint8_t dyn;          /* dynamic difficulty 1..10 */
  uint8_t fa_week;      /* week the free agents were drawn */
  uint8_t draft_round;  /* 0 none, 1..3 */
  uint8_t picks[3];     /* draft picks per round */
  uint8_t bowls, scout_left;
  uint8_t scouted;      /* bitmask of scouted draft prospects */
  uint8_t jobs_done;    /* 1 once offseason job offer screen handled */
  uint8_t job_offers[3];/* offseason team offers */
  uint8_t fired;        /* 1 if fired after poor season */
  uint16_t cc;          /* coaching credits */
  uint16_t cap;         /* salary cap, $0.1M */
  uint16_t cw, cl;      /* career record */
  uint8_t sched_year;   /* Schedule17.txt season used, 0..11 */
  uint8_t seeds[14];    /* playoff field: 7 per conference, best first */
  uint8_t last_us, last_them, last_opp, last_week; /* our last game */
  uint32_t alive;       /* teams still in the playoffs */
  uint8_t res[WEEKS][2];/* our scores per week (255 = not played) */
  Rec rec[32];
  Coach oc, dc;
  Coach hire[2][HIRE_MAX];
  Star roster[ROSTER_MAX];
  Star fa[FA_MAX];
  Star draft[DRAFT_MAX];
  uint8_t nroster, nfa, ndraft, has;
  uint32_t seed;
  MatchSnap snap;
} Career;

void save_scratch(void *mem);
bool save_load(Career *c);
bool save_write(const Career *c);
uint32_t save_sum(const void *p, uint32_t n);
#define SAVE_SCRATCH 5120
#endif
