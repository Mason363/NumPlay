#ifndef BSTAR_GAME_H
#define BSTAR_GAME_H

#include <stdbool.h>
#include <stdint.h>
#include "save.h"

/* Teams 1..17 of the original are 0..16 here; 0..15 are drawn for Quick Match and the tournament. */
#define BS_TEAMS 17
#define BS_DRAW_TEAMS 16
#define BS_MAXP 4

/* The court in the original's units: 800 x 480, the floor at 420. */
#define BS_W 800.0f
#define BS_STEP 0.025f

enum { MODE_TOURNEY = 0, MODE_RANDOM, MODE_QUICK, MODE_TRAIN, MODE_2P };

enum {
  SCR_TITLE = 0, SCR_ONE, SCR_SELECT, SCR_GRID, SCR_PLAY, SCR_PAUSE, SCR_CONFIRM, SCR_RESULT,
  SCR_HOWTO, SCR_CREDITS,
};

enum { BALL_UP, BALL_INHANDS, BALL_SHOOTING, BALL_BASKET, BALL_BOUNCE, BALL_SCORE, BALL_DUNK, BALL_BLOCK,
       BALL_STEAL, BALL_DOWN };

enum { A_IDLE, A_RUN, A_THROW_LAND, A_FLY, A_LANDING, A_DUNK1, A_DUNK2, A_DUNK3, A_STEAL, A_PUMP_START,
       A_PUMP_END, A_DASH, A_STUN, A_SAD, A_HAPPY, A_BLOCK_START, A_BLOCK_END, A_MEGA, A_MEGA_END, A_MD_START,
       A_MD_MID, A_MD_END, A_COUNT };

enum { CTRL_P1, CTRL_P2, CTRL_AI };

typedef struct {
  float delta, delay, range, fixed, cool;
  uint8_t kind;
} Delay;

typedef struct {
  uint8_t strategy;
  int8_t opponent;           /* player index */
  Delay jump_ball, attack, attack_jump, dash, defence, steal, block, rebound, move, mega;
  float end_point, base_end, reb_att, reb_def, reb_point, attack_point, jump_point;
  float zone_a0, zone_a1, zone_d0, defense_point, down_time, chance_three;
  int8_t dir_fly, avoid_move;
  bool attack_jump_flag, avoid_jump, pumped, can_jump, at_once;
  uint8_t pumps;
} AI;

typedef struct {
  float x, y, vx, vy;
  int8_t side;               /* -1 attacks the right basket, 1 the left one */
  uint8_t no, team, head, body, hand, leg, super_id, ctrl, skill;
  uint8_t anim, prev_anim;
  float anim_t;
  bool wb, face_right;
  bool with_ball, grounded, can_take, can_do_action, can_act, can_throw, attack_jump, need_block, block_shape;
  bool blocked_pump, block_body, ready_dash, ready_super, super_shot, emotion, restarting, super_dash, in_phys;
  bool friction_low, friction_off, on_floor;
  int8_t mark;               /* -2 the basket, -1 the ball, else a player */
  float point_of_throw;
  Delay dash_delay;
  float energy, cooldown;
  /* controller outputs */
  int8_t c_move, c_dash;
  bool c_jump, c_action, c_block, c_super;
  /* tween of the body while out of the physics */
  uint8_t tween;
  float tx0, ty0, tx1, ty1, tdur, tt, scale;
  /* super dash */
  float dash_x;
  bool dash_right;
  int8_t dash_mate;
  uint8_t dash_hit;
  AI ai;
} Player;

typedef struct {
  float x, y, vx, vy, rot, av;
  uint8_t state;
  int8_t side;
  int8_t owner;              /* who holds it, -1 when loose */
  bool in_phys, in_alley, visible, waiting;
  int8_t alley_player;
  uint32_t touch;
} Ball;

typedef struct {
  uint8_t screen, ret_screen, mode;
  uint8_t menu_cur, one_cur, pause_cur, confirm_cur, sel_row;

  /* team choices: team 0..16, which of its two players */
  uint8_t team[2], pick[2], match_mode, difficulty;

  /* tournament (TournamentData) */
  uint8_t t_state, t_team, t_player, t_mode, t_diff, t_round, t_opp, t_pos;
  uint8_t rounds[18][2], results[16][2];
  uint32_t t_scores, t_points;
  bool t_active;

  /* match */
  uint8_t np;
  Player pl[BS_MAXP];
  Ball ball;
  uint8_t score[2];
  bool single, training;
  bool playing, scored, ended, overtime, waiting, super_on, by_human, finished;
  float clock;
  float count_t, match_t, end_t, end_wait;
  int8_t restart_side;
  float fade, fade_t;        /* 0 clear .. 1 black; fade_t timer of the score sequence */
  uint8_t fade_phase;
  float shield_t[2];         /* time each basket's lid has been up, <0 off */
  bool shield_on[2];
  bool can_score, upper;
  int8_t shot_side, block_side;
  bool shot_human, block_human;
  uint8_t throw_type;
  uint8_t msg_kind;
  const char *msg1, *msg2;
  float msg_t;
  float tele_t[2];
  float tele_x[2], tele_y[2];
  uint8_t shake;
  uint32_t match_score;      /* points of this tournament match */
  uint8_t place;             /* the tournament's final place, 0 while it goes on */
  bool result_final;

  uint32_t tick, rng;
  SaveData save;
  uint32_t prev_keys;
  bool want_exit;
} Game;

void game_init(Game *g);
void game_frame(Game *g, uint32_t keys); /* one 40 Hz step with the input of this frame */
int game_rows(const Game *g, uint8_t *out);
int game_one_items(const Game *g, const char **out);
void match_start(Game *g, uint8_t mode);
void match_step(Game *g, uint32_t keys, uint32_t pressed);
float bs_rand(Game *g);

/* Super of a player: 0 Mega Dunk, 1 Shield, 2 Alley-oop, 3 Super Dash. */
const char *super_name(uint8_t id);
extern const uint8_t BS_HANDS[34];

#endif
