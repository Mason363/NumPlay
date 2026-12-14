/* The league around the matches: schedule, other games, standings, playoffs, stars, staff, offseason. */
#ifndef RB_LEAGUE_H
#define RB_LEAGUE_H
#include <stdbool.h>
#include <stdint.h>
#include "data.h"
#include "save.h"

#define WK_WILDCARD 19
#define WK_BOWL 22
#define WK_OFFSEASON 23

/* what one of our games gave each star (indexed like the roster) */
typedef struct {
  int16_t yds[ROSTER_MAX];
  uint8_t td[ROSTER_MAX], tackles[ROSTER_MAX], played[ROSTER_MAX];
  int8_t bad[ROSTER_MAX]; /* interceptions, fumbles, sacks taken */
} GameStats;

uint32_t lrand(Career *c);
int lrand_n(Career *c, int n);

void career_new(Career *c, int team, uint32_t seed);
int league_opponent(const Career *c, bool *home); /* -1: bye or no game */
const char *league_week_name(int week);
int league_off(const Career *c, int team);        /* 1..10 */
int league_def(const Career *c, int team);
int league_star_value(const Star *s);             /* half stars, 1..10 */
const Star *league_star_at(const Career *c, int pos); /* best star at a position, or NULL */
int league_payroll(const Career *c);              /* $0.1M */
void league_finish_game(Career *c, int us, int them, const GameStats *gs);
void league_skip_week(Career *c);                 /* a bye week */
int league_division_rank(const Career *c, int team);
void league_sorted_division(const Career *c, int conf, int div, uint8_t out[4]);
int league_conf_seed(const Career *c, int team);  /* 1..7, or 0 */
int league_live_conf_rank(const Career *c, int team); /* 1..16 live conference rank */

/* the front office */
int fac_cost(const Career *c, int f);
bool fac_upgrade(Career *c, int f);
bool hire_coach(Career *c, int side, int k);
int coach_cost(const Coach *h);
const char *coach_trait_name(uint8_t trait);
void star_name(const Star *s, char *out, int n);
void coach_name(const Coach *h, char *out, int n);
int star_cc_cost(const Star *s);
bool roster_has_room(const Career *c);
int sign_star(Career *c, Star *s, int cc); /* 0 ok, 1 no room, 2 cap, 3 credits, 4 position full */
void cut_star(Career *c, int i);
int trade_pick_round(const Star *s); /* 1..3 */
bool trade_star(Career *c, int i);
bool spend_point(Career *c, int i, int attr);
bool extend_star(Career *c, int i);
int extend_cost(const Star *s);
bool draft_scout(Career *c, int k);
void draft_pick(Career *c, int k);
void draft_skip(Career *c);
void accept_job_offer(Career *c, int team);
const char *attitude_name(int morale);
int attitude_of(int morale); /* 0..6 */
int condition_of(int cond);  /* 0..6 */
extern const char *const POS_TLA[POS_COUNT];
extern const char *const POS_NAME[POS_COUNT];
extern const char *const SKILL_NAME[POS_COUNT];
#endif
