/* G-Switch 2 — Exact 1-to-1 Flixel Physics, Player, RoundCalculations & Multi Stacking */
#include "gs_physics.h"
#include <math.h>
#include <string.h>

/* Animation tables matching Player.js L70-L77 */
static const uint8_t s_anim_run[8]      = { 0, 1, 2, 3, 4, 5, 6, 7 };
static const uint8_t s_anim_wall[8]     = { 8, 9, 10, 11, 12, 13, 14, 15 };
static const uint8_t s_anim_prefall[1]  = { 16 };
static const uint8_t s_anim_fall[3]     = { 18, 19, 20 };
static const uint8_t s_anim_land[5]     = { 21, 22, 23, 27, 0 };
static const uint8_t s_anim_flip[12]    = { 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36 };
static const uint8_t s_anim_flip_r[12]  = { 36, 35, 34, 33, 32, 31, 30, 29, 28, 27, 26, 25 };

static inline bool almost_equal(float a, float b) {
    return (a + 0.1f > b) && (a - 0.1f < b);
}

static inline float vec_radians(float x, float y) {
    return atan2f(y, x);
}

static inline bool is_air_anim(GsAnimId a) {
    return a == GS_ANIM_FALL || a == GS_ANIM_FLIP || a == GS_ANIM_FLIP_REV;
}

/* -------------------------------------------------------------------------
 * Flixel Velocity & Motion Integration (G-Switch2.beautified.js L5158, L16687)
 * ------------------------------------------------------------------------- */
float flx_compute_velocity(float v, float accel, float drag, float max_v, float dt) {
    if (accel != 0.0f) {
        v += accel * dt;
    } else if (drag != 0.0f) {
        float d = drag * dt;
        if (v - d > 0.0f) {
            v -= d;
        } else if (v + d < 0.0f) {
            v += d;
        } else {
            v = 0.0f;
        }
    }
    if (v != 0.0f && max_v != 0.0f) {
        if (v > max_v) {
            v = max_v;
        } else if (v < -max_v) {
            v = -max_v;
        }
    }
    return v;
}

void flx_update_motion(float *x, float *y, float *vx, float *vy,
                       float ax, float ay, float drag_x, float drag_y,
                       float max_vx, float max_vy, float dt) {
    float dvx = 0.5f * (flx_compute_velocity(*vx, ax, drag_x, max_vx, dt) - *vx);
    *vx += dvx;
    float dx = (*vx) * dt;
    *vx += dvx;
    *x += dx;

    float dvy = 0.5f * (flx_compute_velocity(*vy, ay, drag_y, max_vy, dt) - *vy);
    *vy += dvy;
    float dy = (*vy) * dt;
    *vy += dvy;
    *y += dy;
}

/* -------------------------------------------------------------------------
 * Flixel AABB Overlap & SeparateX / SeparateY (L4971-L5080)
 * ------------------------------------------------------------------------- */
bool flx_aabb_overlap(float ax, float ay, float aw, float ah,
                      float bx, float by, float bw, float bh) {
    return (ax + aw > bx) && (ax < bx + bw) && (ay + ah > by) && (ay < by + bh);
}

static float compute_overlap_x(GsPlayer *a, const GsTile *b) {
    float overlap = 0.0f;
    float da = a->x - a->last_x;
    /* Tiles are immovable (db == 0) */
    if (da != 0.0f) {
        float ada = da > 0.0f ? da : -da;
        float h1x = a->x - (da > 0.0f ? da : 0.0f);
        float h1y = a->y;
        float h1w = GS_PLAYER_HITBOX + ada;
        float h1h = GS_PLAYER_HITBOX;

        if (flx_aabb_overlap(h1x, h1y, h1w, h1h, b->x, b->y, b->w, b->h)) {
            float max_ov = ada + GS_SEPARATE_BIAS;
            if (da > 0.0f) {
                overlap = (a->x + GS_PLAYER_HITBOX) - b->x;
                if (overlap > max_ov || (b->allow_collisions & GS_DIR_LEFT) == 0u) {
                    overlap = 0.0f;
                } else {
                    a->touching |= GS_DIR_RIGHT;
                }
            } else {
                overlap = a->x - b->w - b->x;
                if (-overlap > max_ov || (b->allow_collisions & GS_DIR_RIGHT) == 0u) {
                    overlap = 0.0f;
                } else {
                    a->touching |= GS_DIR_LEFT;
                }
            }
        }
    }
    return overlap;
}

static float compute_overlap_y(GsPlayer *a, const GsTile *b) {
    float overlap = 0.0f;
    float da = a->y - a->last_y;
    if (da != 0.0f) {
        float ada = da > 0.0f ? da : -da;
        float h1x = a->x;
        float h1y = a->y - (da > 0.0f ? da : 0.0f);
        float h1w = GS_PLAYER_HITBOX;
        float h1h = GS_PLAYER_HITBOX + ada;

        if (flx_aabb_overlap(h1x, h1y, h1w, h1h, b->x, b->y, b->w, b->h)) {
            float max_ov = ada + GS_SEPARATE_BIAS;
            if (da > 0.0f) {
                overlap = (a->y + GS_PLAYER_HITBOX) - b->y;
                if (overlap > max_ov || (b->allow_collisions & GS_DIR_UP) == 0u) {
                    overlap = 0.0f;
                } else {
                    a->touching |= GS_DIR_DOWN;
                }
            } else {
                overlap = a->y - b->h - b->y;
                if (-overlap > max_ov || (b->allow_collisions & GS_DIR_DOWN) == 0u) {
                    overlap = 0.0f;
                } else {
                    a->touching |= GS_DIR_UP;
                }
            }
        }
    }
    return overlap;
}

bool flx_separate_player_tile(GsPlayer *p, const GsTile *t) {
    bool sep_x = false;
    bool sep_y = false;

    float ox = compute_overlap_x(p, t);
    if (ox != 0.0f) {
        p->x -= ox;
        p->vx = 0.0f;
        sep_x = true;
    }

    float oy = compute_overlap_y(p, t);
    if (oy != 0.0f) {
        p->y -= oy;
        p->vy = 0.0f;
        sep_y = true;
    }

    return sep_x || sep_y;
}

/* -------------------------------------------------------------------------
 * Player Initialization, Animation & Helpers (Player.js)
 * ------------------------------------------------------------------------- */
static void player_anim_spec(GsAnimId anim, float level_speed,
                             const uint8_t **frames, uint8_t *count, float *fps, bool *loop) {
    switch (anim) {
        case GS_ANIM_RUN: {
            int r = (int)(0.08f * fabsf(level_speed));
            *frames = s_anim_run; *count = 8; *fps = (float)(r > 0 ? r : 1); *loop = true;
            break;
        }
        case GS_ANIM_WALL: {
            int r = (int)(0.08f * fabsf(level_speed));
            *frames = s_anim_wall; *count = 8; *fps = (float)(r > 0 ? r : 1); *loop = true;
            break;
        }
        case GS_ANIM_PREFALL:
            *frames = s_anim_prefall; *count = 1; *fps = 30.0f; *loop = true;
            break;
        case GS_ANIM_FALL:
            *frames = s_anim_fall; *count = 3; *fps = 15.0f; *loop = true;
            break;
        case GS_ANIM_LAND:
            *frames = s_anim_land; *count = 5; *fps = 17.0f; *loop = false;
            break;
        case GS_ANIM_FLIP:
            *frames = s_anim_flip; *count = 12; *fps = 22.0f; *loop = true;
            break;
        case GS_ANIM_FLIP_REV:
            *frames = s_anim_flip_r; *count = 12; *fps = 22.0f; *loop = true;
            break;
    }
}

void gs_player_play_anim(GsPlayer *p, GsAnimId anim, bool force) {
    if (!force && p->anim == anim) return;
    p->anim = anim;
    p->anim_idx = 0;
    p->anim_timer = 0.0f;
    p->anim_paused = false;
}

uint8_t gs_player_current_frame(const GsPlayer *p) {
    const uint8_t *frames = s_anim_run;
    uint8_t count = 8;
    float fps = 15.0f;
    bool loop = true;
    player_anim_spec(p->anim, 250.0f, &frames, &count, &fps, &loop);
    uint8_t idx = p->anim_idx;
    if (idx >= count) idx = (uint8_t)(count - 1u);
    return frames[idx];
}

static void player_advance_anim(GsPlayer *p, float level_speed, float dt) {
    if (p->anim_paused) return;
    const uint8_t *frames = s_anim_run;
    uint8_t count = 8;
    float fps = 15.0f;
    bool loop = true;
    player_anim_spec(p->anim, level_speed, &frames, &count, &fps, &loop);
    if (fps <= 0.0f) return;
    float frame_dur = 1.0f / fps;
    p->anim_timer += dt;
    while (p->anim_timer >= frame_dur) {
        p->anim_timer -= frame_dur;
        if (p->anim_idx + 1u < count) {
            p->anim_idx++;
            /* animCallback (Player.js L278): "land" frame 23 transitions immediately to "run" */
            if (p->anim == GS_ANIM_LAND && frames[p->anim_idx] == 23u) {
                gs_player_play_anim(p, GS_ANIM_RUN, true);
                return;
            }
        } else if (loop) {
            p->anim_idx = 0;
        }
    }
}

void gs_player_set_gravity(GsGame *g, GsPlayer *p, float gx, float gy) {
    p->grav_dx = gx;
    p->grav_dy = gy;
    float deg = vec_radians(gx, gy) * GS_RAD2DEG;
    if (deg > -45.0f && deg < 45.0f) {
        p->grav_basic_dir = GS_DIR_RIGHT;
    } else if (deg <= -45.0f && deg > -135.0f) {
        p->grav_basic_dir = GS_DIR_UP;
    } else if (deg <= -135.0f || deg > 135.0f) {
        p->grav_basic_dir = GS_DIR_LEFT;
    } else {
        p->grav_basic_dir = GS_DIR_DOWN;
    }
    p->ax = 50.0f * gx;
    p->ay = 50.0f * gy;
    if (g != NULL) {
        g->gravity_changed = true;
    }
}

void gs_player_init(GsPlayer *p, float x, float y, uint8_t char_id, uint8_t num_players) {
    memset(p, 0, sizeof(*p));
    p->exists = true;
    p->alive = true;
    p->char_id = char_id;
    p->x = x;
    p->y = y;
    p->last_x = x;
    p->last_y = y;
    p->prev_x = x;
    p->prev_y = y;
    p->cx = x + GS_PLAYER_HALF;
    p->cy = y + GS_PLAYER_HALF;
    p->prev_cx = p->cx;
    p->prev_cy = p->cy;
    p->alpha = 1.0f;
    p->on_top = true;
    p->prev_round_x = -99999.9f;
    p->cpu_check_flip_time = 0.2f;
    p->prob_cpu_flipping = 0.03f;
    if (num_players > 1u) {
        p->was_touching = GS_DIR_ANY;
    }
    p->run_dx = 1.0f;
    p->run_dy = 0.0f;
    p->run_basic_dir = GS_DIR_RIGHT;
    p->grav_dx = 0.0f;
    p->grav_dy = 1.0f;
    p->grav_basic_dir = GS_DIR_DOWN;
    p->ax = 0.0f;
    p->ay = 50.0f;
    gs_player_play_anim(p, GS_ANIM_RUN, true);
}

bool gs_player_is_pushing_wall(const GsPlayer *p) {
    if (p->just_touched_inverter) return false;
    if (((p->touching & GS_DIR_RIGHT) != 0u || (p->touching & GS_DIR_LEFT) != 0u) && p->vy == 0.0f) {
        return true;
    }
    if (((p->touching & GS_DIR_UP) != 0u || (p->touching & GS_DIR_DOWN) != 0u) && p->vx == 0.0f) {
        return true;
    }
    return false;
}

void gs_player_process_end_of_round(GsPlayer *p) {
    p->run_dx = (p->run_dx > 0.33333f) ? 1.0f : (p->run_dx < -0.33333f ? -1.0f : 0.0f);
    p->run_dy = (p->run_dy > 0.33333f) ? 1.0f : (p->run_dy < -0.33333f ? -1.0f : 0.0f);
    p->grav_dx = (p->grav_dx > 0.33333f) ? 1.0f : (p->grav_dx < -0.33333f ? -1.0f : 0.0f);
    p->grav_dy = (p->grav_dy > 0.33333f) ? 1.0f : (p->grav_dy < -0.33333f ? -1.0f : 0.0f);

    if (p->grav_dx == 1.0f)       p->touching = GS_DIR_RIGHT;
    else if (p->grav_dx == -1.0f) p->touching = GS_DIR_LEFT;
    else if (p->grav_dy == 1.0f)  p->touching = GS_DIR_DOWN;
    else if (p->grav_dy == -1.0f) p->touching = GS_DIR_UP;

    if (p->angle < 0.0f) p->angle += 360.0f;
    if ((p->angle > 315.0f && p->angle <= 360.0f) || (p->angle >= 0.0f && p->angle < 45.0f)) {
        p->angle = 0.0f;
    } else if (p->angle > 45.0f && p->angle < 135.0f) {
        p->angle = 90.0f;
    } else if (p->angle > 135.0f && p->angle < 225.0f) {
        p->angle = 180.0f;
    } else if (p->angle > 225.0f && p->angle < 315.0f) {
        p->angle = 270.0f;
    }
}

/* -------------------------------------------------------------------------
 * Exact Player.update (Player.js L150-L275)
 * ------------------------------------------------------------------------- */
void gs_player_update(GsGame *g, GsPlayer *p, float elapsed) {
    if (!p->exists) return;

    p->just_tapped = false;
    p->just_flipped = false;

    /* 1. Input sampling */
    if (g->num_players == 1u) {
        /* Any gameplay action key (excluding Back/Home/OnOff) flips gravity */
        uint64_t flip_mask = g->keys_pressed & ~(gs_key_bit(GS_KEY_BACK) |
                                                 gs_key_bit(GS_KEY_HOME) |
                                                 gs_key_bit(GS_KEY_ON_OFF));
        if (flip_mask != 0u) {
            p->just_tapped = true;
        }
    } else if (!p->is_cpu) {
        /* KeyIcon creation & animation (Player.js L153-L165) */
        if (!p->key_icon_init) {
            p->key_icon_init = true;
            p->key_icon_visible = true;
            p->key_icon_alpha = 1.0f;
            p->key_icon_vx = 0.0f;
            p->key_icon_vy = 0.0f;
            if (p->run_dx > 0.6f) {
                p->key_icon_x = p->x - 43.0f;
                p->key_icon_y = p->y + 5.0f;
            } else if (p->run_dx < -0.6f) {
                p->key_icon_x = p->x + 53.0f;
                p->key_icon_y = p->y + 5.0f;
            } else if (p->run_dy > 0.6f) {
                p->key_icon_x = p->x + 5.0f;
                p->key_icon_y = p->y - 43.0f;
            } else if (p->run_dy < -0.6f) {
                p->key_icon_x = p->x + 5.0f;
                p->key_icon_y = p->y + 53.0f;
            }
        } else if (p->key_icon_visible) {
            if (g->waiting_for_multi_start) {
                if (g->level_direction == GS_DIR_RIGHT || g->level_direction == GS_DIR_LEFT) {
                    p->key_icon_x += (p->x - p->prev_x);
                    if (p->touching == 0u || ((p->touching & GS_DIR_ANY) != 0u && (p->was_touching & GS_DIR_ANY) == 0u)) {
                        p->key_icon_y = p->y + 5.0f;
                    }
                } else {
                    if (p->touching == 0u || ((p->touching & GS_DIR_ANY) != 0u && (p->was_touching & GS_DIR_ANY) == 0u)) {
                        p->key_icon_x = p->x + 5.0f;
                    }
                    p->key_icon_y += (p->y - p->prev_y);
                }
            } else {
                if (g->level_direction == GS_DIR_RIGHT || g->level_direction == GS_DIR_LEFT) {
                    if (p->key_icon_alpha == 1.0f) p->key_icon_vx = p->vx;
                    p->key_icon_x += p->key_icon_vx * elapsed;
                    p->key_icon_alpha -= 3.0f * elapsed;
                    if (p->key_icon_alpha <= 0.0f) p->key_icon_visible = false;
                    p->key_icon_y += (p->y - p->prev_y);
                } else {
                    if (p->key_icon_alpha == 1.0f) p->key_icon_vy = p->vy;
                    p->key_icon_y += p->key_icon_vy * elapsed;
                    p->key_icon_alpha -= 3.0f * elapsed;
                    if (p->key_icon_alpha <= 0.0f) p->key_icon_visible = false;
                    p->key_icon_x += (p->x - p->prev_x);
                }
            }
        }

        if (gs_key_down(g->keys_pressed, (GsKey)p->multi_key)) {
            p->just_tapped = true;
        }
    }

    /* 2. CPU AI flip decision (Player.js L188-L189) */
    if (p->is_cpu) {
        p->cpu_check_flip_time -= elapsed;
        if (g->waiting_for_multi_start && g->num_players > 3u) {
            p->cpu_check_flip_time += 0.3f * elapsed;
        }
        if (p->cpu_check_flip_time <= 0.0f) {
            if (gs_rand_float(g) <= p->prob_cpu_flipping) {
                p->just_tapped = true;
            }
            p->prob_cpu_flipping = 0.03f;
            p->cpu_check_flip_time = 0.062f;
            p->missed_click_delay = 0.0f;
        }
    }

    /* 3. Multiplayer distance tracking (L190-L202) */
    if (g->num_players > 1u) {
        switch (g->level_direction) {
            case GS_DIR_LEFT:  p->distance_ran += p->prev_x - p->x; break;
            case GS_DIR_RIGHT: p->distance_ran += p->x - p->prev_x; break;
            case GS_DIR_UP:    p->distance_ran += p->prev_y - p->y; break;
            case GS_DIR_DOWN:  p->distance_ran += p->y - p->prev_y; break;
            default: break;
        }
    }

    /* 4. Wall push animation (L203-L204) */
    if (gs_player_is_pushing_wall(p)) {
        if (g->num_players > 1u && p->waiting_to_flip_scale) {
            p->waiting_to_flip_scale = false;
            if (p->grav_basic_dir == GS_DIR_UP || p->grav_basic_dir == GS_DIR_DOWN) {
                p->flip_y = !p->flip_y;
            }
        }
        gs_player_play_anim(p, GS_ANIM_WALL, false);
    } else if (g->num_players > 1u && p->anim == GS_ANIM_WALL) {
        gs_player_play_anim(p, GS_ANIM_RUN, false);
    }

    /* 5. Input buffer countdown (L205) */
    if (p->missed_click_delay > 0.0f) {
        p->missed_click_delay -= elapsed;
        if (p->missed_click_delay < 0.0f) p->missed_click_delay = 0.0f;
    }

    /* 6. Quantize runBasicDirection (L206) */
    if (p->run_dx > 0.71f)       p->run_basic_dir = GS_DIR_RIGHT;
    else if (p->run_dx < -0.71f) p->run_basic_dir = GS_DIR_LEFT;
    else if (p->run_dy > 0.71f)  p->run_basic_dir = GS_DIR_DOWN;
    else                         p->run_basic_dir = GS_DIR_UP;

    /* 7. Air time tracking (L207-L209) */
    if (is_air_anim(p->anim)) {
        p->air_time += elapsed;
    }
    if ((p->touching & GS_DIR_ANY) != 0u) {
        if (p->air_time > p->air_time_max) p->air_time_max = p->air_time;
        p->air_time = 0.0f;
    }

    /* 8. Surface landing & 4-way surface attachment (L210-L229) */
    if (!p->dont_attach) {
        bool air_ud = is_air_anim(p->anim) && ((p->touching & (GS_DIR_UP | GS_DIR_DOWN)) != 0u);
        bool air_lr = is_air_anim(p->anim) && ((p->touching & GS_DIR_WALL) != 0u);
        bool fresh_down = ((p->touching & GS_DIR_DOWN) != 0u) && ((p->was_touching & GS_DIR_DOWN) == 0u);
        bool fresh_up   = ((p->touching & GS_DIR_UP)   != 0u) && ((p->was_touching & GS_DIR_UP)   == 0u);
        bool fresh_wall = ((p->touching & GS_DIR_WALL) != 0u) && ((p->was_touching & GS_DIR_WALL) == 0u);
        bool fresh_r    = ((p->touching & GS_DIR_RIGHT)!= 0u) && ((p->was_touching & GS_DIR_RIGHT)== 0u);

        if ((fresh_down || fresh_up) && !p->dont_land_next_frame &&
            p->anim != GS_ANIM_RUN && p->anim != GS_ANIM_WALL) {
            if (!p->on_round_tile) gs_player_play_anim(p, GS_ANIM_LAND, false);
            if (p->waiting_to_flip_scale) {
                p->waiting_to_flip_scale = false;
                if (p->grav_basic_dir == GS_DIR_UP || p->grav_basic_dir == GS_DIR_DOWN) {
                    p->flip_y = !p->flip_y;
                }
            }
            if (fresh_down) gs_player_set_gravity(g, p, 0.0f, 1.0f);
            else            gs_player_set_gravity(g, p, 0.0f, -1.0f);
            if (p->just_touched_inverter) p->vx = -p->vx;
            if (p->vx >= 0.0f) {
                p->run_dx = 1.0f; p->run_dy = 0.0f; p->angle = 0.0f;
                p->flip_y = !fresh_down;
            } else {
                p->run_dx = -1.0f; p->run_dy = 0.0f; p->angle = 180.0f;
                p->flip_y = fresh_down;
            }
            if (p->just_touched_inverter) p->vx = -p->vx;
        } else if (fresh_wall && !p->dont_land_next_frame &&
                   p->anim != GS_ANIM_RUN && p->anim != GS_ANIM_WALL) {
            if (!p->on_round_tile) gs_player_play_anim(p, GS_ANIM_LAND, false);
            if (p->waiting_to_flip_scale) {
                p->waiting_to_flip_scale = false;
                if (p->grav_basic_dir == GS_DIR_LEFT || p->grav_basic_dir == GS_DIR_RIGHT) {
                    p->flip_y = !p->flip_y;
                }
            }
            if (fresh_r) gs_player_set_gravity(g, p, 1.0f, 0.0f);
            else         gs_player_set_gravity(g, p, -1.0f, 0.0f);
            if (p->just_touched_inverter) p->vy = -p->vy;
            if (p->vy >= 0.0f) {
                p->run_dx = 0.0f; p->run_dy = 1.0f; p->angle = 90.0f;
                p->flip_y = fresh_r;
            } else {
                p->run_dx = 0.0f; p->run_dy = -1.0f; p->angle = 270.0f;
                p->flip_y = !fresh_r;
            }
            if (p->just_touched_inverter) p->vy = -p->vy;
        } else if (air_ud) {
            if (!p->on_round_tile) gs_player_play_anim(p, GS_ANIM_LAND, false);
            if (p->waiting_to_flip_scale) {
                p->waiting_to_flip_scale = false;
                if (p->grav_basic_dir == GS_DIR_UP || p->grav_basic_dir == GS_DIR_DOWN) {
                    p->flip_y = !p->flip_y;
                }
            }
            if ((p->touching & GS_DIR_DOWN) != 0u) gs_player_set_gravity(g, p, 0.0f, 1.0f);
            else                                   gs_player_set_gravity(g, p, 0.0f, -1.0f);
            if (p->vx >= 0.0f) {
                p->run_dx = 1.0f; p->run_dy = 0.0f; p->angle = 0.0f;
                if (g->num_players > 1u) {
                    p->flip_y = !fresh_down;
                }
            } else {
                p->run_dx = -1.0f; p->run_dy = 0.0f; p->angle = 180.0f;
                p->flip_y = fresh_down;
            }
        } else if (air_lr) {
            if (!p->on_round_tile) gs_player_play_anim(p, GS_ANIM_LAND, false);
            if (p->waiting_to_flip_scale) {
                p->waiting_to_flip_scale = false;
                if (p->grav_basic_dir == GS_DIR_LEFT || p->grav_basic_dir == GS_DIR_RIGHT) {
                    p->flip_y = !p->flip_y;
                }
            }
            bool touch_r = (p->touching & GS_DIR_RIGHT) != 0u;
            if (touch_r) gs_player_set_gravity(g, p, 1.0f, 0.0f);
            else         gs_player_set_gravity(g, p, -1.0f, 0.0f);
            if (p->vy >= 0.0f) {
                p->run_dx = 0.0f; p->run_dy = 1.0f; p->angle = 90.0f;
                p->flip_y = touch_r;
            } else {
                p->run_dx = 0.0f; p->run_dy = -1.0f; p->angle = 270.0f;
                p->flip_y = !touch_r;
            }
        } else if (fresh_down || fresh_up || fresh_wall) {
            p->dont_land_next_frame = false;
        }

        if (g->num_players > 1u && !p->waiting_to_flip_scale) {
            if (p->run_dx < -0.9f)      p->flip_y = (p->grav_basic_dir != GS_DIR_UP);
            else if (p->run_dx > 0.9f)  p->flip_y = (p->grav_basic_dir == GS_DIR_UP);
            else if (p->run_dy < -0.9f) p->flip_y = (p->grav_basic_dir != GS_DIR_RIGHT);
            else if (p->run_dy > 0.9f)  p->flip_y = (p->grav_basic_dir == GS_DIR_RIGHT);
        }
    }

    /* 9. Gravity flip execution & input buffering (L230-L234) */
    if (!p->dont_flip && !g->block_jump &&
        ((p->just_tapped && !p->tapped_last_frame) || p->missed_click_delay > 0.0f)) {
        if (p->just_tapped) p->tapped_last_frame = true;

        if (((p->touching & GS_DIR_ANY) != 0u || p->on_round_tile || p->on_round_tile_before) &&
            !p->dont_flip_now) {
            p->just_flipped = true;
            p->grav_dx = -p->grav_dx;
            p->grav_dy = -p->grav_dy;
            if (p->grav_dx == 0.0f) {
                p->vy = 290.0f * p->grav_dy;
                p->y += 0.1f * p->grav_dy;
            } else if (p->grav_dy == 0.0f) {
                p->vx = 290.0f * p->grav_dx;
                p->x += 0.1f * p->grav_dx;
            } else {
                p->vx = 290.0f * p->grav_dx;
                p->x += 0.1f * p->grav_dx;
                p->vy = 290.0f * p->grav_dy;
                p->y += 0.1f * p->grav_dy;
            }
            gs_player_set_gravity(g, p, p->grav_dx, p->grav_dy);
            p->on_round_tile_before = false;
            p->on_round_tile = false;
            if (p->vy > 0.0f) {
                gs_player_play_anim(p, GS_ANIM_FLIP, false);
                p->waiting_to_flip_scale = true;
            } else {
                gs_player_play_anim(p, GS_ANIM_FLIP_REV, false);
                p->flip_y = !p->flip_y;
            }
            if (!p->dont_attach || g->num_players > 1u) {
                p->missed_click_delay = 0.0f;
            }
            p->touching = 0u;
        } else if (p->just_tapped) {
            p->missed_click_delay = (g->num_players == 1u) ? 0.25f : 0.23f;
        }
    }
    if (p->just_tapped && (p->dont_flip || p->dont_flip_now)) {
        p->missed_click_delay = (g->num_players == 1u) ? 0.25f : 0.23f;
    }
    if (p->tapped_last_frame && !p->just_tapped) {
        p->tapped_last_frame = false;
    }

    /* 10. Ledge walk-off -> fall (L235-L236) */
    if (!p->on_round_tile && p->anim != GS_ANIM_FLIP && p->anim != GS_ANIM_FLIP_REV &&
        (p->touching & p->grav_basic_dir) == 0u && p->anim != GS_ANIM_FALL &&
        p->was_touching != 0u && !p->dont_fall_next_frame) {
        gs_player_play_anim(p, GS_ANIM_FALL, false);
        p->vx += 290.0f * p->grav_dx;
        p->vy += 290.0f * p->grav_dy;
    }

    /* 11. Acceleration & round-tile exit (L237-L240) */
    p->ax = 50.0f * p->grav_dx;
    p->ay = 50.0f * p->grav_dy;
    if (p->on_round_tile) {
        p->on_round_tile_before = true;
    } else if (p->on_round_tile_before) {
        p->on_round_tile_before = false;
        if (!is_air_anim(p->anim)) {
            gs_player_process_end_of_round(p);
        }
    } else {
        p->check_for_round_again = false;
        p->just_left_round_tile = false;
    }
    p->speed_tile_inc_set = false;
    p->round_tile_pos_set = false;
    p->on_round_tile = false;

    /* 12. Base run velocity + Multiplayer rubber-banding (L241-L261) */
    p->vx = g->level_speed * p->run_dx;
    p->vy = g->level_speed * p->run_dy;
    if (g->num_players > 1u && !p->multi_dont_accelerate) {
        float k = (g->level_direction == GS_DIR_DOWN || g->level_direction == GS_DIR_UP) ? 0.06f : 0.045f;
        float dist = 0.0f;
        bool behind = false;
        switch (g->level_direction) {
            case GS_DIR_LEFT:
                if (p->x > g->cam.cx) { dist = p->x - g->cam.cx; behind = true; }
                break;
            case GS_DIR_RIGHT:
                if (p->x < g->cam.cx - 44.0f) { dist = g->cam.cx - 44.0f - p->x; behind = true; }
                break;
            case GS_DIR_UP:
                if (p->y > g->cam.cy) { dist = p->y - g->cam.cy; behind = true; }
                break;
            case GS_DIR_DOWN:
                if (p->y < g->cam.cy - 44.0f) { dist = g->cam.cy - 44.0f - p->y; behind = true; }
                break;
            default: break;
        }
        if (behind) {
            float spd = g->level_speed + 10.0f + dist * k;
            p->vx = spd * p->run_dx;
            p->vy = spd * p->run_dy;
        }
    }

    /* 13. 1P camera deadzone reset + gravity velocity addition (L262-L265) */
    if (g->num_players == 1u) {
        /* 87.5x87.5 deadzone centered on 640x480 viewport */
        g->cam.dz_x = 276.25f;
        g->cam.dz_y = 196.25f;
        g->cam.dz_w = 87.5f;
        g->cam.dz_h = 87.5f;
    }
    if (is_air_anim(p->anim)) {
        p->vx += 290.0f * p->grav_dx;
        p->vy += 290.0f * p->grav_dy;
    } else if (p->anim != GS_ANIM_WALL) {
        p->vx += 50.0f * p->grav_dx;
        p->vy += 50.0f * p->grav_dy;
    } else if (g->num_players == 1u) {
        p->vx += 1050.0f * p->grav_dx;
        p->vy += 1050.0f * p->grav_dy;
        if ((p->angle > -20.0f && p->angle < 20.0f) ||
            (p->angle > 340.0f && p->angle < 380.0f) ||
            (p->angle > 160.0f && p->angle < 200.0f)) {
            g->cam.dz_y = 0.0f;
            g->cam.dz_h = 1000.0f;
        } else {
            g->cam.dz_x = 0.0f;
            g->cam.dz_w = 1000.0f;
        }
    } else {
        p->vx += 50.0f * p->grav_dx;
        p->vy += 50.0f * p->grav_dy;
    }

    /* 14. Round-tile zeroing / scrape nudge / save prev state (L266-L269) */
    if (p->on_round_tile_before) {
        p->vx = 0.0f;
        p->vy = 0.0f;
        p->ax = 0.0f;
        p->ay = 0.0f;
    } else {
        if ((p->touching == GS_DIR_RIGHT || p->touching == GS_DIR_LEFT) &&
            (p->anim == GS_ANIM_FLIP || p->anim == GS_ANIM_FLIP_REV)) {
            if (p->vy > -30.0f && p->vy < 30.0f) {
                if (p->vy > 0.0f) p->y += elapsed * (30.0f - p->vy);
                else              p->y -= elapsed * (30.0f + p->vy);
            }
        } else if ((p->touching == GS_DIR_UP || p->touching == GS_DIR_DOWN) &&
                   (p->anim == GS_ANIM_FLIP || p->anim == GS_ANIM_FLIP_REV)) {
            if (p->vx > -30.0f && p->vx < 30.0f) {
                if (p->vx > 0.0f) p->x += elapsed * (30.0f - p->vx);
                else              p->x -= elapsed * (30.0f + p->vx);
            }
        }
        p->prev_x = p->x;
        p->prev_y = p->y;
        p->prev_cx = p->cx;
        p->prev_cy = p->cy;
    }

    p->dont_fall_next_frame = false;
    p->just_touched_inverter = false;
    p->dont_flip_now = false;
    p->dont_flip = false;
    p->dont_attach = false;

    if (g->num_players > 1u) {
        p->running_vertically = !(p->run_basic_dir == GS_DIR_RIGHT || p->run_basic_dir == GS_DIR_LEFT);
        p->multi_dont_accelerate = false;
    }

    /* 15. FlxSprite.update (motion + touching swap + animation advance) (L270-L275) */
    p->last_x = p->x;
    p->last_y = p->y;
    flx_update_motion(&p->x, &p->y, &p->vx, &p->vy,
                      p->ax, p->ay, 0.0f, 0.0f, 10000.0f, 10000.0f, elapsed);
    p->was_touching = p->touching;
    p->touching = 0u;
    player_advance_anim(p, g->level_speed, elapsed);

    if (g->stop_player_movement) {
        p->x = p->prev_x;
        p->y = p->prev_y;
    }
    p->cx = p->x + GS_PLAYER_HALF;
    p->cy = p->y + GS_PLAYER_HALF;
}

/* -------------------------------------------------------------------------
 * Exact PlayState.playerCollideCallback (PlayState.js L1154-L1162)
 * ------------------------------------------------------------------------- */
void gs_player_collide_callback(GsGame *g, GsPlayer *p, const GsTile *t) {
    if (p->anim == GS_ANIM_RUN || p->anim == GS_ANIM_LAND || p->anim == GS_ANIM_WALL) {
        p->dont_attach = true;
    }
    if (is_air_anim(p->anim)) {
        if (p->touching == GS_DIR_RIGHT || p->touching == GS_DIR_LEFT) {
            if ((t->angle == 0u || t->angle == 180u) &&
                p->grav_basic_dir != GS_DIR_RIGHT && p->grav_basic_dir != GS_DIR_LEFT) {
                p->dont_attach = true;
                p->dont_flip = true;
            }
        } else if (p->touching == GS_DIR_UP || p->touching == GS_DIR_DOWN) {
            if ((t->angle == 90u || t->angle == 270u) &&
                p->grav_basic_dir != GS_DIR_UP && p->grav_basic_dir != GS_DIR_DOWN) {
                p->dont_attach = true;
                p->dont_flip = true;
            }
        } else if (g->num_players == 1u && p->touching == (GS_DIR_UP | GS_DIR_RIGHT)) {
            if (t->angle == 0u || t->angle == 180u) {
                p->touching = GS_DIR_UP;
                if (p->dont_attach) { p->angle = 0.0f; p->flip_y = true; }
                else p->vx = 0.1f;
            } else {
                p->touching = GS_DIR_RIGHT;
                if (p->dont_attach) { p->angle = 270.0f; p->flip_y = false; }
                else p->vy = -0.1f;
            }
        } else if (g->num_players == 1u && p->touching == (GS_DIR_UP | GS_DIR_LEFT)) {
            if (t->angle == 0u || t->angle == 180u) {
                p->touching = GS_DIR_UP;
                if (p->dont_attach) { p->angle = 180.0f; p->flip_y = false; }
                else p->vx = -0.1f;
            } else {
                p->touching = GS_DIR_LEFT;
                if (p->dont_attach) { p->angle = 270.0f; p->flip_y = true; }
                else p->vy = -0.1f;
            }
        } else if (g->num_players == 1u && p->touching == (GS_DIR_DOWN | GS_DIR_RIGHT)) {
            if (t->angle == 0u || t->angle == 180u) {
                p->touching = GS_DIR_DOWN;
                if (p->dont_attach) { p->angle = 0.0f; p->flip_y = false; }
                else p->vx = 0.1f;
            } else {
                p->touching = GS_DIR_RIGHT;
                if (p->dont_attach) { p->angle = 90.0f; p->flip_y = true; }
                else p->vy = 0.1f;
            }
        } else if (g->num_players == 1u && p->touching == (GS_DIR_DOWN | GS_DIR_LEFT)) {
            if (t->angle == 0u || t->angle == 180u) {
                p->touching = GS_DIR_DOWN;
                if (p->dont_attach) { p->angle = 180.0f; p->flip_y = true; }
                else p->vx = -0.1f;
            } else {
                p->touching = GS_DIR_LEFT;
                if (p->dont_attach) { p->angle = 90.0f; p->flip_y = false; }
                else p->vy = 0.1f;
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * Exact RoundCalculations (RoundCalculations.js L24-L344)
 * ------------------------------------------------------------------------- */
static void rc_correct_oa(GsOverlapArea *oa) {
    oa->w -= 2.0f; oa->h -= 2.0f;
    oa->x += 1.0f; oa->y += 1.0f;
}

static void rc_restore_oa(GsOverlapArea *oa) {
    oa->w += 2.0f; oa->h += 2.0f;
    oa->x -= 1.0f; oa->y -= 1.0f;
}

static bool rc_player_inside(const GsPlayer *p, const GsOverlapArea *oa) {
    switch (oa->health) {
        case 2500: return (p->cx > oa->x) && (p->cy < oa->y + oa->h);
        case 2501: return (p->cy > oa->y) && (p->cx < oa->x + oa->w);
        case 2502: return (p->cy > oa->y) && (p->cx > oa->x);
        case 2503: return (p->cx < oa->x + oa->w) && (p->cy < oa->y + oa->h);
        default:   return false;
    }
}

static bool rc_did_collide(GsRoundCalc *rc, GsPlayer *p, const GsOverlapArea *oa) {
    rc->just_hit_middle = false;
    if (p->on_round_tile_before || p->just_left_round_tile) {
        p->on_round_tile = true;
        gs_player_play_anim(p, GS_ANIM_RUN, false);
        p->round_tile_pos_set = true;
        return true;
    }
    if (p->was_touching != 0u) {
        bool hit = false;
        switch (oa->health) {
            case 2500:
                if (p->prev_cx < oa->x) {
                    if (almost_equal(oa->y - 44.0f, p->prev_y) || almost_equal(oa->y + 36.0f, p->prev_y)) hit = true;
                } else if (p->prev_cy > oa->y + oa->h) {
                    if (almost_equal(oa->x + oa->w, p->prev_x) || almost_equal(oa->x + oa->w - 80.0f, p->prev_x)) hit = true;
                }
                break;
            case 2501:
                if (p->prev_cy < oa->y) {
                    if (almost_equal(oa->x - 44.0f, p->prev_x) || almost_equal(oa->x + 36.0f, p->prev_x)) hit = true;
                } else if (p->prev_cx > oa->x + oa->w) {
                    if (almost_equal(oa->y + oa->h - 80.0f, p->prev_y) || almost_equal(oa->y + oa->h, p->prev_y)) hit = true;
                }
                break;
            case 2502:
                if (p->prev_cx < oa->x) {
                    if (almost_equal(oa->y + oa->h - 80.0f, p->prev_y) || almost_equal(oa->y + oa->h, p->prev_y)) hit = true;
                } else if (p->prev_cy < oa->y) {
                    if (almost_equal(oa->x + oa->w, p->prev_x) || almost_equal(oa->x + oa->w - 80.0f, p->prev_x)) hit = true;
                }
                break;
            case 2503:
                if (p->prev_cy > oa->y + oa->h) {
                    if (almost_equal(oa->x - 44.0f, p->prev_x) || almost_equal(oa->x + 36.0f, p->prev_x)) hit = true;
                } else if (p->prev_cx > oa->x + oa->w) {
                    if (almost_equal(oa->y - 44.0f, p->prev_y) || almost_equal(oa->y + 36.0f, p->prev_y)) hit = true;
                }
                break;
            default: break;
        }
        if (hit) {
            p->on_round_tile = true;
            p->round_tile_pos_set = true;
            return true;
        }
    }

    float dx = 0.0f, dy = 0.0f;
    switch (oa->health) {
        case 2500: dx = p->cx - oa->x;           dy = (oa->y + oa->h) - p->cy; break;
        case 2501: dx = p->cx - (oa->x + oa->w); dy = p->cy - oa->y;           break;
        case 2502: dx = p->cx - oa->x;           dy = p->cy - oa->y;           break;
        case 2503: dx = p->cx - (oa->x + oa->w); dy = (oa->y + oa->h) - p->cy; break;
        default:   return false;
    }
    float dist_sq = dx * dx + dy * dy;
    float r_max = rc->center_radius + 18.0f + 22.0f;
    float r_min = rc->center_radius - 18.0f - 22.0f;
    if (r_max * r_max >= dist_sq && r_min * r_min <= dist_sq) {
        p->on_round_tile = true;
        gs_player_play_anim(p, GS_ANIM_RUN, false);
        p->round_tile_pos_set = true;
        rc->just_hit_middle = true;
        return true;
    }
    return false;
}

static bool rc_set_player_on_top(GsRoundCalc *rc, GsPlayer *p, const GsOverlapArea *oa) {
    if (p->on_round_tile_before || p->just_left_round_tile) {
        if (p->just_left_round_tile && oa->x == p->prev_round_x) {
            p->on_top = !p->on_top;
        }
        rc->player_on_top = p->on_top;
        p->prev_round_x = oa->x;
        return rc->player_on_top;
    }
    p->prev_round_x = oa->x;
    bool on_top = false;
    switch (oa->health) {
        case 2500:
            if (p->prev_cx < oa->x && p->prev_cy > oa->y + 18.0f) {
                on_top = false;
            } else if (p->prev_cx >= oa->x + rc->center_radius) {
                on_top = true;
            } else {
                float dx = p->prev_cx - oa->x;
                float inside = rc->center_radius_sq - dx * dx;
                on_top = p->prev_cy < (oa->y + oa->h) - (inside > 0.0f ? sqrtf(inside) : 0.0f);
            }
            break;
        case 2501:
            if (p->prev_cx > oa->x + oa->h && p->prev_cy < oa->y + oa->h - 18.0f) {
                on_top = true;
            } else if (p->prev_cx > oa->x + 18.0f) {
                float dx = rc->center_radius - (p->prev_cx - oa->x - 18.0f);
                float inside = rc->center_radius_sq - dx * dx;
                on_top = p->prev_cy < oa->y + (inside > 0.0f ? sqrtf(inside) : 0.0f);
            } else {
                on_top = false;
            }
            break;
        case 2502:
            if (p->prev_cx < oa->x && p->prev_cy < oa->y + oa->h - 18.0f) {
                on_top = true;
            } else if (p->prev_cx < oa->x + oa->w - 18.0f) {
                float dx = p->prev_cx - oa->x;
                float inside = rc->center_radius_sq - dx * dx;
                on_top = p->prev_cy < oa->y + (inside > 0.0f ? sqrtf(inside) : 0.0f);
            } else {
                on_top = false;
            }
            break;
        case 2503:
            if (p->prev_cx > oa->x + oa->h && p->prev_cy > oa->y + 18.0f) {
                on_top = false;
            } else if (p->prev_cx <= oa->x + 18.0f) {
                on_top = true;
            } else {
                float dx = rc->center_radius - (p->prev_cx - oa->x - 18.0f);
                float inside = rc->center_radius_sq - dx * dx;
                on_top = p->prev_cy < (oa->y + oa->h) - (inside > 0.0f ? sqrtf(inside) : 0.0f);
            }
            break;
        default:
            on_top = false;
            break;
    }
    p->on_top = on_top;
    rc->player_on_top = on_top;
    return on_top;
}

static void rc_adjust_to_circle(const GsRoundCalc *rc, GsOverlapArea *oa) {
    switch (oa->health) {
        case 2500:
            if (rc->player_on_top) { oa->w += 22.0f; oa->y -= 22.0f; oa->h += 22.0f; }
            else                   { oa->y += 58.0f; oa->h -= 58.0f; oa->w -= 58.0f; }
            break;
        case 2501:
            if (rc->player_on_top) { oa->x += 58.0f; oa->w -= 58.0f; oa->h -= 58.0f; }
            else                   { oa->x -= 22.0f; oa->w += 22.0f; oa->h += 22.0f; }
            break;
        case 2502:
            if (rc->player_on_top) { oa->w -= 58.0f; oa->h -= 58.0f; }
            else                   { oa->w += 22.0f; oa->h += 22.0f; }
            break;
        case 2503:
            if (rc->player_on_top) { oa->x -= 22.0f; oa->w += 22.0f; oa->y -= 22.0f; oa->h += 22.0f; }
            else                   { oa->x += 58.0f; oa->w -= 58.0f; oa->y += 58.0f; oa->h -= 58.0f; }
            break;
        default: break;
    }
}

static void rc_restore_from_circle(const GsRoundCalc *rc, GsOverlapArea *oa) {
    switch (oa->health) {
        case 2500:
            if (rc->player_on_top) { oa->w -= 22.0f; oa->y += 22.0f; oa->h -= 22.0f; }
            else                   { oa->y -= 58.0f; oa->h += 58.0f; oa->w += 58.0f; }
            break;
        case 2501:
            if (rc->player_on_top) { oa->x -= 58.0f; oa->w += 58.0f; oa->h += 58.0f; }
            else                   { oa->x += 22.0f; oa->w -= 22.0f; oa->h -= 22.0f; }
            break;
        case 2502:
            if (rc->player_on_top) { oa->w += 58.0f; oa->h += 58.0f; }
            else                   { oa->w -= 22.0f; oa->h -= 22.0f; }
            break;
        case 2503:
            if (rc->player_on_top) { oa->x += 22.0f; oa->w -= 22.0f; oa->y += 22.0f; oa->h -= 22.0f; }
            else                   { oa->x -= 58.0f; oa->w += 58.0f; oa->y -= 58.0f; oa->h += 58.0f; }
            break;
        default: break;
    }
}

static int rc_circle_line_intersect(float ax, float ay, float bx, float by,
                                    float cx, float cy, float r,
                                    float out_x[2], float out_y[2]) {
    float dx = bx - ax;
    float dy = by - ay;
    float fx = cx - ax;
    float fy = cy - ay;
    float a_len_sq = dx * dx + dy * dy;
    if (a_len_sq <= 1e-12f) return 0;
    float proj = (dx * fx + dy * fy) / a_len_sq;
    float disc = proj * proj - (fx * fx + fy * fy - r * r) / a_len_sq;
    if (disc < 0.0f) return 0;
    float sq = sqrtf(disc);
    float t1 = -proj + sq;
    float t2 = -proj - sq;
    out_x[0] = ax - dx * t1;
    out_y[0] = ay - dy * t1;
    if (disc == 0.0f) return 1;
    out_x[1] = ax - dx * t2;
    out_y[1] = ay - dy * t2;
    return 2;
}

static void rc_set_hit_angle(GsRoundCalc *rc, GsPlayer *p, const GsOverlapArea *oa) {
    float ex = 0.0f, ey = 0.0f;
    switch (oa->health) {
        case 2500: ex = oa->x;          ey = oa->y + oa->h; break;
        case 2501: ex = oa->x + oa->w;  ey = oa->y;         break;
        case 2502: ex = oa->x;          ey = oa->y;         break;
        case 2503: ex = oa->x + oa->w;  ey = oa->y + oa->h; break;
        default: return;
    }
    float ix[2], iy[2];
    int n = rc_circle_line_intersect(p->prev_cx, p->prev_cy, p->cx, p->cy, ex, ey, oa->w, ix, iy);
    if (n == 0) return;

    int chosen = 0;
    if (n == 2) {
        float d0x = p->prev_cx - ix[0], d0y = p->prev_cy - iy[0];
        float d1x = p->prev_cx - ix[1], d1y = p->prev_cy - iy[1];
        int near_i = (d0x * d0x + d0y * d0y > d1x * d1x + d1y * d1y) ? 1 : 0;
        int far_i = 1 - near_i;
        if (p->cx > p->prev_cx)      chosen = (ix[near_i] > p->prev_cx) ? near_i : far_i;
        else if (p->cx < p->prev_cx) chosen = (ix[near_i] < p->prev_cx) ? near_i : far_i;
        else if (p->cy > p->prev_cy) chosen = (iy[near_i] > p->prev_cy) ? near_i : far_i;
        else if (p->cy < p->prev_cy) chosen = (iy[near_i] < p->prev_cy) ? near_i : far_i;
        else                         chosen = near_i;
    }

    p->angle = vec_radians(ix[chosen] - ex, iy[chosen] - ey) * GS_RAD2DEG + 90.0f;
    if (p->angle < 0.0f) p->angle += 360.0f;

    float move_ang = vec_radians(p->cx - p->prev_cx, p->cy - p->prev_cy) * GS_RAD2DEG;
    if (move_ang < 0.0f) move_ang += 360.0f;
    float diff = fabsf(p->angle - move_ang);
    float min_diff = (360.0f - diff < diff) ? (360.0f - diff) : diff;
    if (min_diff > 90.0f) {
        if (p->angle > rc->prev_angle) p->angle += 180.0f;
        else                           p->angle -= 180.0f;
    }
    if (p->angle < 0.0f) p->angle += 360.0f;
    if (p->angle > 270.0f && oa->health == 2502 && !rc->player_on_top) {
        p->angle -= 360.0f;
    } else if (p->angle > 360.0f) {
        p->angle -= 360.0f;
    }
    rc->prev_angle = p->angle;
}

static void rc_calculate_new_pos(GsGame *g, GsRoundCalc *rc, GsPlayer *p, const GsOverlapArea *oa, float elapsed) {
    float spd = g->level_speed;
    float d = oa->w;
    bool exited = false;
    float rem_x = 0.0f, rem_y = 0.0f;

    if (p->just_left_round_tile) {
        spd = p->added_vel_end_of_round;
        p->on_round_tile_before = true;
    }

    float step_deg = (d != 0.0f) ? (spd / d * elapsed * GS_RAD2DEG) : 0.0f;
    rc->opposite_gravity = false;
    p->last_x = p->x;
    p->last_y = p->y;

    float nx = p->cx, ny = p->cy;
    switch (oa->health) {
        case 2500:
            if (p->angle > 140.0f && p->angle < 310.0f) {
                rc->opposite_gravity = true;
                if (!p->on_round_tile_before && !rc->just_hit_middle && (p->cy - p->prev_cy) != 0.0f) {
                    step_deg *= (p->cy - (oa->y + oa->h)) / (p->cy - p->prev_cy);
                }
                step_deg = -step_deg;
                p->angle += step_deg;
                if (p->angle < 180.0f && step_deg != 0.0f) {
                    exited = true;
                    float frac = (180.0f - p->angle) / step_deg;
                    rem_x = spd * elapsed * frac;
                    p->angle = 180.0f;
                    p->run_dx = -1.0f;
                    p->run_dy = 0.0f;
                }
                if (!p->just_left_round_tile) { p->prev_x = p->x; p->prev_y = p->y; p->prev_cx = p->cx; p->prev_cy = p->cy; }
                nx = oa->x - sinf(GS_DEG2RAD * p->angle) * d;
                ny = oa->y + oa->h + cosf(GS_DEG2RAD * p->angle) * d;
            } else {
                if (!p->on_round_tile_before && !rc->just_hit_middle && (p->cx - p->prev_cx) != 0.0f) {
                    step_deg *= (p->cx - oa->x) / (p->cx - p->prev_cx);
                }
                p->angle += step_deg;
                if (p->angle > 90.0f && p->angle < 360.0f && step_deg != 0.0f) {
                    exited = true;
                    float frac = (p->angle - 90.0f) / step_deg;
                    rem_y = spd * elapsed * frac;
                    p->angle = 90.0f;
                }
                if (!p->just_left_round_tile) { p->prev_x = p->x; p->prev_y = p->y; p->prev_cx = p->cx; p->prev_cy = p->cy; }
                nx = oa->x + sinf(GS_DEG2RAD * p->angle) * d;
                ny = oa->y + d - cosf(GS_DEG2RAD * p->angle) * d;
            }
            break;

        case 2501:
            if (p->angle < 310.0f && p->angle > 140.0f) {
                rc->opposite_gravity = true;
                if (!p->on_round_tile_before && !rc->just_hit_middle && (p->cx - p->prev_cx) != 0.0f) {
                    step_deg *= (p->cx - (oa->x + oa->w)) / (p->cx - p->prev_cx);
                }
                step_deg = -step_deg;
                p->angle -= step_deg;
                if (p->angle > 270.0f && step_deg != 0.0f) {
                    exited = true;
                    float frac = (p->angle - 270.0f) / step_deg;
                    rem_y = spd * elapsed * frac;
                    p->angle = 270.0f;
                }
                if (!p->just_left_round_tile) { p->prev_x = p->x; p->prev_y = p->y; p->prev_cx = p->cx; p->prev_cy = p->cy; }
                nx = oa->x + oa->w + sinf(GS_DEG2RAD * p->angle) * d;
                ny = oa->y - cosf(GS_DEG2RAD * p->angle) * d;
            } else {
                if (!p->on_round_tile_before && !rc->just_hit_middle && (p->cy - p->prev_cy) != 0.0f) {
                    step_deg *= (p->cy - oa->y) / (p->cy - p->prev_cy);
                }
                p->angle -= step_deg;
                if (p->angle < 0.0f && step_deg != 0.0f) {
                    exited = true;
                    float frac = -p->angle / step_deg;
                    rem_x = spd * elapsed * frac;
                    p->angle = 0.0f;
                }
                if (!p->just_left_round_tile) { p->prev_x = p->x; p->prev_y = p->y; p->prev_cx = p->cx; p->prev_cy = p->cy; }
                nx = oa->x + oa->w - sinf(GS_DEG2RAD * p->angle) * d;
                ny = oa->y + cosf(GS_DEG2RAD * p->angle) * d;
            }
            break;

        case 2502:
            if (p->angle < 220.0f && p->angle > 50.0f) {
                rc->opposite_gravity = true;
                if (!p->on_round_tile_before && !rc->just_hit_middle && (p->cy - p->prev_cy) != 0.0f) {
                    step_deg *= (p->cy - oa->y) / (p->cy - p->prev_cy);
                }
                step_deg = -step_deg;
                p->angle -= step_deg;
                if (p->angle > 180.0f && step_deg != 0.0f) {
                    exited = true;
                    float frac = (p->angle - 180.0f) / step_deg;
                    rem_x = spd * elapsed * frac;
                    p->angle = 180.0f;
                }
                if (!p->just_left_round_tile) { p->prev_x = p->x; p->prev_y = p->y; p->prev_cx = p->cx; p->prev_cy = p->cy; }
                nx = oa->x + sinf(GS_DEG2RAD * p->angle) * d;
                ny = oa->y - cosf(GS_DEG2RAD * p->angle) * d;
            } else {
                if (!p->on_round_tile_before && !rc->just_hit_middle && (p->cx - p->prev_cx) != 0.0f) {
                    step_deg *= (p->cx - oa->x) / (p->cx - p->prev_cx);
                }
                p->angle -= step_deg;
                if (p->angle < -90.0f && step_deg != 0.0f) {
                    exited = true;
                    float frac = (p->angle + 90.0f) / step_deg;
                    rem_y = spd * elapsed * frac;
                    p->angle = 270.0f;
                }
                if (!p->just_left_round_tile) { p->prev_x = p->x; p->prev_y = p->y; p->prev_cx = p->cx; p->prev_cy = p->cy; }
                nx = oa->x - sinf(GS_DEG2RAD * p->angle) * d;
                ny = oa->y + cosf(GS_DEG2RAD * p->angle) * d;
            }
            break;

        case 2503:
            if (p->angle < 220.0f && p->angle > 50.0f) {
                rc->opposite_gravity = true;
                if (!p->on_round_tile_before && !rc->just_hit_middle && (p->cx - p->prev_cx) != 0.0f) {
                    step_deg *= (p->cx - (oa->x + oa->w)) / (p->cx - p->prev_cx);
                }
                step_deg = -step_deg;
                p->angle += step_deg;
                if (p->angle < 90.0f && step_deg != 0.0f) {
                    exited = true;
                    float frac = (90.0f - p->angle) / step_deg;
                    rem_y = -spd * elapsed * frac;
                    p->angle = 90.0f;
                }
                if (!p->just_left_round_tile) { p->prev_x = p->x; p->prev_y = p->y; p->prev_cx = p->cx; p->prev_cy = p->cy; }
                nx = oa->x + oa->w - sinf(GS_DEG2RAD * p->angle) * d;
                ny = oa->y + oa->h + cosf(GS_DEG2RAD * p->angle) * d;
            } else {
                if (!p->on_round_tile_before && !rc->just_hit_middle && (p->cy - p->prev_cy) != 0.0f) {
                    step_deg *= (p->cy - (oa->y + oa->h)) / (p->cy - p->prev_cy);
                }
                p->angle += step_deg;
                if (p->angle > 360.0f && step_deg != 0.0f) {
                    exited = true;
                    float frac = (p->angle - 360.0f) / step_deg;
                    rem_x = spd * elapsed * frac;
                    p->angle = 0.0f;
                }
                if (!p->just_left_round_tile) { p->prev_x = p->x; p->prev_y = p->y; p->prev_cx = p->cx; p->prev_cy = p->cy; }
                nx = oa->x + oa->w + sinf(GS_DEG2RAD * p->angle) * d;
                ny = oa->y + oa->h - cosf(GS_DEG2RAD * p->angle) * d;
            }
            break;

        default: break;
    }

    p->cx = nx;
    p->cy = ny;
    p->x = nx - GS_PLAYER_HALF;
    p->y = ny - GS_PLAYER_HALF;

    if (exited) {
        p->x += rem_x;
        p->y += rem_y;
        p->cx += rem_x;
        p->cy += rem_y;
        float add_v = (elapsed > 0.0f) ? ((rem_x + rem_y) / elapsed) : 0.0f;
        p->added_vel_end_of_round = add_v < 0.0f ? -add_v : add_v;
        p->on_round_tile = false;
        p->just_left_round_tile = true;
        p->check_for_round_again = true;
    } else {
        p->on_round_tile = true;
        p->just_left_round_tile = false;
    }
    gs_player_play_anim(p, GS_ANIM_RUN, false);
    p->round_tile_pos_set = true;
}

void gs_round_process_tile(GsGame *g, GsPlayer *p, GsOverlapArea *oa, float elapsed) {
    if (p->round_tile_pos_set && !p->just_left_round_tile) return;

    GsRoundCalc *rc = &g->round_calc;
    rc_correct_oa(oa);

    if (rc_player_inside(p, oa)) {
        rc->center_radius = oa->w - 18.0f;
        rc->center_radius_sq = rc->center_radius * rc->center_radius;
        p->vx -= 1050.0f * p->grav_dx;
        p->vy -= 1050.0f * p->grav_dy;

        if (rc_did_collide(rc, p, oa)) {
            rc_set_player_on_top(rc, p, oa);
            rc_adjust_to_circle(rc, oa);
            float rr = (oa->health == 2500 || oa->health == 2503) ? (oa->w + 22.0f) : (oa->w - 22.0f);
            rc->radius_sq = rr * rr;
            rc->prev_angle = p->angle;

            if (rc->just_hit_middle) {
                rc_set_hit_angle(rc, p, oa);
            }
            rc_calculate_new_pos(g, rc, p, oa, elapsed);

            /* ProcessEndOfTileCase (L111-L114) */
            float diff = fabsf(p->angle - rc->prev_angle);
            float min_diff = (360.0f - diff < diff) ? (360.0f - diff) : diff;
            if (min_diff > 90.0f) {
                if (p->angle < 0.0f) p->angle += 180.0f;
                else                 p->angle -= 180.0f;
                if (!rc->opposite_gravity) {
                    rc->opposite_gravity = rc->player_on_top;
                }
            }

            /* SetRunDirection (L115-L125) */
            float rad = GS_DEG2RAD * p->angle;
            p->run_dx = cosf(rad);
            p->run_dy = sinf(rad);

            /* SetGravity (L126-L143): rotate runDirection by +-90 deg */
            float rot_deg;
            if (rc->opposite_gravity) {
                if (rc->player_on_top) { rot_deg = -90.0f; p->flip_y = true;  }
                else                   { rot_deg =  90.0f; p->flip_y = false; }
            } else {
                if (rc->player_on_top) { rot_deg =  90.0f; p->flip_y = false; }
                else                   { rot_deg = -90.0f; p->flip_y = true;  }
            }
            float gr = GS_DEG2RAD * rot_deg;
            float s = sinf(gr), c = cosf(gr);
            float gx = p->run_dx * c - p->run_dy * s;
            float gy = p->run_dx * s + p->run_dy * c;
            gs_player_set_gravity(g, p, gx, gy);

            rc_restore_from_circle(rc, oa);
        }
    }

    rc_restore_oa(oa);
}

/* -------------------------------------------------------------------------
 * Exact Multiplayer Player-vs-Player Separation (PlayState.js L1909-L1931)
 * ------------------------------------------------------------------------- */
bool gs_collide_moving_players(GsGame *g, GsPlayer *a, GsPlayer *b) {
    if (a == b || !a->exists || !b->exists) return false;
    if (a->x + GS_PLAYER_HITBOX < b->x || a->x > b->x + GS_PLAYER_HITBOX ||
        a->y + GS_PLAYER_HITBOX < b->y || a->y > b->y + GS_PLAYER_HITBOX) {
        return false;
    }

    float min_ay = a->y + GS_PLAYER_HITBOX, min_by = b->y + GS_PLAYER_HITBOX;
    float ov_y = (min_ay < min_by ? min_ay : min_by) - (a->y > b->y ? a->y : b->y);
    if (ov_y < 0.0f) ov_y = 0.0f;

    float min_ax = a->x + GS_PLAYER_HITBOX, min_bx = b->x + GS_PLAYER_HITBOX;
    float ov_x = (min_ax < min_bx ? min_ax : min_bx) - (a->x > b->x ? a->x : b->x);
    if (ov_x < 0.0f) ov_x = 0.0f;

    bool a_ud = (a->touching & (GS_DIR_UP | GS_DIR_DOWN)) != 0u;
    bool b_ud = (b->touching & (GS_DIR_UP | GS_DIR_DOWN)) != 0u;
    bool a_lr = (a->touching & GS_DIR_WALL) != 0u;
    bool b_lr = (b->touching & GS_DIR_WALL) != 0u;

    bool resolve_y;
    if (ov_x > ov_y) {
        resolve_y = true;
        if (g->first_player_collide_iter && a_ud && b_ud) resolve_y = false;
    } else {
        resolve_y = false;
        if (g->first_player_collide_iter && a_lr && b_lr) resolve_y = true;
    }

    if (resolve_y) {
        if (a_ud && !b_ud) {
            if (a->y > b->y) {
                b->y = a->y - GS_PLAYER_HITBOX;
                b->touching |= GS_DIR_DOWN;
                if (b->grav_basic_dir != GS_DIR_DOWN) b->dont_attach = true;
                if (b->running_vertically != a->running_vertically && b->run_basic_dir != GS_DIR_UP) {
                    b->can_attach_to_player |= GS_DIR_DOWN;
                }
            } else {
                b->y = a->y + GS_PLAYER_HITBOX;
                b->touching |= GS_DIR_UP;
                if (b->grav_basic_dir != GS_DIR_UP) b->dont_attach = true;
                if (b->running_vertically != a->running_vertically && b->run_basic_dir != GS_DIR_DOWN) {
                    b->can_attach_to_player |= GS_DIR_UP;
                }
            }
        } else if (b_ud && !a_ud) {
            if (b->y > a->y) {
                a->y = b->y - GS_PLAYER_HITBOX;
                a->touching |= GS_DIR_DOWN;
                if (a->grav_basic_dir != GS_DIR_DOWN) a->dont_attach = true;
                if (a->running_vertically != b->running_vertically && a->run_basic_dir != GS_DIR_UP) {
                    a->can_attach_to_player |= GS_DIR_DOWN;
                }
            } else {
                a->y = b->y + GS_PLAYER_HITBOX;
                a->touching |= GS_DIR_UP;
                if (a->grav_basic_dir != GS_DIR_UP) a->dont_attach = true;
                if (a->running_vertically != b->running_vertically && a->run_basic_dir != GS_DIR_DOWN) {
                    a->can_attach_to_player |= GS_DIR_UP;
                }
            }
        } else if (!a_ud && !b_ud) {
            bool a_flip_push = a->just_flipped && !b->just_flipped &&
                ((a->grav_basic_dir == GS_DIR_UP && almost_equal(a->prev_y, b->prev_y + GS_PLAYER_HITBOX)) ||
                 (a->grav_basic_dir == GS_DIR_DOWN && almost_equal(b->prev_y, a->prev_y + GS_PLAYER_HITBOX)));
            bool b_flip_push = b->just_flipped && !a->just_flipped &&
                ((b->grav_basic_dir == GS_DIR_DOWN && almost_equal(a->prev_y, b->prev_y + GS_PLAYER_HITBOX)) ||
                 (b->grav_basic_dir == GS_DIR_UP && almost_equal(b->prev_y, a->prev_y + GS_PLAYER_HITBOX)));
            if (a_flip_push) {
                a->y = a->prev_y;
                if (b->y > a->y) { b->y = a->y + GS_PLAYER_HITBOX; b->touching |= GS_DIR_UP; a->touching |= GS_DIR_DOWN; }
                else             { b->y = a->y - GS_PLAYER_HITBOX; b->touching |= GS_DIR_DOWN; a->touching |= GS_DIR_UP; }
                b->dont_land_next_frame = true;
            } else if (b_flip_push) {
                b->y = b->prev_y;
                if (a->y > b->y) { a->y = b->y + GS_PLAYER_HITBOX; a->touching |= GS_DIR_UP; b->touching |= GS_DIR_DOWN; }
                else             { a->y = b->y - GS_PLAYER_HITBOX; a->touching |= GS_DIR_DOWN; b->touching |= GS_DIR_UP; }
                a->dont_land_next_frame = true;
            } else {
                float sum_v = fabsf(a->vy) + fabsf(b->vy);
                if (sum_v > 1e-6f) {
                    if (b->y > a->y) {
                        a->y -= (fabsf(a->vy) / sum_v) * ov_y;
                        b->y += (fabsf(b->vy) / sum_v) * ov_y;
                        if (b->vy < 0.0f && a->vy > 0.0f && (a->run_dy != -b->run_dy || a->run_dy == 0.0f)) {
                            b->touching |= GS_DIR_UP;
                            a->touching |= GS_DIR_DOWN;
                        }
                    } else {
                        a->y += (fabsf(a->vy) / sum_v) * ov_y;
                        b->y -= (fabsf(b->vy) / sum_v) * ov_y;
                        if (a->vy < 0.0f && b->vy > 0.0f && (a->run_dy != -b->run_dy || a->run_dy == 0.0f)) {
                            a->touching |= GS_DIR_UP;
                            b->touching |= GS_DIR_DOWN;
                        }
                    }
                }
            }
        }
    } else {
        if (a_lr && !b_lr) {
            if (a->x > b->x) {
                b->x = a->x - GS_PLAYER_HITBOX;
                b->touching |= GS_DIR_RIGHT;
                if (b->grav_basic_dir != GS_DIR_RIGHT) b->dont_attach = true;
                if (b->running_vertically != a->running_vertically && b->run_basic_dir != GS_DIR_LEFT) {
                    b->can_attach_to_player |= GS_DIR_RIGHT;
                }
            } else {
                b->x = a->x + GS_PLAYER_HITBOX;
                b->touching |= GS_DIR_LEFT;
                if (b->grav_basic_dir != GS_DIR_LEFT) b->dont_attach = true;
                if (b->running_vertically != a->running_vertically && b->run_basic_dir != GS_DIR_RIGHT) {
                    b->can_attach_to_player |= GS_DIR_LEFT;
                }
            }
        } else if (b_lr && !a_lr) {
            if (b->x > a->x) {
                a->x = b->x - GS_PLAYER_HITBOX;
                a->touching |= GS_DIR_RIGHT;
                if (a->grav_basic_dir != GS_DIR_RIGHT) a->dont_attach = true;
                if (a->running_vertically != b->running_vertically && a->run_basic_dir != GS_DIR_LEFT) {
                    a->can_attach_to_player |= GS_DIR_RIGHT;
                }
            } else {
                a->x = b->x + GS_PLAYER_HITBOX;
                a->touching |= GS_DIR_LEFT;
                if (a->grav_basic_dir != GS_DIR_LEFT) a->dont_attach = true;
                if (a->running_vertically != b->running_vertically && a->run_basic_dir != GS_DIR_RIGHT) {
                    a->can_attach_to_player |= GS_DIR_LEFT;
                }
            }
        } else if (!a_lr && !b_lr) {
            bool a_fp = a->just_flipped && !b->just_flipped &&
                ((a->grav_basic_dir == GS_DIR_LEFT && b->grav_basic_dir == GS_DIR_RIGHT && a->x > b->x) ||
                 (a->grav_basic_dir == GS_DIR_RIGHT && b->grav_basic_dir == GS_DIR_LEFT && b->x > a->x));
            bool b_fp = b->just_flipped && !a->just_flipped &&
                ((a->grav_basic_dir == GS_DIR_LEFT && b->grav_basic_dir == GS_DIR_RIGHT && a->x > b->x) ||
                 (a->grav_basic_dir == GS_DIR_RIGHT && b->grav_basic_dir == GS_DIR_LEFT && b->x > a->x));
            if (a_fp) {
                a->x = a->prev_x;
                if (b->x > a->x) { b->x = a->x + GS_PLAYER_HITBOX; b->touching |= GS_DIR_LEFT; a->touching |= GS_DIR_RIGHT; }
                else             { b->x = a->x - GS_PLAYER_HITBOX; b->touching |= GS_DIR_RIGHT; a->touching |= GS_DIR_LEFT; }
                b->dont_land_next_frame = true;
            } else if (b_fp) {
                b->x = b->prev_x;
                if (a->x > b->x) { a->x = b->x + GS_PLAYER_HITBOX; a->touching |= GS_DIR_LEFT; b->touching |= GS_DIR_RIGHT; }
                else             { a->x = b->x - GS_PLAYER_HITBOX; a->touching |= GS_DIR_RIGHT; b->touching |= GS_DIR_LEFT; }
                a->dont_land_next_frame = true;
            } else {
                float sum_v = fabsf(a->vx) + fabsf(b->vx);
                if (sum_v > 1e-6f) {
                    if (b->x > a->x) {
                        a->x -= (fabsf(a->vx) / sum_v) * ov_x;
                        b->x += (fabsf(b->vx) / sum_v) * ov_x;
                        if (b->vx < 0.0f && a->vx > 0.0f && (a->run_dx != -b->run_dx || a->run_dx == 0.0f)) {
                            b->touching |= GS_DIR_LEFT;
                            a->touching |= GS_DIR_RIGHT;
                        }
                    } else {
                        a->x += (fabsf(a->vx) / sum_v) * ov_x;
                        b->x -= (fabsf(b->vx) / sum_v) * ov_x;
                        if (a->vx < 0.0f && b->vx > 0.0f && (a->run_dx != -b->run_dx || a->run_dx == 0.0f)) {
                            a->touching |= GS_DIR_LEFT;
                            b->touching |= GS_DIR_RIGHT;
                        }
                    }
                }
            }
        }
    }

    g->first_player_collide_iter = false;
    return true;
}
