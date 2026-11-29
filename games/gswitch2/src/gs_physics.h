/* G-Switch 2 — Exact 1-to-1 Flixel Physics, Player & RoundCalculations */
#ifndef GS_PHYSICS_H
#define GS_PHYSICS_H

#include "gswitch2_types.h"

/* Exact Flixel velocity & motion integration */
float flx_compute_velocity(float v, float accel, float drag, float max_v, float dt);
void  flx_update_motion(float *x, float *y, float *vx, float *vy,
                        float ax, float ay, float drag_x, float drag_y,
                        float max_vx, float max_vy, float dt);

/* Exact Flixel AABB overlap & separation (separateX then separateY, bias = 4.0f) */
bool  flx_aabb_overlap(float ax, float ay, float aw, float ah,
                       float bx, float by, float bw, float bh);
bool  flx_separate_player_tile(GsPlayer *p, const GsTile *t);

/* Player lifecycle & exact Player.js update */
void    gs_player_init(GsPlayer *p, float x, float y, uint8_t char_id, uint8_t num_players);
void    gs_player_set_gravity(GsGame *g, GsPlayer *p, float gx, float gy);
void    gs_player_play_anim(GsPlayer *p, GsAnimId anim, bool force);
uint8_t gs_player_current_frame(const GsPlayer *p);
bool    gs_player_is_pushing_wall(const GsPlayer *p);
void    gs_player_process_end_of_round(GsPlayer *p);
void    gs_player_update(GsGame *g, GsPlayer *p, float elapsed);

/* Exact PlayState.playerCollideCallback */
void    gs_player_collide_callback(GsGame *g, GsPlayer *p, const GsTile *t);

/* Exact RoundCalculations.ProcessRoundTile */
void    gs_round_process_tile(GsGame *g, GsPlayer *p, GsOverlapArea *oa, float elapsed);

/* Exact PlayState.collideMovingPlayers */
bool    gs_collide_moving_players(GsGame *g, GsPlayer *a, GsPlayer *b);

#endif /* GS_PHYSICS_H */
