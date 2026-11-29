/* G-Switch 2 — Level Streaming, Pool Management, Triggers & Endless Generator */
#include "gs_level.h"
#include "gs_physics.h"
#include <math.h>
#include <string.h>

#define TILE_ST_ALIVE    0x01u
#define TILE_ST_SPENT4   0x02u
#define TILE_ST_DISABLED 0x04u

static int16_t alloc_oa_slot(GsGame *g, float x, float y, float w, float h,
                             uint16_t health, uint16_t angle, int16_t tile_idx) {
    uint16_t start = g->oas_min_idx;
    for (uint16_t step = 0; step < GS_MAX_ACTIVE_OAS; step++) {
        uint16_t idx = (uint16_t)((start + step) % GS_MAX_ACTIVE_OAS);
        if (!g->oas[idx].exists) {
            GsOverlapArea *oa = &g->oas[idx];
            oa->exists = true;
            oa->on = true;
            oa->health = health;
            oa->angle = angle;
            oa->tile_index = tile_idx;
            oa->x = x;
            oa->y = y;
            oa->w = w;
            oa->h = h;
            g->oas_min_idx = (uint16_t)((idx + 1u) % GS_MAX_ACTIVE_OAS);
            if (tile_idx >= 0 && tile_idx < GS_MAX_ACTIVE_TILES) {
                g->tiles[tile_idx].oa_index = (int16_t)idx;
            }
            return (int16_t)idx;
        }
    }
    return -1;
}

static void kill_tile_slot(GsGame *g, int16_t slot) {
    GsTile *t = &g->tiles[slot];
    if (!t->exists) return;
    if (g->endless_mode) {
        if (t->ldata_idx >= 0 && t->ldata_idx < GS_MAX_ENDLESS_TILES) {
            g->endless_tiles[t->ldata_idx].alive = false;
        }
    } else {
        if (t->ldata_idx >= 0 && t->ldata_idx < GS_MAX_LEVEL_TILES) {
            g->tile_state[t->ldata_idx] &= (uint8_t)~TILE_ST_ALIVE;
        }
    }
    if (t->oa_index >= 0 && t->oa_index < GS_MAX_ACTIVE_OAS) {
        g->oas[t->oa_index].exists = false;
        t->oa_index = -1;
    }
    t->exists = false;
}

static uint16_t cpu_angle_to_dir(int angle) {
    if (angle == 180) return GS_DIR_UP;
    if (angle == 270) return GS_DIR_RIGHT;
    if (angle == 90)  return GS_DIR_LEFT;
    return GS_DIR_DOWN;
}

static void spawn_tile_object(GsGame *g, int32_t tx, int16_t ty, uint32_t attr,
                              int eff_type, uint8_t sec_idx, int16_t ldata_idx) {
    if (eff_type < 0) return;

    int tw = gs_tile_w(attr);
    int th = gs_tile_h(attr);
    int img_id = gs_tile_img(attr);
    uint16_t sides = gs_tile_sides(attr);
    int angle = gs_tile_angle(attr);

    int16_t slot = -1;
    uint16_t start = g->tiles_min_idx;
    for (uint16_t step = 0; step < GS_MAX_ACTIVE_TILES; step++) {
        uint16_t idx = (uint16_t)((start + step) % GS_MAX_ACTIVE_TILES);
        if (!g->tiles[idx].exists) {
            slot = (int16_t)idx;
            g->tiles_min_idx = (uint16_t)((idx + 1u) % GS_MAX_ACTIVE_TILES);
            break;
        }
    }
    if (slot < 0) return;

    GsTile *t = &g->tiles[slot];
    t->exists = true;
    t->visible = (img_id != GS_TIMG_INVISIBLE);
    t->solid = !(eff_type >= 1000 && eff_type < 2000);
    t->img_id = (uint8_t)img_id;
    t->health = (uint16_t)eff_type;
    t->allow_collisions = sides;
    t->angle = (uint16_t)angle;
    t->oa_index = -1;
    t->ldata_idx = ldata_idx;
    t->ldata_section = sec_idx;
    t->x = (float)tx;
    t->y = (float)ty;
    t->w = (float)tw;
    t->h = (float)th;
    t->alpha = 1.0f;
    t->time_to_anim = -999.0f;
    t->anim_frame = 0;
    t->anim_timer = 0.0f;
    t->anim_off = false;

    if (g->endless_mode) {
        g->endless_tiles[ldata_idx].alive = true;
    } else {
        g->tile_state[ldata_idx] |= TILE_ST_ALIVE;
    }

    switch (eff_type) {
        case 2: /* Speed pad */
            t->anim_frame = 1;
            if (angle == 0 || angle == 180) {
                alloc_oa_slot(g, (float)tx, (float)ty - 1.0f, 36.0f, 38.0f, 2003u, 0u, slot);
            } else {
                alloc_oa_slot(g, (float)tx - 1.0f, (float)ty, 38.0f, 36.0f, 2003u, 0u, slot);
            }
            break;

        case 3: /* Direction inverter */
            t->anim_frame = 1;
            if (angle == 0) {
                alloc_oa_slot(g, (float)tx - 1.0f, (float)ty, 1.0f, 36.0f, 2004u, 0u, slot);
            } else if (angle == 90) {
                alloc_oa_slot(g, (float)tx, (float)ty - 1.0f, 36.0f, 1.0f, 2004u, 90u, slot);
            } else if (angle == 180) {
                alloc_oa_slot(g, (float)tx + 36.0f, (float)ty, 1.0f, 36.0f, 2004u, 180u, slot);
            } else {
                alloc_oa_slot(g, (float)tx, (float)ty + 36.0f, 36.0f, 1.0f, 2004u, 270u, slot);
            }
            break;

        case 4: /* Spent speed pad */
            t->anim_frame = 0;
            t->anim_off = true;
            break;

        case 1005: case 1006: case 1007: case 1008: case 1009:
            alloc_oa_slot(g, (float)tx, (float)ty, (float)tw, (float)th, (uint16_t)(eff_type + 1000), 0u, slot);
            break;

        case 1206: case 1207: case 1208:
            alloc_oa_slot(g, (float)tx, (float)ty, (float)tw, (float)th,
                          (uint16_t)(eff_type + 1000), cpu_angle_to_dir(angle), slot);
            break;

        case 1500: {
            uint16_t oa_h = 2500u;
            if (angle == 180)      oa_h = 2501u;
            else if (angle == 90)  oa_h = 2502u;
            else if (angle == 270) oa_h = 2503u;
            alloc_oa_slot(g, (float)tx - 1.0f, (float)ty - 1.0f, (float)tw + 2.0f, (float)th + 2.0f, oa_h, 0u, slot);
            break;
        }

        default:
            if (eff_type >= 1011 && eff_type <= 1029) {
                alloc_oa_slot(g, (float)tx, (float)ty, 36.0f, 36.0f,
                              (uint16_t)(2031 + (eff_type - 1011)), (uint16_t)angle, slot);
            } else if (eff_type >= 1100 && eff_type <= 1199) {
                int cp_id = eff_type - 1100;
                if (g->num_players == 1u && cp_id < 10 && g->checkpoints_completed[cp_id]) {
                    kill_tile_slot(g, slot);
                } else {
                    alloc_oa_slot(g, (float)tx + 5.0f, (float)ty + 5.0f, 26.0f, 26.0f,
                                  (uint16_t)(eff_type + 1000), 0u, slot);
                }
            }
            break;
    }
}

/* -------------------------------------------------------------------------
 * Endless Chunk Loading & Spawning (Endless.js L74-L325)
 * ------------------------------------------------------------------------- */
static void endless_evict_far(GsGame *g) {
    float min_x = g->cam.scroll_x - 700.0f;
    float cam_y = g->cam.scroll_y;
    for (int i = 0; i < GS_MAX_ENDLESS_TILES; i++) {
        GsEndlessTile *et = &g->endless_tiles[i];
        if (!et->used || et->alive) continue;
        int tw = gs_tile_w(et->attr);
        if ((float)(et->x + tw) < min_x || fabsf((float)et->y - cam_y) > 1800.0f) {
            et->used = false;
        }
    }
}

static bool endless_append_chunk(GsGame *g, uint8_t chunk_num, int32_t off_x, int32_t off_y) {
    if (chunk_num < 1u || chunk_num > GS_NUM_ENDLESS_CHUNKS) return false;
    const GsLevelMeta *cm = &gs_levels[GS_LEVEL_ENDLESS_BASE + chunk_num - 1u];

    /* Ensure room by evicting expired tiles */
    endless_evict_far(g);

    int added = 0;
    for (uint16_t i = 0; i < cm->tile_count; i++) {
        uint16_t gi = (uint16_t)(cm->tile_start + i);
        int free_slot = -1;
        for (int s = 0; s < GS_MAX_ENDLESS_TILES; s++) {
            if (!g->endless_tiles[s].used) {
                free_slot = s;
                break;
            }
        }
        if (free_slot < 0) {
            /* Emergency eviction of oldest non-alive tile furthest left */
            int best = -1;
            int32_t best_x = 0x7FFFFFFF;
            for (int s = 0; s < GS_MAX_ENDLESS_TILES; s++) {
                if (!g->endless_tiles[s].alive && g->endless_tiles[s].x < best_x) {
                    best_x = g->endless_tiles[s].x;
                    best = s;
                }
            }
            if (best < 0) break;
            free_slot = best;
        }
        GsEndlessTile *et = &g->endless_tiles[free_slot];
        et->used = true;
        et->alive = false;
        et->spent = 0u;
        et->x = gs_tile_x[gi] + off_x;
        int32_t ny = (int32_t)gs_tile_y[gi] + off_y;
        if (ny < -32000) ny = -32000;
        if (ny >  32000) ny =  32000;
        et->y = (int16_t)ny;
        et->attr = gs_tile_attr[gi];
        added++;
    }
    return added > 0;
}

bool gs_level_endless_spawn_chunk(GsGame *g, float trig_cx, float trig_cy, int dir_code) {
    float e = 0.0f;
    float m = 0.0f;
    int r = gs_rand_int(g, 1, 3);

    switch (dir_code) {
        case 1: e = trig_cy + 36.0f * (float)r; break;
        case 2: e = trig_cy - 36.0f * (float)r; break;
        case 4: e = trig_cx + 36.0f * (float)r; break;
        case 6: e = trig_cx + 36.0f * (float)r; break;
        default: return false;
    }

    float spd = g->level_speed;
    if (spd < 10.0f) spd = 10.0f;

    if (dir_code == 1 || dir_code == 2) {
        m = trig_cx + fabsf(e - trig_cy) / 290.0f * spd;
        m += (m - trig_cx) / spd * GS_ENDLESS_ACC;
        if (m < trig_cx + 108.0f) m = trig_cx + 108.0f;
    } else if (dir_code == 4) {
        m = trig_cy + fabsf(e - trig_cx) / 290.0f * spd;
        m += (m - trig_cy) / spd * GS_ENDLESS_ACC;
        if (m < trig_cy + 108.0f) m = trig_cy + 108.0f;
    } else {
        m = trig_cy - fabsf(e - trig_cx) / 290.0f * spd;
        m -= (m - trig_cy) / spd * GS_ENDLESS_ACC;
        if (m > trig_cy - 108.0f) m = trig_cy - 108.0f;
    }

    const GsEndlessPoolEntry *pool = gs_endless_pool1;
    int pool_len = 15;
    if (dir_code == 2)      { pool = gs_endless_pool2; pool_len = 15; }
    else if (dir_code == 4) { pool = gs_endless_pool4; pool_len = 15; }
    else if (dir_code == 6) { pool = gs_endless_pool6; pool_len = 17; }

    int d = (dir_code == 6) ? (gs_rand_int(g, 0, pool_len - 1), 16) : gs_rand_int(g, 0, pool_len - 1);
    int tries = 0;
    int max_iters = 10 + pool_len + 2;

    while (d >= 0 && tries < max_iters) {
        const GsEndlessPoolEntry *ent = &pool[d];
        if (spd > (float)ent->min_speed && spd < (float)ent->max_speed) {
            int32_t ox = (dir_code == 1 || dir_code == 2)
                ? (int32_t)(m + (float)ent->off_x)
                : (int32_t)(e + (float)ent->off_x);
            int32_t oy = (dir_code == 1 || dir_code == 2)
                ? (int32_t)(e + (float)ent->off_y)
                : (int32_t)(m + (float)ent->off_y);
            return endless_append_chunk(g, ent->chunk_num, ox, oy);
        }
        tries++;
        if (tries < 10) {
            d = gs_rand_int(g, 0, pool_len - 1);
        } else {
            d++;
            if (d >= pool_len) d = 0;
        }
    }

    /* Fallback if levelSpeed somehow below 201: spawn first chunk */
    const GsEndlessPoolEntry *fb = &pool[0];
    int32_t ox = (dir_code == 1 || dir_code == 2) ? (int32_t)(m + (float)fb->off_x) : (int32_t)(e + (float)fb->off_x);
    int32_t oy = (dir_code == 1 || dir_code == 2) ? (int32_t)(e + (float)fb->off_y) : (int32_t)(m + (float)fb->off_y);
    return endless_append_chunk(g, fb->chunk_num, ox, oy);
}

/* -------------------------------------------------------------------------
 * Level Setup & Streaming (PlayState.js L820-L1029)
 * ------------------------------------------------------------------------- */
void gs_level_setup(GsGame *g, uint8_t level_idx) {
    g->active_level_idx = level_idx;
    g->active_y_count = 0;
    g->prev_y_count = 0;
    g->tiles_min_idx = 0;
    g->oas_min_idx = 0;
    memset(g->ldata_min_idx, 0, sizeof(g->ldata_min_idx));
    memset(g->tile_state, 0, sizeof(g->tile_state));
    memset(g->tiles, 0, sizeof(g->tiles));
    memset(g->oas, 0, sizeof(g->oas));
    memset(g->endless_tiles, 0, sizeof(g->endless_tiles));

    if (g->endless_mode) {
        endless_append_chunk(g, 1u, 0, 0);
    }
}

static bool orb_already_unlocked(GsGame *g, int type_val) {
    int orb_num = type_val - 1010; /* 1..7 */
    if (orb_num < 1 || orb_num > 7) return false;
    if ((g->save.unlocked_chars_mask & (uint8_t)(1u << orb_num)) != 0u) return true;
    if (orb_num == 7) {
        if (g->already_showed_endless_orb) return true;
        g->already_showed_endless_orb = true;
    }
    return false;
}

void gs_level_update_streaming(GsGame *g, float elapsed) {
    const GsPlayer *p0 = &g->players[0];
    g->ldata_min_x = g->cam.scroll_x - 36.0f + g->cam.cvx * elapsed - 468.0f;
    g->ldata_max_x = g->cam.scroll_x + GS_VIEW_W + g->level_speed * p0->run_dx * elapsed + 36.0f;

    if (g->endless_mode) {
        float min_y = g->cam.scroll_y - 520.0f;
        float max_y = g->cam.scroll_y + GS_VIEW_H + 520.0f;
        /* Kill out-of-window tiles */
        for (int i = 0; i < GS_MAX_ACTIVE_TILES; i++) {
            GsTile *t = &g->tiles[i];
            if (!t->exists) continue;
            if (t->x + t->w < g->ldata_min_x || t->x > g->ldata_max_x ||
                t->y + t->h < min_y || t->y > max_y) {
                kill_tile_slot(g, (int16_t)i);
            }
        }
        /* Spawn in-window tiles from bounded Endless RAM stream */
        for (int i = 0; i < GS_MAX_ENDLESS_TILES; i++) {
            GsEndlessTile *et = &g->endless_tiles[i];
            if (!et->used || et->alive || et->spent == 2u) continue;
            int tw = gs_tile_w(et->attr);
            int th = gs_tile_h(et->attr);
            if ((float)(et->x + tw) < g->ldata_min_x || (float)et->x > g->ldata_max_x) continue;
            if ((float)(et->y + th) < min_y || (float)et->y > max_y) continue;

            int ty = gs_tile_type(et->attr);
            if (et->spent == 1u) ty = 4;
            if (ty == 2015) {
                if (!g->stop_camera) {
                    gs_level_endless_spawn_chunk(g, (float)et->x + 18.0f, (float)et->y + 18.0f,
                                                 gs_tile_angle(et->attr));
                    et->spent = 2u;
                }
                continue;
            }
            if (ty >= 1011 && ty <= 1029) {
                if (orb_already_unlocked(g, ty)) {
                    et->spent = 2u;
                    continue;
                }
            }
            spawn_tile_object(g, et->x, et->y, et->attr, ty, 0u, (int16_t)i);
        }
        return;
    }

    /* Story & Multiplayer Y-section streaming (PlayState.js L932-L1028) */
    const GsLevelMeta *lv = &gs_levels[g->active_level_idx];
    float rel_y = g->cam.scroll_y - (float)lv->lowest_y - 480.0f;
    if (rel_y < 0.0f) rel_y = 0.0f;

    g->active_y_count = 0;
    int first_sec = (int)(rel_y / (float)lv->section_height);
    if (first_sec >= (int)lv->section_count) first_sec = (int)lv->section_count - 1;
    if (first_sec < 0) first_sec = 0;
    g->active_y_secs[g->active_y_count++] = (uint8_t)first_sec;

    float scan_y = (float)(first_sec * lv->section_height);
    while (g->active_y_count < GS_MAX_SECTIONS) {
        scan_y += (float)lv->section_height;
        if (scan_y > rel_y + GS_VIEW_H + 480.0f) break;
        int sec = (int)((scan_y + 1.0f) / (float)lv->section_height);
        if (sec < (int)lv->section_count) {
            g->active_y_secs[g->active_y_count++] = (uint8_t)sec;
        }
    }

    if (g->prev_y_count == 0u) {
        for (uint8_t i = 0; i < g->active_y_count; i++) {
            g->prev_y_secs[i] = g->active_y_secs[i];
        }
        g->prev_y_count = g->active_y_count;
    }

    bool secs_changed = (g->prev_y_count != g->active_y_count);
    for (uint8_t i = 0; i < g->prev_y_count; i++) {
        bool still_active = false;
        for (uint8_t j = 0; j < g->active_y_count; j++) {
            if (g->prev_y_secs[i] == g->active_y_secs[j]) {
                still_active = true;
                break;
            }
        }
        if (!still_active) {
            secs_changed = true;
            for (int k = 0; k < GS_MAX_ACTIVE_TILES; k++) {
                if (g->tiles[k].exists && g->tiles[k].ldata_section == g->prev_y_secs[i]) {
                    kill_tile_slot(g, (int16_t)k);
                }
            }
        }
    }
    if (secs_changed) {
        for (uint8_t i = 0; i < g->active_y_count; i++) {
            g->prev_y_secs[i] = g->active_y_secs[i];
        }
        g->prev_y_count = g->active_y_count;
    }

    /* Kill X-out-of-bounds active tiles */
    for (int i = 0; i < GS_MAX_ACTIVE_TILES; i++) {
        GsTile *t = &g->tiles[i];
        if (!t->exists) continue;
        if (t->x + t->w < g->ldata_min_x || t->x > g->ldata_max_x) {
            kill_tile_slot(g, (int16_t)i);
        }
    }

    /* Slide ldata_min_idx per section */
    for (uint16_t s = 0; s < lv->section_count && s < GS_MAX_SECTIONS; s++) {
        uint16_t s_start = gs_section_start[lv->section_offset + s];
        uint16_t s_cnt = gs_section_count[lv->section_offset + s];
        while (g->ldata_min_idx[s] > 0u) {
            uint16_t gi = (uint16_t)(s_start + g->ldata_min_idx[s] - 1u);
            if ((float)(gs_tile_x[gi] + gs_tile_w(gs_tile_attr[gi])) > g->ldata_min_x) {
                g->ldata_min_idx[s]--;
            } else {
                break;
            }
        }
        while (g->ldata_min_idx[s] < s_cnt) {
            uint16_t gi = (uint16_t)(s_start + g->ldata_min_idx[s]);
            if ((float)(gs_tile_x[gi] + gs_tile_w(gs_tile_attr[gi])) < g->ldata_min_x) {
                g->ldata_min_idx[s]++;
            } else {
                break;
            }
        }
    }

    /* Spawn new tiles inside active Y-sections */
    for (uint8_t a = 0; a < g->active_y_count; a++) {
        uint8_t s = g->active_y_secs[a];
        uint16_t s_start = gs_section_start[lv->section_offset + s];
        uint16_t s_cnt = gs_section_count[lv->section_offset + s];
        for (uint16_t m = g->ldata_min_idx[s]; m < s_cnt; m++) {
            uint16_t gi = (uint16_t)(s_start + m);
            int32_t tx = gs_tile_x[gi];
            if ((float)tx > g->ldata_max_x) break;

            int16_t local_idx = (int16_t)(gi - lv->tile_start);
            uint8_t st = g->tile_state[local_idx];
            if ((st & (TILE_ST_ALIVE | TILE_ST_DISABLED)) != 0u) continue;

            uint32_t attr = gs_tile_attr[gi];
            int ty = gs_tile_type(attr);
            if ((st & TILE_ST_SPENT4) != 0u) ty = 4;

            if (ty >= 1011 && ty <= 1029) {
                if (orb_already_unlocked(g, ty)) {
                    g->tile_state[local_idx] |= TILE_ST_DISABLED;
                    continue;
                }
            }
            spawn_tile_object(g, tx, gs_tile_y[gi], attr, ty, s, local_idx);
        }
    }
}

/* -------------------------------------------------------------------------
 * Per-Frame Active Tile Animations & Fade-Outs (MyTile.js)
 * ------------------------------------------------------------------------- */
void gs_level_update_tiles(GsGame *g, float elapsed) {
    static const uint8_t s_inv_seq[4] = { 1, 2, 3, 2 };
    for (int i = 0; i < GS_MAX_ACTIVE_TILES; i++) {
        GsTile *t = &g->tiles[i];
        if (!t->exists) continue;

        if (t->time_to_anim != -999.0f) {
            t->time_to_anim -= elapsed;
            if (t->health == 3u) {
                if (t->time_to_anim > 0.0f) {
                    t->alpha = t->time_to_anim;
                } else {
                    t->alpha = 0.0f;
                    t->exists = false;
                    continue;
                }
            }
            if (t->time_to_anim <= 0.0f) {
                t->anim_off = true;
                t->anim_frame = 0;
            }
        }

        if (t->anim_off) continue;

        if (t->health == 2u) {
            /* Speed pad: [1, 2] @ 8 FPS */
            t->anim_timer += elapsed;
            if (t->anim_timer >= 0.125f) {
                t->anim_timer -= 0.125f;
                t->anim_frame = (t->anim_frame == 1u) ? 2u : 1u;
            }
        } else if (t->health == 3u) {
            /* Inverter: [1, 2, 3, 2] @ 8 FPS */
            t->anim_timer += elapsed;
            if (t->anim_timer >= 0.125f) {
                t->anim_timer -= 0.125f;
                t->anim_frame = (uint8_t)((t->anim_frame + 1u) & 3u);
            }
            (void)s_inv_seq;
        } else if (t->health >= 1011u && t->health <= 1029u) {
            /* Secret Orb: 0..21 @ 25 FPS */
            t->anim_timer += elapsed;
            if (t->anim_timer >= 0.04f) {
                t->anim_timer -= 0.04f;
                t->anim_frame = (uint8_t)((t->anim_frame + 1u) % 22u);
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * Exact PlayState.processOverlap (PlayState.js L1163-L1250)
 * ------------------------------------------------------------------------- */
static bool at_correct_inverter_dir(const GsPlayer *p, uint16_t angle) {
    switch (angle) {
        case 0u:   return (p->x - p->prev_x) > 0.0f;
        case 180u: return (p->x - p->prev_x) < 0.0f;
        case 270u: return (p->y - p->prev_y) < 0.0f;
        case 90u:  return (p->y - p->prev_y) > 0.0f;
        default:   return true;
    }
}

static void mark_tile_spent(GsGame *g, const GsTile *t, uint8_t flag) {
    if (g->endless_mode) {
        if (t->ldata_idx >= 0 && t->ldata_idx < GS_MAX_ENDLESS_TILES) {
            g->endless_tiles[t->ldata_idx].spent = (flag == TILE_ST_SPENT4) ? 1u : 2u;
        }
    } else {
        if (t->ldata_idx >= 0 && t->ldata_idx < GS_MAX_LEVEL_TILES) {
            g->tile_state[t->ldata_idx] |= flag;
        }
    }
}

void gs_level_process_overlap(GsGame *g, GsPlayer *p, GsOverlapArea *oa, float elapsed) {
    switch (oa->health) {
        case 2003u: /* Speed pad */
            if (oa->on) {
                oa->on = false;
                g->level_speed += 35.0f - 0.0182f * g->level_speed;
                if (g->level_speed > GS_LEVEL_SPEED_MAX) g->level_speed = GS_LEVEL_SPEED_MAX;
                if (oa->tile_index >= 0 && oa->tile_index < GS_MAX_ACTIVE_TILES) {
                    GsTile *t = &g->tiles[oa->tile_index];
                    t->time_to_anim = 1.0f / (0.0125f * g->level_speed);
                    mark_tile_spent(g, t, TILE_ST_SPENT4);
                }
            }
            break;

        case 2004u: { /* Direction inverter */
            GsPlayer *mp = &g->players[0];
            if (oa->on && at_correct_inverter_dir(mp, oa->angle)) {
                oa->on = false;
                mp->angle += 180.0f;
                if (mp->angle >= 360.0f) mp->angle -= 360.0f;
                mp->flip_y = !mp->flip_y;
                mp->just_touched_inverter = true;

                if (oa->tile_index >= 0 && oa->tile_index < GS_MAX_ACTIVE_TILES) {
                    GsTile *t = &g->tiles[oa->tile_index];
                    t->anim_off = true;
                    t->anim_frame = 0;
                    t->time_to_anim = 0.5f;
                    mark_tile_spent(g, t, TILE_ST_DISABLED);
                }

                float span = (g->save.level == 3u) ? 74.0f : 110.0f;
                if (oa->w == 1.0f && (mp->grav_basic_dir == GS_DIR_DOWN || mp->grav_basic_dir == GS_DIR_UP)) {
                    mp->run_dx = -mp->run_dx;
                    for (int i = 0; i < GS_MAX_ACTIVE_OAS; i++) {
                        GsOverlapArea *o2 = &g->oas[i];
                        if (o2->exists && o2->health == oa->health && o2->x == oa->x &&
                            o2->y > oa->y - span && o2->y < oa->y + span) {
                            o2->on = false;
                            if (o2->tile_index >= 0 && o2->tile_index < GS_MAX_ACTIVE_TILES) {
                                GsTile *t2 = &g->tiles[o2->tile_index];
                                t2->anim_off = true;
                                t2->anim_frame = 0;
                                t2->time_to_anim = 0.5f;
                                mark_tile_spent(g, t2, TILE_ST_DISABLED);
                            }
                        }
                    }
                } else if (oa->h == 1.0f && (mp->grav_basic_dir == GS_DIR_LEFT || mp->grav_basic_dir == GS_DIR_RIGHT)) {
                    mp->run_dy = -mp->run_dy;
                    for (int i = 0; i < GS_MAX_ACTIVE_OAS; i++) {
                        GsOverlapArea *o2 = &g->oas[i];
                        if (o2->exists && o2->health == oa->health && o2->y == oa->y &&
                            o2->x > oa->x - span && o2->x < oa->x + span) {
                            o2->on = false;
                            if (o2->tile_index >= 0 && o2->tile_index < GS_MAX_ACTIVE_TILES) {
                                GsTile *t2 = &g->tiles[o2->tile_index];
                                t2->anim_off = true;
                                t2->anim_frame = 0;
                                t2->time_to_anim = 0.5f;
                                mark_tile_spent(g, t2, TILE_ST_DISABLED);
                            }
                        }
                    }
                }
            }
            break;
        }

        case 2005u:
            if (!g->stop_camera) g->player_will_die = g->just_stopped_camera = g->stop_camera = true;
            break;
        case 2006u:
            if (g->players[0].y - g->players[0].prev_y < 0.0f && !g->stop_camera)
                g->player_will_die = g->just_stopped_camera = g->stop_camera = true;
            break;
        case 2007u:
            if (g->players[0].x - g->players[0].prev_x > 0.0f && !g->stop_camera)
                g->player_will_die = g->just_stopped_camera = g->stop_camera = true;
            break;
        case 2008u:
            if (g->players[0].y - g->players[0].prev_y > 0.0f && !g->stop_camera)
                g->player_will_die = g->just_stopped_camera = g->stop_camera = true;
            break;
        case 2009u:
            if (g->players[0].x - g->players[0].prev_x < 0.0f && !g->stop_camera)
                g->player_will_die = g->just_stopped_camera = g->stop_camera = true;
            break;

        case 2206u:
            if (p->grav_basic_dir == oa->angle) p->prob_cpu_flipping = 0.0001f;
            break;
        case 2207u:
            if (p->grav_basic_dir == oa->angle) p->prob_cpu_flipping = 0.18f;
            break;
        case 2208u:
            if (p->grav_basic_dir == oa->angle) p->prob_cpu_flipping = 0.95f;
            break;

        case 2500u: case 2501u: case 2502u: case 2503u:
            gs_round_process_tile(g, &g->players[0], oa, elapsed);
            break;

        default:
            if (oa->health >= 2031u && oa->health <= 2049u) {
                /* Secret Orb collected (PlayState.js L1231) */
                if (oa->tile_index >= 0 && oa->tile_index < GS_MAX_ACTIVE_TILES) {
                    GsTile *t = &g->tiles[oa->tile_index];
                    t->visible = false;
                    t->exists = false;
                    mark_tile_spent(g, t, TILE_ST_DISABLED);
                }
                oa->exists = false;
                int unlocked = (int)oa->health - 2030; /* 1..7 */
                g->char_just_unlocked = (int8_t)unlocked;
                if (unlocked >= 1 && unlocked <= 7) {
                    g->save.unlocked_chars_mask |= (uint8_t)(1u << unlocked);
                }
                g->cam.flash_color = 0xFFFFu;
                g->cam.flash_alpha = 1.0f;
                g->cam.flash_duration = 0.5f;
                g->cam.flash_cb = 1; /* open OrbWindowState on flash end */
                g->orb_slow_down = 0.35f;
                g->time_scale = 0.9f;
            } else if (oa->health >= 2100u && oa->health <= 2199u) {
                if (g->num_players > 1u) {
                    if (p->exists) {
                        p->exists = false;
                        p->alive = false;
                        if (g->num_players_alive > 0u) g->num_players_alive--;
                        if (g->num_players_alive == 0u) g->player_died = true;
                        g->cam.flash_color = 0xFFFFu;
                        g->cam.flash_alpha = 0.9f;
                        g->cam.flash_duration = 0.4f;
                        g->cam.flash_cb = 0;
                        p->multi_finished = true;
                        p->distance_ran += g->multi_extra_dist_pool;
                        if (g->multi_extra_dist_pool == 1000.0f) p->distance_ran += 100.0f;
                        g->multi_extra_dist_pool -= 100.0f;
                    }
                } else {
                    int cp_id = (int)oa->health - 2100;
                    uint16_t tile_h = (uint16_t)(oa->health - 1000u);
                    for (int i = 0; i < GS_MAX_ACTIVE_TILES; i++) {
                        if (g->tiles[i].exists && g->tiles[i].health == tile_h) {
                            g->tiles[i].oa_index = -1;
                            g->tiles[i].exists = false;
                        }
                    }
                    for (int i = 0; i < GS_MAX_ACTIVE_OAS; i++) {
                        if (g->oas[i].exists && g->oas[i].health == oa->health) {
                            g->oas[i].exists = false;
                        }
                    }
                    g->save.last_checkpoint = (int8_t)cp_id;
                    uint8_t reached = (uint8_t)(cp_id + 1 + 10 * (g->save.level - 1));
                    if (reached > g->save.highest_checkpoint) {
                        g->save.highest_checkpoint = reached;
                    }
                    if (cp_id >= 0 && cp_id < 10) {
                        g->checkpoints_completed[cp_id] = true;
                        const GsLevelMeta *lv = &gs_levels[g->active_level_idx];
                        int spd = lv->cp_speeds[cp_id];
                        g->level_speed = (float)(spd < 0 ? -spd : spd);
                    }
                    if (cp_id == 9) {
                        g->cam.flash_color = 0xFFFFu;
                        g->cam.flash_alpha = 1.0f;
                        g->cam.flash_duration = 2.0f;
                        g->cam.flash_cb = 0;
                        g->block_jump = true;
                        g->time_scale = 1.0f;
                        g->processing_ending += elapsed;
                        int li = (int)g->save.level - 1;
                        if (li >= 0 && li < 3) {
                            if (g->save.best_times[li] <= 0.0f ||
                                g->save.best_times[li] > g->save.current_best_times[li]) {
                                g->save.best_times[li] = g->save.current_best_times[li];
                            }
                        }
                    } else {
                        g->cam.flash_color = 0xFFFFu;
                        g->cam.flash_alpha = 1.0f;
                        g->cam.flash_duration = 1.0f;
                        g->cam.flash_cb = 0;
                        g->time_scale = 1.0f;
                    }
                }
            }
            break;
    }
}
