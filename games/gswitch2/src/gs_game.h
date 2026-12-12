/* G-Switch 2: Top-Level Core Engine API */
#ifndef GS_GAME_H
#define GS_GAME_H

#include "gswitch2_types.h"

/* Lifecycle & main fixed-timestep loop entry points */
void gs_game_init(GsGame *g);
void gs_game_step(GsGame *g, uint64_t keys_mask);
void gs_game_render(const GsGame *g);

/* Persistent save helpers */
void gs_game_load_save(GsGame *g);
bool gs_save_ok(const void *data, uint32_t len); /* a save this version wrote, whole */
void gs_game_write_save(const GsGame *g);

/* Direct mode starters (also used by automated test suite & screenshot harness) */
void gs_game_start_story(GsGame *g, uint8_t level_1_to_3, int8_t checkpoint_minus1_to_9);
void gs_game_start_endless(GsGame *g);
void gs_game_start_multi(GsGame *g, uint8_t num_players, uint8_t round_1_to_6);

#endif /* GS_GAME_H */
