/* G-Switch 2 — Level Streaming, Triggers & Endless Chunk Generator */
#ifndef GS_LEVEL_H
#define GS_LEVEL_H

#include "gswitch2_types.h"

void gs_level_setup(GsGame *g, uint8_t level_idx);
void gs_level_update_streaming(GsGame *g, float elapsed);
void gs_level_update_tiles(GsGame *g, float elapsed);
void gs_level_process_overlap(GsGame *g, GsPlayer *p, GsOverlapArea *oa, float elapsed);
bool gs_level_endless_spawn_chunk(GsGame *g, float trig_cx, float trig_cy, int dir_code);

#endif /* GS_LEVEL_H */
