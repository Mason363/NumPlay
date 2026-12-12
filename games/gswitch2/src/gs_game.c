/* G-Switch 2: Complete Core Engine, Menus, Camera, Parallax & Gameplay Loop */
#include "gs_game.h"
#include "gs_gfx.h"
#include "gs_level.h"
#include "gs_physics.h"
#include "gs_story.h"
#include "../../common/np_text.h"
#include <math.h>
#include <string.h>

/* Exact G-Switch 2 Multi finish distances (Reg.js L67) */
static const float s_multi_finish_dist[6] = {
    13062.0f, 9679.0f, 9680.0f, 15088.0f, 11531.0f, 13606.0f
};

/* Default NumWorks 8-player keypad bindings */
static const uint8_t s_default_multi_keys[GS_MAX_PLAYERS] = {
    GS_KEY_SHIFT, GS_KEY_EXE, GS_KEY_LEFT, GS_KEY_RIGHT,
    GS_KEY_SEVEN, GS_KEY_NINE, GS_KEY_ZERO, GS_KEY_BACKSPACE
};

/* Exact palette colors derived from G-Switch 2 assets & MenuState.js */
#define COL_SKY_BG        GS_RGB565(149, 167, 173) /* 0xFF95A7AD */
#define COL_SKY_TOP       GS_RGB565(252, 232, 212) /* L4 top sky */
#define COL_WHITE         GS_RGB565(255, 255, 255)
#define COL_BLACK         GS_RGB565(0, 0, 0)
#define COL_DARK          GS_RGB565(28, 36, 46)
#define COL_STEEL         GS_RGB565(228, 236, 244)
#define COL_BLUE_ACCENT   GS_RGB565(122, 180, 234) /* title.png cyan-blue */
#define COL_BLUE_DARK     GS_RGB565(36, 108, 178)
#define COL_BLUE_KEY      GS_RGB565(62, 121, 175)  /* KeyIcon 0x3E79AF */
#define COL_GRAY_TEXT     GS_RGB565(96, 96, 96)
#define COL_LIGHT_GRAY    GS_RGB565(180, 188, 196)
#define COL_GOLD          GS_RGB565(250, 208, 64)
#define COL_GREEN         GS_RGB565(56, 200, 96)

/* -------------------------------------------------------------------------
 * NumWorks Key Labels
 * ------------------------------------------------------------------------- */
const char *gs_key_label(uint8_t k) {
    switch (k) {
        case GS_KEY_LEFT:      return "LEFT";
        case GS_KEY_UP:        return "UP";
        case GS_KEY_DOWN:      return "DWN";
        case GS_KEY_RIGHT:     return "RGHT";
        case GS_KEY_OK:        return "OK";
        case GS_KEY_BACK:      return "BACK";
        case GS_KEY_SHIFT:     return "SHFT";
        case GS_KEY_ALPHA:     return "ALPH";
        case GS_KEY_XNT:       return "XNT";
        case GS_KEY_VAR:       return "VAR";
        case GS_KEY_TOOLBOX:   return "TBOX";
        case GS_KEY_BACKSPACE: return "DEL";
        case GS_KEY_EXP:       return "EXP";
        case GS_KEY_LN:        return "LN";
        case GS_KEY_LOG:       return "LOG";
        case GS_KEY_IMAGINARY: return "i";
        case GS_KEY_COMMA:     return ",";
        case GS_KEY_POWER:     return "POW";
        case GS_KEY_SINE:      return "SIN";
        case GS_KEY_COSINE:    return "COS";
        case GS_KEY_TANGENT:   return "TAN";
        case GS_KEY_PI:        return "PI";
        case GS_KEY_SQRT:      return "SQRT";
        case GS_KEY_SQUARE:    return "X2";
        case GS_KEY_SEVEN:     return "7";
        case GS_KEY_EIGHT:     return "8";
        case GS_KEY_NINE:      return "9";
        case GS_KEY_LPAREN:    return "(";
        case GS_KEY_RPAREN:    return ")";
        case GS_KEY_FOUR:      return "4";
        case GS_KEY_FIVE:      return "5";
        case GS_KEY_SIX:       return "6";
        case GS_KEY_MULT:      return "x";
        case GS_KEY_DIV:       return "/";
        case GS_KEY_ONE:       return "1";
        case GS_KEY_TWO:       return "2";
        case GS_KEY_THREE:     return "3";
        case GS_KEY_PLUS:      return "+";
        case GS_KEY_MINUS:     return "-";
        case GS_KEY_ZERO:      return "0";
        case GS_KEY_DOT:       return ".";
        case GS_KEY_EE:        return "EE";
        case GS_KEY_ANS:       return "ANS";
        case GS_KEY_EXE:       return "EXE";
        default:               return "?";
    }
}

/* -------------------------------------------------------------------------
 * Persistent Save / Load (FNV-1a Checksum)
 * ------------------------------------------------------------------------- */
static uint32_t save_checksum(const GsSaveData *s) {
    const uint8_t *p = (const uint8_t *)s;
    size_t n = sizeof(*s) - sizeof(s->checksum);
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) {
        h ^= (uint32_t)p[i];
        h *= 16777619u;
    }
    return h;
}

static void save_set_defaults(GsSaveData *s) {
    memset(s, 0, sizeof(*s));
    s->magic = GS_SAVE_MAGIC;
    s->version = GS_SAVE_VERSION;
    s->level = 1u;
    s->last_checkpoint = -1;
    s->highest_checkpoint = 0u;
    s->current_char = 0u;
    s->unlocked_chars_mask = 0x01u; /* Char 0 always unlocked */
    s->num_multi_players = 6u;
    s->multi_humans_mask = 0x01u;   /* P1 human, P2..P8 CPU ready for instant solo/passplay */
    for (int i = 0; i < GS_MAX_PLAYERS; i++) {
        s->multi_keys[i] = s_default_multi_keys[i];
    }
    s->endless_max_score = 0;
    s->checksum = save_checksum(s);
}

bool gs_save_ok(const void *data, uint32_t len) {
    GsSaveData t;
    if (len != sizeof(t)) return false;
    memcpy(&t, data, sizeof(t));
    return t.magic == GS_SAVE_MAGIC && t.version == GS_SAVE_VERSION && t.checksum == save_checksum(&t);
}

void gs_game_load_save(GsGame *g) {
    GsSaveData tmp;
    size_t got = 0;
    if (gs_plat_save_read(&tmp, sizeof(tmp), &got) && gs_save_ok(&tmp, (uint32_t)got)) {
        if (tmp.level < 1u || tmp.level > 3u) tmp.level = 1u;
        if (tmp.last_checkpoint < -1 || tmp.last_checkpoint > 9) tmp.last_checkpoint = -1;
        if (tmp.current_char >= GS_NUM_CHARS) tmp.current_char = 0u;
        tmp.unlocked_chars_mask |= 0x01u;
        if (tmp.num_multi_players < 2u || tmp.num_multi_players > 8u) tmp.num_multi_players = 6u;
        g->save = tmp;
    } else {
        save_set_defaults(&g->save);
    }
}

void gs_game_write_save(const GsGame *g) {
    GsSaveData tmp = g->save;
    tmp.magic = GS_SAVE_MAGIC;
    tmp.version = GS_SAVE_VERSION;
    tmp.checksum = save_checksum(&tmp);
    gs_plat_save_write(&tmp, sizeof(tmp));
}

/* -------------------------------------------------------------------------
 * Parallax Background Setup & Update (PlayState.js L1251-L1332)
 * ------------------------------------------------------------------------- */
static void bg_init_menu(GsGame *g) {
    g->bg.x[0] = 0.0f; g->bg.y[0] = -1.0f;  g->bg.vx[0] = -50.0f;  g->bg.vy[0] = 0.0f;
    g->bg.x[1] = 0.0f; g->bg.y[1] = 145.0f; g->bg.vx[1] = -90.0f;  g->bg.vy[1] = 0.0f;
    g->bg.x[2] = 0.0f; g->bg.y[2] = 190.0f; g->bg.vx[2] = -180.0f; g->bg.vy[2] = 0.0f;
    g->bg.x[3] = 0.0f; g->bg.y[3] = 285.0f; g->bg.vx[3] = -240.0f; g->bg.vy[3] = 0.0f;
}

static void bg_update_menu(GsGame *g, float dt) {
    for (int i = 0; i < 4; i++) {
        g->bg.x[i] += g->bg.vx[i] * dt;
        while (g->bg.x[i] <= -640.0f) g->bg.x[i] += 640.0f;
        while (g->bg.x[i] > 0.0f)     g->bg.x[i] -= 640.0f;
    }
}

static void bg_init_play(GsGame *g) {
    g->bg.x[0] = g->cam.scroll_x; g->bg.y[0] = -1.0f;  g->bg.vx[0] = 0.0f; g->bg.vy[0] = 0.0f;
    g->bg.x[1] = g->cam.scroll_x; g->bg.y[1] = 150.0f; g->bg.vx[1] = 0.0f; g->bg.vy[1] = 0.0f;
    g->bg.x[2] = g->cam.scroll_x; g->bg.y[2] = 195.0f; g->bg.vx[2] = 0.0f; g->bg.vy[2] = 0.0f;
    g->bg.x[3] = g->cam.scroll_x; g->bg.y[3] = 300.0f; g->bg.vx[3] = 0.0f; g->bg.vy[3] = 0.0f;
}

static void bg_update_play(GsGame *g, float elapsed) {
    if (elapsed <= 1e-6f) return;
    float cam_vx = (g->cam.scroll_x - g->cam.last_scroll_x) / elapsed;
    float cam_vy = (g->cam.scroll_y - g->cam.last_scroll_y) / elapsed;
    if (fabsf(cam_vx) > g->level_speed) cam_vx = (cam_vx > 0.0f) ? g->level_speed : -g->level_speed;
    if (fabsf(cam_vy) > g->level_speed) cam_vy = (cam_vy > 0.0f) ? g->level_speed : -g->level_speed;

    static const float s_xf[4] = { 0.92f, 0.75f, 0.50f, 0.25f };
    static const float s_yf[4] = { -0.007f, -0.015f, -0.035f, -0.065f };

    for (int i = 0; i < 4; i++) {
        g->bg.vx[i] = s_xf[i] * cam_vx;
        g->bg.vy[i] = s_yf[i] * cam_vy;
    }

    /* Exact PlayState.js L1272-L1276 vertical clamps */
    if (g->bg.y[3] + g->bg.vy[3] * elapsed < 150.0f) {
        g->bg.y[3] = 150.0f;
        for (int i = 0; i < 4; i++) g->bg.vy[i] = 0.0f;
    }
    if (g->bg.y[0] + g->bg.vy[0] * elapsed > 0.0f) {
        g->bg.y[0] = 0.0f;
        for (int i = 0; i < 4; i++) g->bg.vy[i] = 0.0f;
    }

    for (int i = 0; i < 4; i++) {
        g->bg.x[i] += g->bg.vx[i] * elapsed;
        g->bg.y[i] += g->bg.vy[i] * elapsed;
    }

    if (g->bg.y[2] < 114.2f) g->bg.y[2] = 114.2f;
    if (g->bg.y[1] < 115.3f) g->bg.y[1] = 115.3f;
    if (g->bg.y[0] < -17.1f) g->bg.y[0] = -17.1f;
    if (g->bg.y[3] > 308.1f) g->bg.y[3] = 308.1f;
    if (g->bg.y[2] > 199.6f) g->bg.y[2] = 199.6f;
    if (g->bg.y[1] > 152.0f) g->bg.y[1] = 152.0f;

    /* Wrap relative to camera scroll_x into [scroll_x - 640, scroll_x] */
    for (int i = 0; i < 4; i++) {
        while (g->bg.x[i] + 640.0f < g->cam.scroll_x) g->bg.x[i] += 640.0f;
        while (g->bg.x[i] > g->cam.scroll_x)          g->bg.x[i] -= 640.0f;
    }
}

/* -------------------------------------------------------------------------
 * Camera Follow & Bounds Clamping (FlxCamera.updateFollow / updateScroll)
 * ------------------------------------------------------------------------- */
static void cam_update_follow(GsCamera *c) {
    if (!c->use_deadzone) {
        /* LOCKON: center on proxy camera_ */
        c->scroll_x = c->cx - 0.5f * GS_VIEW_W;
        c->scroll_y = c->cy - 0.5f * GS_VIEW_H;
    } else {
        float edge = c->cx - c->dz_x;
        if (c->scroll_target_x > edge) c->scroll_target_x = edge;
        edge = c->cx - c->dz_x - c->dz_w;
        if (c->scroll_target_x < edge) c->scroll_target_x = edge;

        edge = c->cy - c->dz_y;
        if (c->scroll_target_y > edge) c->scroll_target_y = edge;
        edge = c->cy - c->dz_y - c->dz_h;
        if (c->scroll_target_y < edge) c->scroll_target_y = edge;

        c->scroll_x = c->scroll_target_x;
        c->scroll_y = c->scroll_target_y;
    }

    float max_sx = c->max_scroll_x - GS_VIEW_W;
    float max_sy = c->max_scroll_y - GS_VIEW_H;
    if (c->scroll_x < c->min_scroll_x) c->scroll_x = c->min_scroll_x;
    if (c->scroll_x > max_sx)          c->scroll_x = max_sx;
    if (c->scroll_y < c->min_scroll_y) c->scroll_y = c->min_scroll_y;
    if (c->scroll_y > max_sy)          c->scroll_y = max_sy;
}

/* -------------------------------------------------------------------------
 * Enter Menu & Enter PlayState Setup (PlayState.js create / addPlayers)
 * ------------------------------------------------------------------------- */
static void enter_menu(GsGame *g) {
    g->screen = GS_SCREEN_MENU;
    g->overlay = GS_OVERLAY_NONE;
    g->endless_mode = false;
    g->num_players = 1u;
    g->menu_cursor = 0;
    g->menu_wheel_angle = 0.0f;
    g->menu_char_angle_off = 0.0f;
    g->menu_runner_timer = 0.0f;
    g->menu_runner_frame = 0;
    g->cam.fade_active = false;
    g->cam.fade_alpha = 0.0f;
    g->cam.flash_color = COL_BLACK;
    g->cam.flash_alpha = 1.0f;
    g->cam.flash_duration = 0.45f;
    g->cam.flash_cb = 0;
    bg_init_menu(g);

    if (g->go_straight_to_multi_options) {
        g->go_straight_to_multi_options = false;
        g->screen = GS_SCREEN_MULTI_SETUP;
        g->multi_row = 0;
        g->multi_col = 0;
    }
}

static void setup_play_state(GsGame *g) {
    g->screen = GS_SCREEN_PLAY;
    g->overlay = GS_OVERLAY_NONE;
    g->play_time = 0.0f;
    g->time_scale = 1.0f;
    g->block_jump = false;
    g->stop_player_movement = false;
    g->show_press_any_key = false;
    g->press_any_key_timer = 0.1f;
    g->press_any_key_blink = false;
    g->show_tap_hint = false;
    g->tap_hint_timer = 0.0f;
    g->tap_hint_visible = false;
    g->first_frame = true;
    g->second_frame = false;
    g->player_died = false;
    g->player_will_die = false;
    g->stop_camera = false;
    g->just_stopped_camera = false;
    g->gravity_changed = false;
    g->restart_time = 2.0f;
    g->orb_slow_down = 0.0f;
    g->orb_speed_up = 0.0f;
    g->already_showed_endless_orb = false;
    g->endless_score = 0.0f;
    g->processing_ending = 0.0f;
    g->change_zone_time = 999999.0f;
    g->multi_countdown = 4.0f;
    g->multi_go_alpha = 1.0f;
    g->multi_extra_dist_pool = 1000.0f;
    g->multi_showing_rankings = false;
    g->multi_rank_anim = 0.0f;
    g->waiting_for_multi_start = false;
    g->change_dir_timeout = 999.0f;
    g->level_direction = GS_DIR_RIGHT;
    g->level_prev_direction = GS_DIR_RIGHT;
    g->level_next_direction = GS_DIR_RIGHT;
    g->checkpoints_completed[9] = false;
    gs_story_reset(g);

    memset(&g->cam, 0, sizeof(g->cam));
    g->cam.flash_color = COL_BLACK;
    g->cam.flash_alpha = 1.0f;
    g->cam.flash_duration = 0.3f;

    uint8_t lv_idx;
    if (g->endless_mode) {
        g->save.last_checkpoint = -1;
        lv_idx = GS_LEVEL_ENDLESS_BASE; /* E1 */
    } else if (g->num_players > 1u) {
        lv_idx = (uint8_t)(GS_LEVEL_MULTI_BASE + (g->multi_level - 1u));
        static const float s_macc[6] = { 5.6f, 2.5f, 5.5f, 5.5f, 5.5f, 5.5f };
        g->multi_acc = s_macc[g->multi_level - 1u];
    } else {
        if (g->save.last_checkpoint < 0) {
            g->save.current_best_times[g->save.level - 1u] = 0.0f;
        }
        lv_idx = (uint8_t)(GS_LEVEL_STORY_BASE + (g->save.level - 1u));
    }

    gs_level_setup(g, lv_idx);
    const GsLevelMeta *lv = &gs_levels[lv_idx];

    /* World & camera bounds (PlayState.js L855-L862) */
    float pad = (g->num_players > 1u) ? (4.0f * GS_VIEW_W) : (1.4f * GS_VIEW_W);
    g->cam.min_scroll_x = (float)lv->lowest_x - pad;
    g->cam.max_scroll_x = (float)lv->highest_x + pad;
    g->cam.min_scroll_y = (float)lv->lowest_y - pad;
    g->cam.max_scroll_y = (float)lv->highest_y + pad;

    /* Spawn player(s) (PlayState.js L1661-L1747) */
    memset(g->players, 0, sizeof(g->players));
    if (g->num_players == 1u) {
        if (g->save.last_checkpoint < 0 || g->endless_mode) {
            gs_player_init(&g->players[0], (float)lv->player_start_x, (float)lv->player_start_y,
                           g->save.current_char, 1u);
            g->level_speed = g->endless_mode ? 225.0f : (float)lv->start_speed;
        } else {
            int cp = g->save.last_checkpoint;
            const GsCheckpointDef *cdef = &gs_checkpoints[lv->cp_offset + cp];
            int16_t spd = lv->cp_speeds[cp];
            float px = 0.0f, py = 0.0f;
            GsPlayer *p = &g->players[0];
            switch (cdef->angle) {
                case 0u:
                    px = (float)cdef->x - 22.0f; py = (float)cdef->y - 46.0f;
                    gs_player_init(p, px, py, g->save.current_char, 1u);
                    gs_player_set_gravity(g, p, 0.0f, 1.0f);
                    if (spd >= 0) { p->run_dx = 1.0f;  p->run_dy = 0.0f; p->angle = 0.0f;   p->flip_y = false; }
                    else          { p->run_dx = -1.0f; p->run_dy = 0.0f; p->angle = 180.0f; p->flip_y = true;  }
                    break;
                case 90u:
                    px = (float)cdef->x + 2.0f; py = (float)cdef->y - 22.0f;
                    gs_player_init(p, px, py, g->save.current_char, 1u);
                    gs_player_set_gravity(g, p, -1.0f, 0.0f);
                    if (spd >= 0) { p->run_dx = 0.0f; p->run_dy = 1.0f;  p->angle = 90.0f;  p->flip_y = false; }
                    else          { p->run_dx = 0.0f; p->run_dy = -1.0f; p->angle = 270.0f; p->flip_y = true;  }
                    break;
                case 180u:
                    px = (float)cdef->x - 22.0f; py = (float)cdef->y + 2.0f;
                    gs_player_init(p, px, py, g->save.current_char, 1u);
                    gs_player_set_gravity(g, p, 0.0f, -1.0f);
                    if (spd >= 0) { p->run_dx = 1.0f;  p->run_dy = 0.0f; p->angle = 0.0f;   p->flip_y = true;  }
                    else          { p->run_dx = -1.0f; p->run_dy = 0.0f; p->angle = 180.0f; p->flip_y = false; }
                    break;
                default: /* 270 */
                    px = (float)cdef->x - 46.0f; py = (float)cdef->y - 22.0f;
                    gs_player_init(p, px, py, g->save.current_char, 1u);
                    gs_player_set_gravity(g, p, 1.0f, 0.0f);
                    if (spd >= 0) { p->run_dx = 0.0f; p->run_dy = 1.0f;  p->angle = 90.0f;  p->flip_y = true;  }
                    else          { p->run_dx = 0.0f; p->run_dy = -1.0f; p->angle = 270.0f; p->flip_y = false; }
                    break;
            }
            g->level_speed = (float)(spd < 0 ? -spd : spd);
        }

        g->cam.use_deadzone = true;
        g->cam.dz_x = 276.25f; g->cam.dz_y = 196.25f;
        g->cam.dz_w = 87.5f;   g->cam.dz_h = 87.5f;
        g->cam.dir_x = g->players[0].run_dx;
        g->cam.dir_y = g->players[0].run_dy;
        float cam_to_p = 0.5f * GS_VIEW_W - 300.0f;
        g->cam.cx = g->players[0].x + cam_to_p;
        g->cam.cy = g->players[0].y;
        g->cam.scroll_x = g->cam.cx - 0.5f * GS_VIEW_W;
        g->cam.scroll_y = g->cam.cy - 0.5f * GS_VIEW_H;
        g->cam.scroll_target_x = g->cam.scroll_x;
        g->cam.scroll_target_y = g->cam.scroll_y;
        cam_update_follow(&g->cam);

        if (!g->endless_mode && g->save.last_checkpoint < 0 && g->save.level == 1u &&
            g->save.highest_checkpoint <= 1u) {
            g->show_tap_hint = true;
            g->tap_hint_visible = true;
            g->tap_hint_timer = 0.5f;
        }
        if (!g->endless_mode && g->save.last_checkpoint != 9 &&
            (g->save.last_checkpoint != -1 || g->save.level > 1u)) {
            g->show_press_any_key = true;
            g->stop_player_movement = true;
            g->players[0].anim_paused = true;
        }
    } else {
        /* Multiplayer 2..8 runners (PlayState.js L1663-L1724) */
        if (g->multi_level == 2u)      g->level_direction = GS_DIR_DOWN;
        else if (g->multi_level == 4u) g->level_direction = GS_DIR_UP;
        else                           g->level_direction = GS_DIR_RIGHT;
        g->level_prev_direction = g->level_direction;
        g->level_next_direction = g->level_direction;
        g->level_speed = (float)lv->start_speed;
        g->waiting_for_multi_start = true;
        g->num_players_alive = g->num_players;

        bool horiz = (g->level_direction == GS_DIR_RIGHT || g->level_direction == GS_DIR_LEFT);
        for (uint8_t c = 0; c < g->num_players; c++) {
            float sx = horiz ? (float)lv->player_start_x : (float)lv->multi_start_x[c];
            float sy = horiz ? (float)lv->multi_start_y[c] : (float)lv->player_start_y;
            gs_player_init(&g->players[c], sx, sy, c, g->num_players);
            g->players[c].player_num = c;
            g->players[c].multi_key = g->save.multi_keys[c];
            g->players[c].is_cpu = ((g->save.multi_humans_mask & (uint8_t)(1u << c)) == 0u);

            if (g->level_direction == GS_DIR_RIGHT) {
                g->players[c].run_dx = 1.0f; g->players[c].run_dy = 0.0f;
                gs_player_set_gravity(g, &g->players[c], 0.0f, 1.0f);
                g->players[c].angle = 0.0f;
                if (c > 2u) {
                    g->players[c].flip_y = true;
                    gs_player_set_gravity(g, &g->players[c], 0.0f, -1.0f);
                }
            } else if (g->level_direction == GS_DIR_DOWN) {
                g->players[c].run_dx = 0.0f; g->players[c].run_dy = 1.0f;
                gs_player_set_gravity(g, &g->players[c], -1.0f, 0.0f);
                g->players[c].angle = 90.0f;
                if (c > 3u) {
                    g->players[c].flip_y = true;
                    gs_player_set_gravity(g, &g->players[c], 1.0f, 0.0f);
                }
            } else if (g->level_direction == GS_DIR_UP) {
                g->players[c].run_dx = 0.0f; g->players[c].run_dy = -1.0f;
                gs_player_set_gravity(g, &g->players[c], -1.0f, 0.0f);
                g->players[c].angle = 270.0f;
                if (c > 3u) {
                    g->players[c].flip_y = true;
                    gs_player_set_gravity(g, &g->players[c], 1.0f, 0.0f);
                }
            }
            if (g->num_players > 6u && horiz) {
                g->players[c].y = 191.0f + 47.0f * (float)c;
                g->players[c].last_y = g->players[c].prev_y = g->players[c].y;
                g->players[c].cy = g->players[c].prev_cy = g->players[c].y + GS_PLAYER_HALF;
                if ((float)c < 0.5f * (float)g->num_players) {
                    g->players[c].flip_y = true;
                    gs_player_set_gravity(g, &g->players[c], 0.0f, -1.0f);
                } else {
                    g->players[c].flip_y = false;
                    gs_player_set_gravity(g, &g->players[c], 0.0f, 1.0f);
                }
            }
        }
        if (g->num_players > 1u) g->players[1].main_player = true;

        /* 3-pass random start slot shuffle (PlayState.js L1716-L1724) */
        for (int pass = 0; pass < 3; pass++) {
            for (uint8_t k = 0; k < g->num_players; k++) {
                uint8_t m = (uint8_t)gs_rand_int(g, 0, (int)g->num_players - 1);
                if (m != k) {
                    float tx = g->players[k].x, ty = g->players[k].y;
                    bool tf = g->players[k].flip_y;
                    float tgx = g->players[k].grav_dx, tgy = g->players[k].grav_dy;
                    g->players[k].x = g->players[m].x; g->players[k].y = g->players[m].y;
                    g->players[k].flip_y = g->players[m].flip_y;
                    gs_player_set_gravity(g, &g->players[k], g->players[m].grav_dx, g->players[m].grav_dy);
                    g->players[m].x = tx; g->players[m].y = ty;
                    g->players[m].flip_y = tf;
                    gs_player_set_gravity(g, &g->players[m], tgx, tgy);
                    g->players[k].last_x = g->players[k].prev_x = g->players[k].x;
                    g->players[k].last_y = g->players[k].prev_y = g->players[k].y;
                    g->players[m].last_x = g->players[m].prev_x = g->players[m].x;
                    g->players[m].last_y = g->players[m].prev_y = g->players[m].y;
                }
            }
        }

        g->cam.use_deadzone = false;
        if (horiz) { g->cam.cx = g->players[0].x; g->cam.cy = 378.0f; }
        else       { g->cam.cx = 242.0f;          g->cam.cy = g->players[0].y; }
        cam_update_follow(&g->cam);
    }

    g->cam.last_scroll_x = g->cam.scroll_x;
    g->cam.last_scroll_y = g->cam.scroll_y;
    bg_init_play(g);
    gs_level_update_streaming(g, GS_DT);
}

void gs_game_start_story(GsGame *g, uint8_t level_1_to_3, int8_t checkpoint_minus1_to_9) {
    if (level_1_to_3 < 1u || level_1_to_3 > 3u) level_1_to_3 = 1u;
    g->save.level = level_1_to_3;
    g->save.last_checkpoint = checkpoint_minus1_to_9;
    for (int i = 0; i < 10; i++) {
        g->checkpoints_completed[i] = (i <= checkpoint_minus1_to_9);
    }
    g->endless_mode = false;
    g->num_players = 1u;
    setup_play_state(g);
}

void gs_game_start_endless(GsGame *g) {
    g->endless_mode = true;
    g->num_players = 1u;
    setup_play_state(g);
}

void gs_game_start_multi(GsGame *g, uint8_t num_players, uint8_t round_1_to_6) {
    if (num_players < 2u) num_players = 2u;
    if (num_players > 8u) num_players = 8u;
    if (round_1_to_6 < 1u || round_1_to_6 > 6u) round_1_to_6 = 1u;
    g->endless_mode = false;
    g->num_players = num_players;
    g->multi_level = round_1_to_6;
    if (round_1_to_6 == 1u) {
        for (int i = 0; i < GS_MAX_PLAYERS; i++) {
            g->multi_total_scores[i] = 0.0f;
            g->multi_prev_ranks[i] = -1;
        }
        g->char_that_won_multi = -1;
        g->multi_num_winners = 0;
    }
    setup_play_state(g);
}

void gs_game_init(GsGame *g) {
    memset(g, 0, sizeof(*g));
    g->running = true;
    g->rng_state = gs_plat_random_seed();
    if (g->rng_state == 0u) g->rng_state = 0x12345678u;
    gs_game_load_save(g);
    enter_menu(g);
}

/* -------------------------------------------------------------------------
 * Multiplayer Scoring & Rankings Computation (PlayState.js L1404-L1550)
 * ------------------------------------------------------------------------- */
static void compute_multi_rankings(GsGame *g) {
    static const int16_t s_rank_pts[8] = { 10, 8, 6, 4, 3, 2, 1, 0 };
    uint8_t n = g->num_players;
    float dist_copy[GS_MAX_PLAYERS];
    uint8_t round_order[GS_MAX_PLAYERS];

    for (uint8_t i = 0; i < n; i++) {
        dist_copy[i] = g->players[i].distance_ran;
    }

    for (uint8_t rank = 0; rank < n; rank++) {
        float best = -1e9f;
        uint8_t best_i = 0;
        for (uint8_t k = 0; k < n; k++) {
            if (dist_copy[k] > best) {
                best = dist_copy[k];
                best_i = k;
            }
        }
        dist_copy[best_i] = -2e9f;
        round_order[rank] = best_i;
        g->players[best_i].multi_rank_pos = rank;
        g->players[best_i].multi_rank_score = s_rank_pts[rank];
        g->multi_total_scores[best_i] += (float)s_rank_pts[rank];
    }

    /* Tie averaging (PlayState.js L1454-L1468) */
    uint8_t i = 0;
    while (i < n) {
        uint8_t j = i + 1u;
        while (j < n && g->players[round_order[j]].distance_ran == g->players[round_order[i]].distance_ran) {
            j++;
        }
        if ((int)(j - i) > 1) {
            int sum = 0;
            for (uint8_t k = i; k < j; k++) sum += g->players[round_order[k]].multi_rank_score;
            int16_t avg = (int16_t)(sum / (int)(j - i));
            for (uint8_t k = i; k < j; k++) {
                uint8_t pi = round_order[k];
                g->multi_total_scores[pi] -= (float)g->players[pi].multi_rank_score;
                g->players[pi].multi_rank_score = avg;
                g->multi_total_scores[pi] += (float)avg;
            }
        }
        i = j;
    }

    /* Distance score [0..2.00] (PlayState.js L1469) */
    float fin = s_multi_finish_dist[g->multi_level - 1u];
    for (uint8_t k = 0; k < n; k++) {
        if (g->players[k].multi_finished) {
            g->players[k].multi_distance_score = 2.0f;
        } else {
            float ds = (g->players[k].distance_ran / fin) * 2.0f;
            if (ds < 0.0f) ds = 0.0f;
            if (ds >= 1.99f) ds = 1.99f;
            g->players[k].multi_distance_score = ds;
        }
        g->multi_total_scores[k] += g->players[k].multi_distance_score;
    }

    /* Overall tournament ranking order */
    float tot_copy[GS_MAX_PLAYERS];
    for (uint8_t k = 0; k < n; k++) tot_copy[k] = g->multi_total_scores[k];
    for (uint8_t pos = 0; pos < n; pos++) {
        float best = -1e9f;
        uint8_t best_i = 0;
        for (uint8_t k = 0; k < n; k++) {
            if (tot_copy[k] > best) {
                best = tot_copy[k];
                best_i = k;
            }
        }
        tot_copy[best_i] = -2e9f;
        g->final_order[pos] = best_i;
        g->players[best_i].multi_final_pos = pos;
    }

    /* Clamp displayed distance to finish line */
    for (uint8_t k = 0; k < n; k++) {
        if (g->players[k].distance_ran > fin) g->players[k].distance_ran = fin;
        if (g->players[k].distance_ran < 0.0f) g->players[k].distance_ran = 0.0f;
    }

    if (g->multi_level == 6u) {
        float top_score = g->multi_total_scores[g->final_order[0]];
        g->char_that_won_multi = (int8_t)g->final_order[0];
        g->multi_num_winners = 0;
        for (uint8_t k = 0; k < n; k++) {
            if (fabsf(g->multi_total_scores[g->final_order[k]] - top_score) < 0.005f) {
                g->multi_num_winners++;
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * Camera Flash & Fade Effects Update
 * ------------------------------------------------------------------------- */
static void update_camera_fx(GsGame *g, float dt) {
    if (g->cam.flash_alpha > 0.0f) {
        float dur = g->cam.flash_duration > 0.001f ? g->cam.flash_duration : 0.3f;
        g->cam.flash_alpha -= dt / dur;
        if (g->cam.flash_alpha <= 0.0f) {
            g->cam.flash_alpha = 0.0f;
            uint8_t cb = g->cam.flash_cb;
            g->cam.flash_cb = 0;
            if (cb == 1u) {
                /* onCaughtOrb -> open OrbWindowState */
                g->orb_slow_down = 0.0f;
                g->orb_speed_up = 999.0f;
                g->overlay = GS_OVERLAY_ORB;
            } else if (cb == 2u) {
                /* Menu flash done -> fade to black -> enter PlayState */
                g->cam.fade_color = COL_BLACK;
                g->cam.fade_alpha = 0.0f;
                g->cam.fade_duration = 0.35f;
                g->cam.fade_in = false;
                g->cam.fade_active = true;
                g->cam.fade_cb = 1u;
            }
        }
    }

    if (g->cam.fade_active) {
        float dur = g->cam.fade_duration > 0.001f ? g->cam.fade_duration : 0.4f;
        if (g->cam.fade_in) {
            g->cam.fade_alpha -= dt / dur;
            if (g->cam.fade_alpha <= 0.0f) {
                g->cam.fade_alpha = 0.0f;
                g->cam.fade_active = false;
            }
        } else {
            g->cam.fade_alpha += dt / dur;
            if (g->cam.fade_alpha >= 1.0f) {
                g->cam.fade_alpha = 1.0f;
                g->cam.fade_active = false;
                uint8_t cb = g->cam.fade_cb;
                g->cam.fade_cb = 0;
                if (cb == 1u) {
                    setup_play_state(g);
                } else if (cb == 2u) {
                    /* Ending fade complete */
                    gs_game_write_save(g);
                    if (g->save.level < 3u) {
                        g->save.level++;
                        g->save.last_checkpoint = -1;
                        memset(g->checkpoints_completed, 0, sizeof(g->checkpoints_completed));
                        setup_play_state(g);
                    } else {
                        enter_menu(g);
                    }
                } else if (cb == 3u) {
                    gs_game_write_save(g);
                    enter_menu(g);
                } else if (cb == 4u) {
                    if (g->multi_level < 6u) {
                        for (uint8_t k = 0; k < g->num_players; k++) {
                            g->multi_prev_ranks[k] = (int8_t)g->players[k].multi_final_pos;
                        }
                        g->multi_level++;
                    } else {
                        g->multi_level = 1u;
                        for (int i = 0; i < GS_MAX_PLAYERS; i++) {
                            g->multi_total_scores[i] = 0.0f;
                            g->multi_prev_ranks[i] = -1;
                        }
                    }
                    setup_play_state(g);
                } else if (cb == 5u) {
                    g->go_straight_to_multi_options = true;
                    enter_menu(g);
                }
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * Menu Screens Logic
 * ------------------------------------------------------------------------- */
static uint8_t list_unlocked_chars(const GsGame *g, uint8_t out[GS_NUM_CHARS]) {
    uint8_t cnt = 0;
    for (uint8_t i = 0; i < GS_NUM_CHARS; i++) {
        if ((g->save.unlocked_chars_mask & (uint8_t)(1u << i)) != 0u) {
            out[cnt++] = i;
        }
    }
    return cnt;
}

static bool key_confirm(uint64_t kp) {
    return gs_key_down(kp, GS_KEY_OK) || gs_key_down(kp, GS_KEY_EXE);
}

static void step_menu(GsGame *g) {
    bg_update_menu(g, GS_DT);
    g->menu_wheel_angle += 47.0f * GS_DT;
    while (g->menu_wheel_angle >= 360.0f) g->menu_wheel_angle -= 360.0f;

    g->menu_runner_timer += GS_DT;
    if (g->menu_runner_timer >= 0.05f) {
        g->menu_runner_timer -= 0.05f;
        g->menu_runner_frame = (uint8_t)((g->menu_runner_frame + 1u) % 6u);
    }

    if (g->menu_char_angle_off > 0.5f)       g->menu_char_angle_off -= 100.0f * GS_DT;
    else if (g->menu_char_angle_off < -0.5f) g->menu_char_angle_off += 100.0f * GS_DT;
    else                                     g->menu_char_angle_off = 0.0f;

    uint64_t kp = g->keys_pressed;
    if (g->cam.fade_active || g->cam.flash_cb != 0u) return;

    if (g->screen == GS_SCREEN_MENU) {
        if (gs_key_down(kp, GS_KEY_BACK)) {
            gs_game_write_save(g);
            g->running = false;
            return;
        }
        if (gs_key_down(kp, GS_KEY_UP))   g->menu_cursor = (g->menu_cursor + 3) % 4;
        if (gs_key_down(kp, GS_KEY_DOWN)) g->menu_cursor = (g->menu_cursor + 1) % 4;

        /* Left/Right switches unlocked character skins on wheel */
        uint8_t chars[GS_NUM_CHARS];
        uint8_t nchars = list_unlocked_chars(g, chars);
        if (nchars > 1u && (gs_key_down(kp, GS_KEY_LEFT) || gs_key_down(kp, GS_KEY_RIGHT))) {
            int cur = 0;
            for (uint8_t i = 0; i < nchars; i++) {
                if (chars[i] == g->save.current_char) cur = i;
            }
            if (gs_key_down(kp, GS_KEY_RIGHT) && cur + 1 < (int)nchars) {
                g->save.current_char = chars[cur + 1];
                g->menu_char_angle_off = -21.0f;
            } else if (gs_key_down(kp, GS_KEY_LEFT) && cur > 0) {
                g->save.current_char = chars[cur - 1];
                g->menu_char_angle_off = 21.0f;
            }
        }

        if (key_confirm(kp)) {
            if (g->menu_cursor == 0) {
                /* Play */
                bool has_progress = !(g->save.last_checkpoint == -1 && g->save.level == 1u && g->save.highest_checkpoint < 10u);
                if (has_progress) {
                    g->menu_ask_start_over = (g->save.highest_checkpoint < 10u);
                    g->modal_cursor = 1; /* Default Yes */
                    g->screen = GS_SCREEN_CONTINUE_MODAL;
                } else {
                    g->endless_mode = false;
                    g->num_players = 1u;
                    g->cam.flash_color = COL_WHITE;
                    g->cam.flash_alpha = 1.0f;
                    g->cam.flash_duration = 0.25f;
                    g->cam.flash_cb = 2u;
                }
            } else if (g->menu_cursor == 1) {
                /* Endless */
                g->endless_mode = true;
                g->num_players = 1u;
                g->cam.flash_color = COL_WHITE;
                g->cam.flash_alpha = 1.0f;
                g->cam.flash_duration = 0.25f;
                g->cam.flash_cb = 2u;
            } else if (g->menu_cursor == 2) {
                /* Multiplayer Setup */
                g->screen = GS_SCREEN_MULTI_SETUP;
                g->multi_row = 0;
                g->multi_col = 0;
            } else {
                /* Credits */
                g->screen = GS_SCREEN_CREDITS;
            }
        }
    } else if (g->screen == GS_SCREEN_CONTINUE_MODAL) {
        if (gs_key_down(kp, GS_KEY_LEFT) || gs_key_down(kp, GS_KEY_RIGHT)) {
            g->modal_cursor = 1 - g->modal_cursor;
        }
        if (gs_key_down(kp, GS_KEY_BACK)) {
            g->screen = GS_SCREEN_MENU;
        } else if (key_confirm(kp)) {
            if (g->modal_cursor == 1) {
                /* Continue */
                g->endless_mode = false;
                g->num_players = 1u;
                setup_play_state(g);
            } else if (g->menu_ask_start_over) {
                /* Start Over */
                g->save.level = 1u;
                g->save.last_checkpoint = -1;
                memset(g->checkpoints_completed, 0, sizeof(g->checkpoints_completed));
                g->endless_mode = false;
                g->num_players = 1u;
                setup_play_state(g);
            } else {
                /* Level Select */
                g->level_select_cursor = (int)g->save.level - 1;
                g->screen = GS_SCREEN_LEVEL_SELECT;
            }
        }
    } else if (g->screen == GS_SCREEN_LEVEL_SELECT) {
        if (g->level_select_cursor == 3) {
            /* Back button focused */
            if (gs_key_down(kp, GS_KEY_UP) || gs_key_down(kp, GS_KEY_RIGHT)) {
                g->level_select_cursor = 0;
            }
        } else {
            if (gs_key_down(kp, GS_KEY_LEFT) && g->level_select_cursor > 0)  g->level_select_cursor--;
            if (gs_key_down(kp, GS_KEY_RIGHT) && g->level_select_cursor < 2) g->level_select_cursor++;
            if (gs_key_down(kp, GS_KEY_DOWN)) g->level_select_cursor = 3;
        }
        if (gs_key_down(kp, GS_KEY_BACK)) {
            g->screen = GS_SCREEN_MENU;
        } else if (key_confirm(kp)) {
            if (g->level_select_cursor == 3) {
                g->screen = GS_SCREEN_MENU;
            } else {
                int lv = g->level_select_cursor + 1;
                if (g->save.highest_checkpoint >= (uint8_t)(10 * (lv - 1))) {
                    gs_game_start_story(g, (uint8_t)lv, -1);
                }
            }
        }
    } else if (g->screen == GS_SCREEN_MULTI_SETUP) {
        if (gs_key_down(kp, GS_KEY_BACK)) {
            gs_game_write_save(g);
            g->screen = GS_SCREEN_MENU;
            return;
        }
        if (gs_key_down(kp, GS_KEY_UP) && g->multi_row > 0) {
            g->multi_row--;
            if ((g->multi_row == 1 || g->multi_row == 2) &&
                g->multi_col >= (int)g->save.num_multi_players) {
                g->multi_col = (int)g->save.num_multi_players - 1;
            }
        }
        if (gs_key_down(kp, GS_KEY_DOWN) && g->multi_row < 4) {
            g->multi_row++;
            if (g->multi_row == 4) {
                g->multi_col = 1; /* Default to Play on bottom action bar */
            } else if ((g->multi_row == 1 || g->multi_row == 2) &&
                       g->multi_col >= (int)g->save.num_multi_players) {
                g->multi_col = (int)g->save.num_multi_players - 1;
            }
        }

        if (g->multi_row == 0) {
            /* Row 0: Number of players 2..8 */
            if (gs_key_down(kp, GS_KEY_LEFT) && g->save.num_multi_players > 2u)  g->save.num_multi_players--;
            if (gs_key_down(kp, GS_KEY_RIGHT) && g->save.num_multi_players < 8u) g->save.num_multi_players++;
            if (key_confirm(kp)) {
                g->multi_row = 1;
                if (g->multi_col >= (int)g->save.num_multi_players) {
                    g->multi_col = (int)g->save.num_multi_players - 1;
                }
            }
        } else if (g->multi_row == 1) {
            /* Row 1: Human / CPU circle buttons */
            if (g->multi_col >= (int)g->save.num_multi_players) g->multi_col = (int)g->save.num_multi_players - 1;
            if (gs_key_down(kp, GS_KEY_LEFT) && g->multi_col > 0) g->multi_col--;
            if (gs_key_down(kp, GS_KEY_RIGHT) && g->multi_col + 1 < (int)g->save.num_multi_players) g->multi_col++;
            if (key_confirm(kp)) {
                g->save.multi_humans_mask ^= (uint8_t)(1u << g->multi_col);
            }
        } else if (g->multi_row == 2) {
            /* Row 2: Per-character Keybind keycap buttons (exact G-Switch 2 rebinding) */
            if (g->multi_col >= (int)g->save.num_multi_players) g->multi_col = (int)g->save.num_multi_players - 1;
            if (gs_key_down(kp, GS_KEY_LEFT) && g->multi_col > 0) g->multi_col--;
            if (gs_key_down(kp, GS_KEY_RIGHT) && g->multi_col + 1 < (int)g->save.num_multi_players) g->multi_col++;
            if (key_confirm(kp)) {
                uint8_t bit = (uint8_t)(1u << g->multi_col);
                g->choose_key_player = g->multi_col;
                g->choose_key_was_cpu = ((g->save.multi_humans_mask & bit) == 0u);
                if (g->choose_key_was_cpu) {
                    g->save.multi_humans_mask |= bit;
                }
                g->choose_key_conflict = false;
                g->choose_key_conflict_key = 0u;
                g->screen = GS_SCREEN_CHOOSE_KEY;
            }
        } else if (g->multi_row == 3) {
            /* Row 3: Play against computer checkbox */
            if (key_confirm(kp) || gs_key_down(kp, GS_KEY_LEFT) || gs_key_down(kp, GS_KEY_RIGHT)) {
                int humans = 0;
                for (int i = 0; i < (int)g->save.num_multi_players; i++) {
                    if ((g->save.multi_humans_mask & (uint8_t)(1u << i)) != 0u) humans++;
                }
                if (humans == 1) {
                    g->save.multi_humans_mask = 0xFFu;
                } else {
                    g->save.multi_humans_mask = 0x01u;
                }
            }
        } else {
            /* Row 4: Bottom Back / Play buttons */
            if (gs_key_down(kp, GS_KEY_LEFT))  g->multi_col = 0;
            if (gs_key_down(kp, GS_KEY_RIGHT)) g->multi_col = 1;
            if (g->multi_col > 1) g->multi_col = 1;
            if (key_confirm(kp)) {
                gs_game_write_save(g);
                if (g->multi_col == 0) {
                    g->screen = GS_SCREEN_MENU;
                } else {
                    gs_game_start_multi(g, g->save.num_multi_players, 1u);
                }
            }
        }
    } else if (g->screen == GS_SCREEN_CHOOSE_KEY) {
        if (gs_key_down(kp, GS_KEY_BACK)) {
            if (g->choose_key_was_cpu) {
                g->save.multi_humans_mask &= (uint8_t)~(1u << g->choose_key_player);
            }
            g->choose_key_was_cpu = false;
            g->choose_key_conflict = false;
            g->screen = GS_SCREEN_MULTI_SETUP;
        } else if (kp != 0u) {
            uint64_t allowed = kp & ~(gs_key_bit(GS_KEY_HOME) | gs_key_bit(GS_KEY_ON_OFF) | gs_key_bit(GS_KEY_BACK));
            if (allowed != 0u) {
                for (uint8_t k = 0; k <= 52u; k++) {
                    if ((allowed & ((uint64_t)1u << k)) != 0u) {
                        /* Exact ChooseKeyWindowState.js duplicate & inactive-swap check */
                        bool conflict = false;
                        int swap_idx = -1;
                        for (int b = 0; b < GS_MAX_PLAYERS; b++) {
                            if (b == g->choose_key_player) continue;
                            if (g->save.multi_keys[b] == k) {
                                bool b_active_human = (b < (int)g->save.num_multi_players) &&
                                                      ((g->save.multi_humans_mask & (uint8_t)(1u << b)) != 0u);
                                if (b_active_human) {
                                    conflict = true;
                                    break;
                                } else {
                                    swap_idx = b;
                                }
                            }
                        }
                        if (conflict) {
                            g->choose_key_conflict = true;
                            g->choose_key_conflict_key = k;
                        } else {
                            if (swap_idx >= 0) {
                                g->save.multi_keys[swap_idx] = g->save.multi_keys[g->choose_key_player];
                            }
                            g->save.multi_keys[g->choose_key_player] = k;
                            g->choose_key_conflict = false;
                            g->choose_key_was_cpu = false;
                            gs_game_write_save(g);
                            g->screen = GS_SCREEN_MULTI_SETUP;
                        }
                        break;
                    }
                }
            }
        }
    } else if (g->screen == GS_SCREEN_CREDITS) {
        if (gs_key_down(kp, GS_KEY_BACK) || key_confirm(kp)) {
            g->screen = GS_SCREEN_MENU;
        }
    }
}

/* -------------------------------------------------------------------------
 * PlayState Fixed-Timestep Update (PlayState.js L507-L819)
 * ------------------------------------------------------------------------- */
static void step_play(GsGame *g) {
    uint64_t kp = g->keys_pressed;

    /* Handle Pause / Orb / Winner modal overlays */
    if (g->overlay == GS_OVERLAY_PAUSE) {
        if (gs_key_down(kp, GS_KEY_LEFT) || gs_key_down(kp, GS_KEY_RIGHT)) {
            g->modal_cursor = 1 - g->modal_cursor;
        }
        if (gs_key_down(kp, GS_KEY_BACK)) {
            g->overlay = GS_OVERLAY_NONE;
        } else if (key_confirm(kp)) {
            if (g->modal_cursor == 0) {
                /* Main Menu: asked first */
                g->overlay = GS_OVERLAY_QUIT;
                g->modal_cursor = 1; /* No */
            } else {
                /* Continue */
                g->overlay = GS_OVERLAY_NONE;
            }
        }
        return;
    }
    if (g->overlay == GS_OVERLAY_QUIT) {
        if (gs_key_down(kp, GS_KEY_LEFT) || gs_key_down(kp, GS_KEY_RIGHT)) {
            g->modal_cursor = 1 - g->modal_cursor;
        }
        if (gs_key_down(kp, GS_KEY_BACK) || (key_confirm(kp) && g->modal_cursor == 1)) {
            g->overlay = GS_OVERLAY_PAUSE;
            g->modal_cursor = 0;
        } else if (key_confirm(kp)) {
            g->overlay = GS_OVERLAY_NONE;
            g->cam.fade_color = COL_BLACK;
            g->cam.fade_alpha = 0.0f;
            g->cam.fade_duration = 0.3f;
            g->cam.fade_in = false;
            g->cam.fade_active = true;
            g->cam.fade_cb = 3u;
        }
        return;
    }

    if (g->overlay == GS_OVERLAY_ORB) {
        g->menu_runner_timer += GS_DT;
        if (g->menu_runner_timer >= 0.025f) {
            g->menu_runner_timer -= 0.025f;
            g->menu_runner_frame = (uint8_t)((g->menu_runner_frame + 1u) % 8u);
        }
        if (key_confirm(kp) || gs_key_down(kp, GS_KEY_BACK)) {
            g->overlay = GS_OVERLAY_NONE;
        }
        return;
    }

    if (g->overlay == GS_OVERLAY_WINNER) {
        g->menu_runner_timer += GS_DT;
        if (g->menu_runner_timer >= 0.055f) {
            g->menu_runner_timer -= 0.055f;
            g->menu_runner_frame = (uint8_t)((g->menu_runner_frame + 1u) % 8u);
        }
        if (key_confirm(kp) || gs_key_down(kp, GS_KEY_BACK)) {
            g->overlay = GS_OVERLAY_NONE;
            g->char_that_won_multi = -1;
        }
        return;
    }

    /* Pause trigger via Back key */
    if (gs_key_down(kp, GS_KEY_BACK) && !g->multi_showing_rankings) {
        gs_game_write_save(g);
        g->overlay = GS_OVERLAY_PAUSE;
        g->modal_cursor = 1; /* Default Continue */
        return;
    }

    float elapsed = GS_DT * g->time_scale;

    /* Story best time accumulator */
    if (g->num_players == 1u && !g->endless_mode && !g->show_press_any_key) {
        g->save.current_best_times[g->save.level - 1u] += elapsed;
    }

    /* Press-any-key checkpoint resume overlay (PlayState.js L549-L562) */
    if (g->show_press_any_key) {
        g->press_any_key_timer -= GS_DT;
        if (g->press_any_key_timer <= 0.0f) {
            g->press_any_key_blink = !g->press_any_key_blink;
            g->press_any_key_timer = g->press_any_key_blink ? 0.7f : 0.25f;
            g->players[0].alpha = g->press_any_key_blink ? 1.0f : 0.0f;
        }
        uint64_t any_key = kp & ~(gs_key_bit(GS_KEY_BACK) | gs_key_bit(GS_KEY_HOME) | gs_key_bit(GS_KEY_ON_OFF));
        if (any_key != 0u) {
            g->show_press_any_key = false;
            g->stop_player_movement = false;
            g->players[0].anim_paused = false;
            g->players[0].alpha = 1.0f;
        }
    }

    /* Level 1 initial "Press any key to flip" hint */
    if (g->show_tap_hint) {
        g->tap_hint_timer -= elapsed;
        if (g->tap_hint_timer <= 0.0f) {
            g->tap_hint_visible = !g->tap_hint_visible;
            g->tap_hint_timer = g->tap_hint_visible ? 0.5f : 0.2f;
        }
        if ((kp & ~(gs_key_bit(GS_KEY_BACK) | gs_key_bit(GS_KEY_HOME) | gs_key_bit(GS_KEY_ON_OFF))) != 0u) {
            g->show_tap_hint = false;
            g->tap_hint_visible = false;
        }
    }

    /* Multiplayer pre-round wait & 3-2-1-GO countdown (PlayState.js L517-L541) */
    if (g->num_players > 1u && g->waiting_for_multi_start && g->multi_countdown > 3.5f) {
        if (key_confirm(kp)) {
            g->multi_countdown = 2.5f;
        } else {
            g->tap_hint_timer -= elapsed;
            if (g->tap_hint_timer <= 0.0f) {
                g->tap_hint_visible = !g->tap_hint_visible;
                g->tap_hint_timer = g->tap_hint_visible ? 0.5f : 0.2f;
            }
        }
    }
    if (g->multi_countdown <= 3.0f) {
        g->multi_countdown -= 2.0f * elapsed;
        if (g->multi_countdown <= 0.0f) {
            if (g->waiting_for_multi_start) {
                g->waiting_for_multi_start = false;
                g->multi_go_alpha = 1.0f;
                switch (g->level_direction) {
                    case GS_DIR_LEFT:  g->cam.cvx = -g->level_speed; g->cam.cvy = 0.0f; break;
                    case GS_DIR_RIGHT: g->cam.cvx =  g->level_speed; g->cam.cvy = 0.0f; break;
                    case GS_DIR_UP:    g->cam.cvx = 0.0f; g->cam.cvy = -g->level_speed; break;
                    case GS_DIR_DOWN:  g->cam.cvx = 0.0f; g->cam.cvy =  g->level_speed; break;
                    default: break;
                }
            } else {
                g->multi_countdown -= elapsed;
                if (g->multi_countdown < -1.4f) {
                    g->multi_go_alpha -= 3.0f * elapsed;
                    if (g->multi_go_alpha <= 0.0f) {
                        g->multi_go_alpha = 0.0f;
                        g->multi_countdown = 4.0f;
                    }
                }
            }
        }
    }

    /* Secret Orb time-dilation ramp (PlayState.js L543) */
    if (g->orb_slow_down > 0.0f) {
        g->orb_slow_down -= elapsed;
        g->time_scale -= 1.65f * elapsed;
        if (g->time_scale < 0.2f) g->time_scale = 0.2f;
    } else if (g->orb_speed_up > 0.0f) {
        g->orb_speed_up += elapsed;
        g->time_scale += 1.05f * elapsed;
        if (g->time_scale >= 1.0f) {
            g->time_scale = 1.0f;
            g->orb_speed_up = 0.0f;
        }
    }

    /* Update camera_ proxy & cameraPushCompensation (super.update in PlayState) */
    flx_update_motion(&g->cam.cx, &g->cam.cy, &g->cam.cvx, &g->cam.cvy,
                      0.0f, 0.0f, 0.0f, 0.0f, 10000.0f, 10000.0f, elapsed);
    flx_update_motion(&g->cam.push_x, &g->cam.push_y, &g->cam.push_vx, &g->cam.push_vy,
                      0.0f, 0.0f, g->cam.push_drag_x, g->cam.push_drag_y, 10000.0f, 10000.0f, elapsed);

    /* Update players & active tiles */
    for (uint8_t i = 0; i < g->num_players; i++) {
        gs_player_update(g, &g->players[i], elapsed);
    }
    gs_level_update_tiles(g, elapsed);

    /* First 0.11s anti-flip lockout in 1P (PlayState.js L563) */
    if (g->num_players == 1u) {
        if (g->play_time < 0.11f) {
            g->players[0].dont_flip = true;
            g->players[0].dont_flip_now = true;
            g->players[0].missed_click_delay = 0.0f;
        } else if (g->play_time < 0.33f) {
            g->players[0].dont_flip = false;
            g->players[0].dont_flip_now = false;
        }
    }

    /* Endless acceleration & score (PlayState.js L564) */
    if (g->endless_mode) {
        g->level_speed += GS_ENDLESS_ACC * elapsed;
        if (!g->stop_camera) {
            g->endless_score += g->level_speed * elapsed * 0.04f;
        }
        if ((int32_t)g->endless_score > g->save.endless_max_score) {
            g->save.endless_max_score = (int32_t)g->endless_score;
        }
    }

    /* Story ending dialogs (PlayState.js L565-L594) */
    if (g->processing_ending > 0.0f) {
        gs_story_update(g, elapsed);
    }

    /* Solid tile collisions (PlayState.js L595-L699) */
    if (!g->players[0].on_round_tile_before) {
        if (g->num_players == 1u) {
            GsPlayer *p = &g->players[0];
            if (p->exists) {
                for (int i = 0; i < GS_MAX_ACTIVE_TILES; i++) {
                    const GsTile *t = &g->tiles[i];
                    if (!t->exists || !t->solid) continue;
                    if (flx_aabb_overlap(p->x, p->y, GS_PLAYER_HITBOX, GS_PLAYER_HITBOX, t->x, t->y, t->w, t->h)) {
                        if (flx_separate_player_tile(p, t)) {
                            gs_player_collide_callback(g, p, t);
                        }
                    }
                }
            }
        } else {
            /* Multiplayer: tiles pass 1 -> multi-start clamp -> front clamp -> player-vs-player -> tiles pass 2 */
            for (uint8_t pi = 0; pi < g->num_players; pi++) {
                GsPlayer *p = &g->players[pi];
                if (!p->exists) continue;
                for (int i = 0; i < GS_MAX_ACTIVE_TILES; i++) {
                    const GsTile *t = &g->tiles[i];
                    if (!t->exists || !t->solid) continue;
                    if (flx_aabb_overlap(p->x, p->y, GS_PLAYER_HITBOX, GS_PLAYER_HITBOX, t->x, t->y, t->w, t->h)) {
                        if (flx_separate_player_tile(p, t)) {
                            gs_player_collide_callback(g, p, t);
                        }
                    }
                }
            }
            if (g->waiting_for_multi_start) {
                bool horiz = (g->level_direction == GS_DIR_RIGHT || g->level_direction == GS_DIR_LEFT);
                for (uint8_t pi = 0; pi < g->num_players; pi++) {
                    if (horiz) g->players[pi].x = g->players[pi].prev_x;
                    else       g->players[pi].y = g->players[pi].prev_y;
                }
            }

            bool dir_changed = false;
            if (g->change_dir_timeout < 99.0f) g->change_dir_timeout -= elapsed;

            for (uint8_t pi = 0; pi < g->num_players; pi++) {
                GsPlayer *p = &g->players[pi];
                if (!p->exists) continue;
                if ((p->touching & p->run_basic_dir) != 0u && !p->dont_attach) {
                    p->going_to_attach_in_run_dir = true;
                }
                p->can_attach_to_player = 0u;
                p->touching_front = false;
                float saved_x = p->x, saved_y = p->y;
                uint16_t saved_t = p->touching;

                switch (g->level_next_direction) {
                    case GS_DIR_LEFT:
                        if (p->vx < 0.0f && p->x < g->cam.cx) {
                            p->x = g->cam.cx; p->touching |= GS_DIR_LEFT; p->touching_front = true;
                        }
                        break;
                    case GS_DIR_RIGHT:
                        if (p->vx > 0.0f && p->x > g->cam.cx - 44.0f) {
                            p->x = g->cam.cx - 44.0f; p->touching |= GS_DIR_RIGHT; p->touching_front = true;
                        }
                        break;
                    case GS_DIR_UP:
                        if (p->vy < 0.0f && p->y < g->cam.cy) {
                            p->y = g->cam.cy; p->touching |= GS_DIR_UP; p->touching_front = true;
                        }
                        break;
                    case GS_DIR_DOWN:
                        if (p->vy > 0.0f && p->y > g->cam.cy - 44.0f) {
                            p->y = g->cam.cy - 44.0f; p->touching |= GS_DIR_DOWN; p->touching_front = true;
                        }
                        break;
                    default: break;
                }

                if ((p->touching_front || g->change_dir_timeout <= 0.0f) && g->level_direction == 0u) {
                    if (p->run_basic_dir == g->level_next_direction ||
                        p->grav_basic_dir == g->level_next_direction ||
                        g->change_dir_timeout <= 0.0f) {
                        dir_changed = true;
                        switch (g->level_prev_direction) {
                            case GS_DIR_LEFT:
                                if (p->last_x < g->change_dir_x || g->change_dir_timeout <= 0.0f)
                                    g->level_direction = g->level_prev_direction = g->level_next_direction;
                                break;
                            case GS_DIR_RIGHT:
                                if (p->last_x > g->change_dir_x || g->change_dir_timeout <= 0.0f)
                                    g->level_direction = g->level_prev_direction = g->level_next_direction;
                                break;
                            case GS_DIR_UP:
                                if (p->last_y < g->change_dir_y || g->change_dir_timeout <= 0.0f)
                                    g->level_direction = g->level_prev_direction = g->level_next_direction;
                                break;
                            case GS_DIR_DOWN:
                                if (p->last_y > g->change_dir_y || g->change_dir_timeout <= 0.0f)
                                    g->level_direction = g->level_prev_direction = g->level_next_direction;
                                break;
                            default: break;
                        }
                        g->change_dir_timeout = 999.0f;
                    }
                    if (g->level_direction == 0u) {
                        p->touching_front = false;
                        p->x = saved_x; p->y = saved_y; p->touching = saved_t;
                    }
                }
            }

            /* Iterative player-vs-player stacking (up to numPlayers + 2 passes) */
            g->first_player_collide_iter = true;
            for (int iter = 0; iter <= (int)g->num_players + 1; iter++) {
                bool any = false;
                for (uint8_t i = 0; i < g->num_players; i++) {
                    if (!g->players[i].exists) continue;
                    for (uint8_t j = i + 1u; j < g->num_players; j++) {
                        if (!g->players[j].exists) continue;
                        if (gs_collide_moving_players(g, &g->players[i], &g->players[j])) {
                            any = true;
                        }
                    }
                }
                if (!any) break;
            }

            for (uint8_t pi = 0; pi < g->num_players; pi++) {
                if ((g->players[pi].touching & g->level_direction) != 0u) {
                    g->players[pi].multi_dont_accelerate = true;
                }
            }

            /* Tiles pass 2 after stacking */
            for (uint8_t pi = 0; pi < g->num_players; pi++) {
                GsPlayer *p = &g->players[pi];
                if (!p->exists) continue;
                for (int i = 0; i < GS_MAX_ACTIVE_TILES; i++) {
                    const GsTile *t = &g->tiles[i];
                    if (!t->exists || !t->solid) continue;
                    if (flx_aabb_overlap(p->x, p->y, GS_PLAYER_HITBOX, GS_PLAYER_HITBOX, t->x, t->y, t->w, t->h)) {
                        if (flx_separate_player_tile(p, t)) {
                            gs_player_collide_callback(g, p, t);
                        }
                    }
                }
            }

            for (uint8_t pi = 0; pi < g->num_players; pi++) {
                GsPlayer *p = &g->players[pi];
                if (!p->exists) continue;
                if (p->touching_front) {
                    p->touching &= (uint16_t)~g->level_direction;
                }
                p->dont_flip_now = true;
                if ((p->touching & p->grav_basic_dir) != 0u) {
                    p->dont_flip_now = false;
                    if (p->dont_attach) {
                        p->dont_attach = false;
                        p->touching = p->grav_basic_dir;
                    }
                } else if ((p->touching & p->run_basic_dir) != 0u && p->going_to_attach_in_run_dir) {
                    p->dont_flip_now = false;
                }
                if (p->can_attach_to_player != 0u && p->dont_attach) {
                    p->dont_attach = false;
                    p->dont_flip_now = false;
                    p->dont_flip = false;
                }
                p->going_to_attach_in_run_dir = false;
            }

            if (dir_changed) {
                for (uint8_t pi = 0; pi < g->num_players; pi++) {
                    GsPlayer *p = &g->players[pi];
                    if (!p->exists) continue;
                    switch (g->level_direction) {
                        case GS_DIR_LEFT:  p->distance_ran += g->cam.cx + 0.5f * GS_VIEW_W - p->x; break;
                        case GS_DIR_RIGHT: p->distance_ran += 0.5f * GS_VIEW_W - (g->cam.cx - (p->x + 44.0f)); break;
                        case GS_DIR_UP:    p->distance_ran += g->cam.cy + 0.5f * GS_VIEW_H - p->y; break;
                        case GS_DIR_DOWN:  p->distance_ran += 0.5f * GS_VIEW_H - (g->cam.cy - (p->y + 44.0f)); break;
                        default: break;
                    }
                }
            }
        }
    }

    /* Endless air-time fall probe (PlayState.js L700-L701) */
    if (g->endless_mode && g->players[0].air_time > 0.415f) {
        const GsPlayer *p = &g->players[0];
        float bx = p->x, by = p->y, bw = 44.0f, bh = 44.0f;
        if (p->vx >= 0.0f) bw += 0.65f * p->vx;
        else { bx += 0.65f * p->vx; bw += 0.65f * -p->vx; }
        if (p->vy >= 0.0f) bh += 0.65f * p->vy;
        else { by += 0.65f * p->vy; bh += 0.65f * -p->vy; }
        if (g->level_speed < 500.0f) { bw *= 2.25f; bh *= 2.25f; }
        if (bw > 0.65f * GS_VIEW_W) bw = 0.65f * GS_VIEW_W;
        if (bh > 0.65f * GS_VIEW_H) bh = 0.65f * GS_VIEW_H;

        bool hit_any = false;
        for (int i = 0; i < GS_MAX_ACTIVE_TILES; i++) {
            const GsTile *t = &g->tiles[i];
            if (t->exists && flx_aabb_overlap(bx, by, bw, bh, t->x, t->y, t->w, t->h)) {
                hit_any = true;
                break;
            }
        }
        if (hit_any) {
            g->players[0].air_time = 0.415f - 0.14f;
        } else if (!g->stop_camera) {
            g->player_will_die = g->just_stopped_camera = g->stop_camera = true;
        }
    }

    /* Overlap areas (+ up to 2 extra passes for chained round tracks) (L702-L707) */
    for (uint8_t pi = 0; pi < g->num_players; pi++) {
        GsPlayer *p = &g->players[pi];
        if (!p->exists) continue;
        for (int i = 0; i < GS_MAX_ACTIVE_OAS; i++) {
            GsOverlapArea *oa = &g->oas[i];
            if (!oa->exists) continue;
            if (flx_aabb_overlap(p->x, p->y, GS_PLAYER_HITBOX, GS_PLAYER_HITBOX, oa->x, oa->y, oa->w, oa->h)) {
                gs_level_process_overlap(g, p, oa, elapsed);
            }
        }
    }
    for (int extra = 0; extra < 2 && g->players[0].check_for_round_again; extra++) {
        g->players[0].check_for_round_again = false;
        GsPlayer *p = &g->players[0];
        for (int i = 0; i < GS_MAX_ACTIVE_OAS; i++) {
            GsOverlapArea *oa = &g->oas[i];
            if (!oa->exists) continue;
            if (flx_aabb_overlap(p->x, p->y, GS_PLAYER_HITBOX, GS_PLAYER_HITBOX, oa->x, oa->y, oa->w, oa->h)) {
                gs_level_process_overlap(g, p, oa, elapsed);
            }
        }
    }
    g->players[0].check_for_round_again = false;
    g->players[0].just_left_round_tile = false;

    /* Game-over & restart / Multiplayer rankings (PlayState.js L708, L1333-L1619) */
    if (g->player_died) {
        if (g->num_players > 1u) {
            if (!g->multi_showing_rankings) {
                if (fabsf(g->cam.cvx + g->cam.cvy) < 50.0f) {
                    g->multi_showing_rankings = true;
                    g->multi_rank_anim = 0.0f;
                    g->rank_btn_cursor = 1;
                    compute_multi_rankings(g);
                }
            } else {
                g->menu_runner_timer += GS_DT;
                if (g->menu_runner_timer >= 0.06f) {
                    g->menu_runner_timer -= 0.06f;
                    g->menu_runner_frame = (uint8_t)((g->menu_runner_frame + 1u) % 8u);
                }
                if (g->multi_rank_anim < 1.0f) {
                    g->multi_rank_anim += 0.85f * GS_DT;
                    if (g->multi_rank_anim >= 1.0f) {
                        g->multi_rank_anim = 1.0f;
                        if (g->multi_level == 6u && g->char_that_won_multi >= 0) {
                            g->overlay = GS_OVERLAY_WINNER;
                        }
                    }
                } else {
                    if (g->multi_level == 6u) {
                        if (gs_key_down(kp, GS_KEY_LEFT))  g->rank_btn_cursor = 0;
                        if (gs_key_down(kp, GS_KEY_RIGHT)) g->rank_btn_cursor = 1;
                    }
                    if (key_confirm(kp) && !g->cam.fade_active) {
                        g->cam.fade_color = COL_BLACK;
                        g->cam.fade_alpha = 0.0f;
                        g->cam.fade_duration = 0.3f;
                        g->cam.fade_in = false;
                        g->cam.fade_active = true;
                        g->cam.fade_cb = (g->multi_level == 6u && g->rank_btn_cursor == 0) ? 5u : 4u;
                    } else if (gs_key_down(kp, GS_KEY_BACK) && g->multi_level == 6u && !g->cam.fade_active) {
                        g->cam.fade_color = COL_BLACK;
                        g->cam.fade_alpha = 0.0f;
                        g->cam.fade_duration = 0.4f;
                        g->cam.fade_in = false;
                        g->cam.fade_active = true;
                        g->cam.fade_cb = 5u;
                    }
                }
            }
        } else {
            g->restart_time -= elapsed;
            if (g->restart_time < 0.0f) {
                gs_game_write_save(g);
                setup_play_state(g);
                return;
            }
        }
    } else if (!g->first_frame) {
        if (g->num_players == 1u) {
            GsPlayer *p = &g->players[0];
            if (p->x + GS_PLAYER_HITBOX < g->cam.scroll_x || p->x > g->cam.scroll_x + GS_VIEW_W ||
                p->y + GS_PLAYER_HITBOX < g->cam.scroll_y || p->y > g->cam.scroll_y + GS_VIEW_H) {
                g->player_died = true;
                p->exists = false;
                p->alive = false;
            }
        } else {
            for (uint8_t c = 0; c < g->num_players; c++) {
                GsPlayer *p = &g->players[c];
                if (p->alive &&
                    (p->x + GS_PLAYER_HITBOX < g->cam.scroll_x || p->x > g->cam.scroll_x + GS_VIEW_W ||
                     p->y + GS_PLAYER_HITBOX < g->cam.scroll_y || p->y > g->cam.scroll_y + GS_VIEW_H)) {
                    p->exists = false;
                    p->alive = false;
                    if (g->num_players_alive > 0u) g->num_players_alive--;
                    if (g->num_players_alive == 0u) g->player_died = true;
                }
            }
        }
    }

    if (!g->show_press_any_key) {
        g->play_time += GS_DT;
    }

    if (!g->endless_mode && g->num_players == 1u) {
        if (g->first_frame && g->show_press_any_key) {
            g->just_stopped_camera = g->stop_camera = true;
        } else if (!g->show_press_any_key && g->play_time <= 0.06f) {
            g->just_stopped_camera = g->stop_camera = false;
        }
    }

    /* Camera tracking & deceleration (PlayState.js L715-L752) */
    if (g->num_players == 1u && !g->stop_camera && !g->player_died) {
        const GsPlayer *p = &g->players[0];
        g->cam.cvx = 0.0f;
        g->cam.cvy = 0.0f;
        g->cam.dir_x += (elapsed / GS_MAX_ELAPSED) * (p->run_dx - g->cam.dir_x) * 0.075f;
        g->cam.dir_y += (elapsed / GS_MAX_ELAPSED) * (p->run_dy - g->cam.dir_y) * 0.09f;

        bool pushing = gs_player_is_pushing_wall(p);
        if (pushing || p->dont_flip) {
            if (!g->cam.doing_push_comp) {
                g->cam.doing_push_comp = true;
                if (p->run_dy < 0.1f && p->run_dy > -0.1f) {
                    g->cam.push_vx = p->run_dx * g->level_speed;
                    g->cam.push_vy = 0.0f;
                    float dg = (g->level_speed < 400.0f) ? (g->level_speed * g->level_speed * 0.00165f)
                                                         : (0.65936f * g->level_speed);
                    g->cam.push_drag_x = g->cam.push_drag_y = dg;
                } else {
                    g->cam.push_vy = p->run_dy * g->level_speed;
                    g->cam.push_vx = 0.0f;
                    float dg = (g->level_speed < 400.0f) ? (g->level_speed * g->level_speed * 0.0028f)
                                                         : (0.65936f * g->level_speed);
                    g->cam.push_drag_x = g->cam.push_drag_y = dg;
                }
            }
        } else {
            g->cam.doing_push_comp = false;
            if (g->cam.push_x != 0.0f) {
                g->cam.push_vx = -g->cam.push_x;
                if (g->cam.push_x < 0.1f && g->cam.push_x > -0.1f) g->cam.push_x = 0.0f;
            }
            if (g->cam.push_y != 0.0f) {
                g->cam.push_vy = -g->cam.push_y;
                if (g->cam.push_y < 0.1f && g->cam.push_y > -0.1f) g->cam.push_y = 0.0f;
            }
        }

        g->cam.cx = p->cx + g->cam.push_x + g->cam.dir_x * GS_VIEW_W * 0.21f;
        g->cam.cy = p->cy + g->cam.push_y + g->cam.dir_y * GS_VIEW_H * 0.30f;
        g->cam.cvx = (pushing || p->dont_flip) ? g->cam.push_vx : (p->vx + g->cam.push_vx);
        g->cam.cvy = (pushing || p->dont_flip) ? g->cam.push_vy : (p->vy + g->cam.push_vy);
    } else if (g->num_players == 1u || g->player_died) {
        float decay = 0.035f;
        if (g->level_speed > 400.0f) decay += 0.00011f * (g->level_speed - 400.0f);
        GsPlayer *p = &g->players[0];

        if (g->just_stopped_camera) {
            g->cam.cx = p->cx + g->cam.push_x + g->cam.dir_x * GS_VIEW_W * 0.21f;
            g->cam.cy = p->cy + g->cam.push_y + g->cam.dir_y * GS_VIEW_H * 0.30f;
        }
        if (g->num_players > 1u && g->player_died) {
            p->grav_basic_dir = (g->level_direction == GS_DIR_RIGHT || g->level_direction == GS_DIR_LEFT)
                ? GS_DIR_UP : GS_DIR_RIGHT;
        }
        float fac = 1.0f - (elapsed / GS_MAX_ELAPSED) * decay;
        if (fac < 0.0f) fac = 0.0f;
        if (p->grav_basic_dir == GS_DIR_LEFT || p->grav_basic_dir == GS_DIR_RIGHT) {
            g->cam.cvx = 0.0f;
            if (g->just_stopped_camera && !p->dont_flip && elapsed > 0.0f) {
                g->cam.cvy = (p->y - p->last_y) / elapsed;
            }
            g->cam.cvy *= fac;
        } else {
            if (g->just_stopped_camera && !p->dont_flip && elapsed > 0.0f) {
                g->cam.cvx = (p->x - p->last_x) / elapsed;
            }
            g->cam.cvx *= fac;
            g->cam.cvy = 0.0f;
        }
        g->just_stopped_camera = false;
    }

    /* Multiplayer speed progression & M3/M5 direction turns (PlayState.js L753-L806) */
    if (g->num_players > 1u && !g->waiting_for_multi_start && !g->player_died) {
        g->level_speed += g->multi_acc * elapsed;
        switch (g->multi_level) {
            case 1u: g->multi_acc += 0.075f * elapsed; break;
            case 2u: g->multi_acc += 0.055f * elapsed; break;
            case 3u:
                if (g->level_direction != 0u) g->multi_acc += 0.055f * elapsed;
                if (g->cam.cx > 1964.0f && g->cam.cy > -1000.0f && g->level_direction == GS_DIR_RIGHT) {
                    g->cam.cx = 1964.0f;
                    g->level_direction = 0u;
                    g->level_next_direction = GS_DIR_UP;
                    g->change_dir_x = g->cam.cx;
                    g->change_dir_timeout = 3.0f;
                    for (uint8_t c = 0; c < g->num_players; c++)
                        if (g->players[c].exists) g->players[c].distance_ran += g->cam.cx - (g->players[c].x + 44.0f);
                } else if (g->cam.cy < -1710.0f && g->level_direction == GS_DIR_UP) {
                    g->cam.cy = -1710.0f;
                    g->level_direction = 0u;
                    g->level_next_direction = GS_DIR_RIGHT;
                    g->change_dir_y = g->cam.cy;
                    g->change_dir_timeout = 3.0f;
                    for (uint8_t c = 0; c < g->num_players; c++)
                        if (g->players[c].exists) g->players[c].distance_ran += g->players[c].y - g->cam.cy;
                }
                break;
            case 5u:
                if (g->level_direction != 0u) g->multi_acc += 0.065f * elapsed;
                if (g->cam.cx > 1535.0f && g->level_direction == GS_DIR_RIGHT) {
                    g->cam.cx = 1535.0f;
                    g->level_direction = 0u;
                    g->level_next_direction = GS_DIR_LEFT;
                    g->change_dir_x = g->cam.cx;
                    g->change_dir_timeout = 5.0f;
                    for (uint8_t c = 0; c < g->num_players; c++)
                        if (g->players[c].exists) g->players[c].distance_ran += g->cam.cx - (g->players[c].x + 44.0f);
                } else if (g->cam.cx < -6350.0f && g->level_direction == GS_DIR_LEFT) {
                    g->cam.cx = -6350.0f;
                    g->level_direction = 0u;
                    g->level_next_direction = GS_DIR_RIGHT;
                    g->change_dir_x = g->cam.cx;
                    g->change_dir_timeout = 5.0f;
                    for (uint8_t c = 0; c < g->num_players; c++)
                        if (g->players[c].exists) g->players[c].distance_ran += g->players[c].x - g->cam.cx;
                }
                break;
            case 6u: g->multi_acc += 0.095f * elapsed; break;
            default: g->multi_acc += 0.005f * elapsed; break;
        }

        switch (g->level_direction) {
            case 0u:           g->cam.cvx = 0.0f;            g->cam.cvy = 0.0f; break;
            case GS_DIR_LEFT:  g->cam.cvx = -g->level_speed; g->cam.cvy = 0.0f; break;
            case GS_DIR_RIGHT: g->cam.cvx =  g->level_speed; g->cam.cvy = 0.0f; break;
            case GS_DIR_UP:    g->cam.cvx = 0.0f;            g->cam.cvy = -g->level_speed; break;
            case GS_DIR_DOWN:  g->cam.cvx = 0.0f;            g->cam.cvy =  g->level_speed; break;
            default: break;
        }
    }

    /* Update camera scroll, stream tiles, update parallax */
    cam_update_follow(&g->cam);
    gs_level_update_streaming(g, elapsed);
    bg_update_play(g, elapsed);
    g->cam.last_scroll_x = g->cam.scroll_x;
    g->cam.last_scroll_y = g->cam.scroll_y;
    g->gravity_changed = false;

    if (g->second_frame) g->second_frame = false;
    if (g->first_frame)  g->second_frame = true;
    g->first_frame = false;
}

void gs_game_step(GsGame *g, uint64_t keys_mask) {
    g->keys_prev = g->keys_now;
    g->keys_now = keys_mask;
    g->keys_pressed = keys_mask & ~g->keys_prev;

    if (gs_key_down(g->keys_pressed, GS_KEY_HOME) || gs_key_down(g->keys_pressed, GS_KEY_ON_OFF)) {
        gs_game_write_save(g);
        g->running = false;
        return;
    }

    update_camera_fx(g, GS_DT);

    if (g->screen == GS_SCREEN_PLAY) {
        step_play(g);
    } else {
        step_menu(g);
    }
}

/* -------------------------------------------------------------------------
 * Banded Rendering: Parallax, Tiles, Players, HUD, Dialogs & Menus
 * ------------------------------------------------------------------------- */
static void render_parallax(const GsBand *b, const GsGame *g, bool is_menu) {
    /* Sky clear (L4 top peach down to L1 haze gray-blue) */
    gs_gfx_clear(b, COL_SKY_BG);
    if (b->y0 < 80) {
        gs_gfx_fill_rect(b, 0, 0, GS_SCREEN_W, 80, COL_SKY_TOP);
    }
    for (int i = 0; i < 4; i++) {
        float wx = is_menu ? g->bg.x[i] : (g->bg.x[i] - g->cam.scroll_x);
        int sx = (int)floorf(wx * GS_RENDER_SCALE);
        while (sx <= -GS_SCREEN_W) sx += GS_SCREEN_W;
        while (sx > 0)             sx -= GS_SCREEN_W;
        int sy = (int)floorf(g->bg.y[i] * GS_RENDER_SCALE);
        gs_gfx_draw_rle(b, &gs_bg_sprites[i], sx, sy);
        if (sx < 0) {
            gs_gfx_draw_rle(b, &gs_bg_sprites[i], sx + GS_SCREEN_W, sy);
        }
    }
}

static int tile_frame_index(const GsTile *t) {
    static const uint8_t s_inv_seq[4] = { 1, 2, 3, 2 };
    switch (t->img_id) {
        case GS_TIMG_STATIC1:   return GS_TFRAME_STATIC1;
        case GS_TIMG_STATIC7:   return GS_TFRAME_STATIC7;
        case GS_TIMG_STATIC10:  return GS_TFRAME_STATIC10;
        case GS_TIMG_STATIC30:  return GS_TFRAME_STATIC30;
        case GS_TIMG_STATIC31:  return GS_TFRAME_STATIC31;
        case GS_TIMG_STATIC32:  return GS_TFRAME_STATIC32;
        case GS_TIMG_STATIC34:  return GS_TFRAME_STATIC34;
        case GS_TIMG_STATIC35:  return GS_TFRAME_STATIC35;
        case GS_TIMG_STATIC36:  return GS_TFRAME_STATIC36;
        case GS_TIMG_STATIC37:  return GS_TFRAME_STATIC37;
        case GS_TIMG_LIGHTBEAM: return GS_TFRAME_LIGHTBEAM;
        case GS_TIMG_STATIC2:   return GS_TFRAME_STATIC2 + (t->anim_off ? 0 : (int)t->anim_frame);
        case GS_TIMG_STATIC22:  return GS_TFRAME_STATIC22 + (t->anim_off ? 0 : (int)s_inv_seq[t->anim_frame & 3u]);
        case GS_TIMG_ORB:       return GS_TFRAME_ORB + (int)(t->anim_frame % 22u);
        default:                return -1;
    }
}

static void draw_key_label_in_box(const GsBand *b, int x, int y, int w, int h, const char *lbl, uint16_t color) {
    if (!lbl || !lbl[0]) return;
    if (lbl[1] == '\0') {
        int ty = y + (h - 14) / 2 - 1;
        gs_gfx_draw_text(b, &gs_font_large, lbl, x, ty, w, GS_ALIGN_CENTER, color, false, 0);
    } else {
        int ty = y + (h - 8) / 2 - 1;
        gs_gfx_draw_text(b, &gs_font_tiny, lbl, x, ty, w, GS_ALIGN_CENTER, color, false, 0);
    }
}

static void render_key_badge(const GsBand *b, int x, int y, const char *lbl, uint8_t a32, bool is_cpu) {
    if (a32 == 0u) return;
    gs_gfx_draw_alpha_rle(b, &gs_ui_key_small, x, y, a32);
    if (a32 >= 12u) {
        uint16_t txt = is_cpu ? COL_BLACK : COL_BLUE_KEY;
        draw_key_label_in_box(b, x, y, (int)gs_ui_key_small.w, (int)gs_ui_key_small.h, lbl, txt);
    }
}

static void draw_focus_box(const GsBand *b, int x, int y, int w, int h) {
    uint16_t outer = GS_RGB565(34, 130, 216);
    uint16_t inner = COL_WHITE;
    gs_gfx_draw_rect_outline(b, x, y, w, h, outer);
    gs_gfx_draw_rect_outline(b, x + 1, y + 1, w - 2, h - 2, inner);
}

static void draw_lone_button(const GsBand *b, int x, int y, const char *label, bool selected) {
    gs_gfx_draw_alpha_rle(b, &gs_ui_lone_btn[selected ? 1 : 0], x, y, 32u);
    /* lone_button blue interior spans x+22..x+122 (width 100) */
    gs_gfx_draw_text(b, &gs_font_medium, label, x + 22, y + 11, 100, GS_ALIGN_CENTER, COL_WHITE, false, 0);
}

static void render_play_band(const GsBand *b, const GsGame *g) {
    render_parallax(b, g, false);

    float scx = g->cam.scroll_x;
    float scy = g->cam.scroll_y;

    /* 1. Draw tiles (decor & checkpoints first, then solid & curved tracks) */
    if (!g->multi_showing_rankings) {
        for (int pass = 0; pass < 2; pass++) {
            for (int i = 0; i < GS_MAX_ACTIVE_TILES; i++) {
                const GsTile *t = &g->tiles[i];
                if (!t->exists || !t->visible || t->alpha <= 0.01f) continue;
                bool is_bg_pass = (!t->solid && t->health != 1500u);
                if ((pass == 0) != is_bg_pass) continue;

                int sx = (int)floorf((t->x - scx) * GS_RENDER_SCALE);
                int sy = (int)floorf((t->y - scy) * GS_RENDER_SCALE);
                int sw = (int)(t->w * GS_RENDER_SCALE);
                int sh = (int)(t->h * GS_RENDER_SCALE);
                if (sx >= GS_SCREEN_W || sx + sw <= 0 || sy >= b->y1 || sy + sh <= b->y0) continue;

                if (t->img_id >= GS_TIMG_STATIC15 && t->img_id <= GS_TIMG_STATIC18) {
                    int r_idx = (int)(t->img_id - GS_TIMG_STATIC15);
                    gs_gfx_draw_rle_rot(b, &gs_round_sprites[r_idx], sx, sy, t->angle);
                } else {
                    int fi = tile_frame_index(t);
                    if (fi >= 0) {
                        uint8_t a32 = (uint8_t)(t->alpha * 32.0f + 0.5f);
                        gs_gfx_draw_tile_18(b, fi, sx, sy, t->angle, a32);
                    }
                }
            }
        }
    }

    /* 2. Draw players & floating KeyIcons */
    for (uint8_t pi = 0; pi < g->num_players; pi++) {
        const GsPlayer *p = &g->players[pi];
        if (!p->exists || p->alpha <= 0.01f) continue;
        /* Graphic is 64x64 with hitbox offset (10,10) -> sprite top-left is (x-10, y-10) */
        int px = (int)floorf((p->x - 10.0f - scx) * GS_RENDER_SCALE);
        int py = (int)floorf((p->y - 10.0f - scy) * GS_RENDER_SCALE);
        uint8_t a32 = (uint8_t)(p->alpha * 32.0f + 0.5f);
        gs_gfx_draw_player(b, p->char_id, gs_player_current_frame(p), px, py, p->angle, p->flip_y, a32);

        if (g->num_players > 1u && !p->is_cpu && p->key_icon_visible && p->key_icon_alpha > 0.02f) {
            int kx = (int)floorf((p->key_icon_x - scx) * GS_RENDER_SCALE);
            int ky = (int)floorf((p->key_icon_y - scy) * GS_RENDER_SCALE);
            uint8_t ka = (uint8_t)(p->key_icon_alpha * 32.0f + 0.5f);
            render_key_badge(b, kx, ky, gs_key_label(p->multi_key), ka, false);
        }
    }

    /* 3. HUD: Endless score, Story CP/Timer, Tap hint, Press-Any-Key, Multi Countdown */
    if (g->endless_mode) {
        char buf[48], num[16];
        gs_fmt_int(num, (int)g->endless_score);
        gs_fmt_fill(buf, sizeof buf, T("Score: %s"), num, NULL);
        gs_gfx_draw_text(b, &gs_font_small, buf, 224, 210, 92, GS_ALIGN_RIGHT, COL_WHITE, true, COL_DARK);
        gs_fmt_int(num, (int)g->save.endless_max_score);
        gs_fmt_fill(buf, sizeof buf, T("Best: %s"), num, NULL);
        gs_gfx_draw_text(b, &gs_font_small, buf, 224, 223, 92, GS_ALIGN_RIGHT, COL_WHITE, true, COL_DARK);
    } else if (g->num_players == 1u) {
        /* Subtle top-left Level & CP badge */
        char hdr[40], n1[8], n2[8];
        gs_fmt_int(n1, g->save.level);
        gs_fmt_int(n2, g->save.last_checkpoint + 1);
        gs_fmt_fill(hdr, sizeof hdr, T("L%s CP %s/10"), n1, n2);
        gs_gfx_fill_rect_alpha(b, 4, 4, 68, 14, COL_BLACK, 14);
        gs_gfx_draw_text(b, &gs_font_small, hdr, 8, 5, 62, GS_ALIGN_LEFT, COL_WHITE, false, 0);

        if (g->show_tap_hint && g->tap_hint_visible) {
            gs_gfx_draw_text(b, &gs_font_medium, T("Press any key to flip"),
                             10, 108, 300, GS_ALIGN_CENTER, COL_WHITE, true, COL_DARK);
        }
    } else if (!g->multi_showing_rankings) {
        if (g->waiting_for_multi_start && g->multi_countdown > 3.5f && g->tap_hint_visible) {
            const char *msg = (g->multi_level == 6u) ? T("FINAL ROUND\nPress OK to start")
                                                     : T("Press OK to start");
            gs_gfx_draw_text(b, &gs_font_medium, msg, 10, 32, 300, GS_ALIGN_CENTER, COL_DARK, true, COL_WHITE);
        } else if (g->multi_countdown <= 3.0f) {
            if (g->multi_countdown > 2.0f) {
                gs_gfx_draw_rle(b, &gs_ui_count[0], 114, 44);
            } else if (g->multi_countdown > 1.0f) {
                gs_gfx_draw_rle(b, &gs_ui_count[1], 114, 44);
            } else if (g->multi_countdown > 0.0f) {
                gs_gfx_draw_rle(b, &gs_ui_count[2], 114, 44);
            } else if (g->multi_go_alpha > 0.05f) {
                gs_gfx_draw_rle(b, &gs_ui_count[3], 85, 44);
            }
        }
    }

    /* Press-any-key checkpoint resume overlay */
    if (g->show_press_any_key) {
        gs_gfx_fill_rect_alpha(b, 0, 0, GS_SCREEN_W, GS_SCREEN_H, COL_BLACK, 10);
        gs_gfx_fill_rect_alpha(b, 0, 92, GS_SCREEN_W, 38, COL_BLACK, 24);
        if (g->press_any_key_blink) {
            gs_gfx_draw_text(b, &gs_font_medium, T("Press any key to continue"),
                             0, 103, GS_SCREEN_W, GS_ALIGN_CENTER, COL_WHITE, true, COL_DARK);
        }
    }

    /* 4. Story Ending Dialog Plate & Portrait (authentic dialog_plate_left/right) */
    if (g->dialog.active && g->dialog.plate_alpha > 0.02f) {
        int py = (int)(g->dialog.plate_y * GS_RENDER_SCALE);
        uint8_t pa = (uint8_t)(g->dialog.plate_alpha * 32.0f + 0.5f);
        if (pa > 32u) pa = 32u;
        const GsAlphaRleSprite *dplate = g->dialog.is_left ? &gs_ui_dialog_left : &gs_ui_dialog_right;
        gs_gfx_draw_alpha_rle(b, dplate, 0, py, pa);

        int port_idx = g->dialog.is_left ? (int)g->save.current_char : 8;
        const GsRleSprite *port = &gs_portraits[port_idx];
        int px = (int)(g->dialog.char_x * GS_RENDER_SCALE);
        int port_y = GS_SCREEN_H - (int)port->h;
        if (g->dialog.char_alpha > 0.1f) {
            gs_gfx_draw_rle(b, port, px, port_y);
        }
        if (g->dialog.text_visible && g->dialog.text_alpha > 0.1f) {
            /* Past the portrait on the left, inside the right plate's slant */
            int tx = g->dialog.is_left ? 92 : 82;
            int tw = g->dialog.is_left ? 150 : 166;
            gs_gfx_draw_text(b, &gs_font_small, g->dialog.text, tx, py + 14, tw, GS_ALIGN_LEFT,
                             COL_WHITE, false, 0);
        }
    }

    /* 5. Multiplayer Rankings Screen (authentic title_backdrop + multi_end plates & bars) */
    if (g->multi_showing_rankings) {
        gs_gfx_fill_rect_alpha(b, 0, 0, GS_SCREEN_W, GS_SCREEN_H, COL_BLACK, 8);
        gs_gfx_draw_alpha_rle(b, &gs_ui_title_backdrop, 0, 0, 32u);
        gs_gfx_draw_text(b, &gs_font_medium, T("Rankings"), 12, 8, 170, GS_ALIGN_LEFT, COL_WHITE, false, 0);
        char rbuf[40], rn[8];
        gs_fmt_int(rn, g->multi_level);
        gs_fmt_fill(rbuf, sizeof rbuf, g->multi_level == 6u ? T("Final Round") : T("Round %s of 6"), rn, NULL);
        gs_gfx_draw_text(b, &gs_font_medium, rbuf, 198, 8, 118, GS_ALIGN_CENTER, COL_BLACK, false, 0);

        int n = (int)g->num_players;
        int row_h = (n <= 4) ? 34 : (n <= 6 ? 25 : 19);
        int panel_h = n * row_h + 8;
        int start_y = 38 + (152 - panel_h) / 2;
        if (start_y < 38) start_y = 38;
        float fin = s_multi_finish_dist[g->multi_level - 1u];

        /* Left total-points panel & Right distance-bars panel (translucent white, black outline) */
        gs_gfx_fill_rect_alpha(b, 4, start_y, 108, panel_h, COL_WHITE, 16);
        gs_gfx_draw_rect_outline(b, 4, start_y, 108, panel_h, COL_BLACK);
        gs_gfx_fill_rect_alpha(b, 116, start_y, 200, panel_h, COL_WHITE, 16);
        gs_gfx_draw_rect_outline(b, 116, start_y, 200, panel_h, COL_BLACK);

        for (int i = 0; i < n; i++) {
            uint8_t pi = g->final_order[i];
            const GsPlayer *p = &g->players[pi];
            int ry = start_y + 4 + i * row_h;

            /* Left panel: slanted player_back nameplate, rank #, points, rank delta arrow, runner */
            gs_gfx_draw_alpha_rle(b, &gs_ui_rank_player_back, 14, ry + 1, 32u);
            char rk[8];
            gs_fmt_int(rk, i + 1);
            gs_gfx_draw_text(b, &gs_font_small, rk, 7, ry + 3, 14, GS_ALIGN_LEFT, COL_BLACK, false, 0);

            char pts[20];
            gs_fmt_float2(pts, g->multi_total_scores[pi]);
            strcat(pts, "p");
            gs_gfx_draw_text(b, &gs_font_small, pts, 23, ry + 3, 46, GS_ALIGN_LEFT, COL_BLUE_DARK, false, 0);

            if (g->multi_prev_ranks[pi] >= 0 && g->multi_rank_anim >= 1.0f) {
                if (g->multi_prev_ranks[pi] > i) {
                    gs_gfx_draw_alpha_rle(b, &gs_ui_rank_up_arrow, 66, ry + 3, 32u);
                } else if (g->multi_prev_ranks[pi] < i) {
                    gs_gfx_draw_alpha_rle(b, &gs_ui_rank_down_arrow, 66, ry + 4, 32u);
                }
            }
            gs_gfx_draw_player(b, pi, (uint8_t)(g->menu_runner_frame & 7u), 79, ry - 8, 0.0f, false, 32);

            /* Right panel: authentic bar_left + crisp keycap + progress bar + blue_square + bar_right */
            const char *klbl = p->is_cpu ? "CPU" : gs_key_label(p->multi_key);
            int bar_y = ry;
            gs_gfx_draw_alpha_rle(b, &gs_ui_rank_bar_left, 118, bar_y, 32u);
            /* Crisp keycap badge over bar_left square so 4-char labels like SHFT never clip */
            render_key_badge(b, 143, bar_y, klbl, 32u, p->is_cpu);

            int track_x = 171, track_w = 84;
            /* Light-blue track channel + black top/bottom rail matching bar_middle.png */
            gs_gfx_fill_rect(b, track_x, bar_y + 3, track_w, 12, GS_RGB565(138, 192, 238));
            gs_gfx_fill_rect(b, track_x, bar_y + 3, track_w, 1, COL_BLACK);
            gs_gfx_fill_rect(b, track_x, bar_y + 14, track_w, 1, COL_BLACK);
            gs_gfx_draw_alpha_rle(b, &gs_ui_rank_bar_right, track_x + track_w, bar_y + 1, 32u);

            float frac = (fin > 0.0f) ? (p->distance_ran / fin) : 0.0f;
            if (frac > 1.0f) frac = 1.0f;
            int fill_w = (int)(frac * g->multi_rank_anim * (float)(track_w - 8));
            if (fill_w > 0) {
                gs_gfx_fill_rect(b, track_x, bar_y + 4, fill_w, 10, GS_RGB565(34, 134, 224));
            }
            gs_gfx_draw_alpha_rle(b, &gs_ui_rank_blue_sq, track_x + fill_w - 2, bar_y + 1, 32u);

            /* Round points + distance bonus */
            char rpts[20], f2[12];
            gs_fmt_int(rpts, p->multi_rank_score);
            strcat(rpts, "+");
            gs_fmt_float2(f2, p->multi_distance_score * g->multi_rank_anim);
            strcat(rpts, f2);
            gs_gfx_draw_text(b, &gs_font_tiny, rpts, 268, ry + 4, 46, GS_ALIGN_RIGHT, COL_BLACK, false, 0);
        }

        if (g->multi_rank_anim >= 1.0f && g->overlay == GS_OVERLAY_NONE) {
            if (g->multi_level == 6u) {
                bool bsel = (g->rank_btn_cursor == 0);
                bool psel = (g->rank_btn_cursor != 0);
                gs_gfx_draw_alpha_rle(b, &gs_ui_left_btn[bsel ? 1 : 0], -58, 195, 32u);
                gs_gfx_draw_text(b, &gs_font_medium, T("Back"), 0, 205, 60, GS_ALIGN_RIGHT, COL_WHITE, false, 0);
                gs_gfx_draw_alpha_rle(b, &gs_ui_right_btn[psel ? 1 : 0], 200, 195, 32u);
                gs_gfx_draw_text(b, &gs_font_medium, T("Play Again"), 226, 205, 90, GS_ALIGN_LEFT, COL_WHITE, false, 0);
            } else {
                gs_gfx_draw_alpha_rle(b, &gs_ui_right_btn[1], 222, 195, 32u);
                gs_gfx_draw_text(b, &gs_font_medium, T("Next"), 254, 205, 62, GS_ALIGN_LEFT, COL_WHITE, false, 0);
            }
        }
    }

    /* 6. Modals (authentic generic_plate + lone_button: Pause, Orb Unlocked, Winner) */
    if (g->overlay == GS_OVERLAY_PAUSE) {
        gs_gfx_fill_rect_alpha(b, 0, 0, GS_SCREEN_W, GS_SCREEN_H, COL_BLACK, 14);
        gs_gfx_draw_alpha_rle(b, &gs_ui_generic_plate, 0, 42, 32u);
        gs_gfx_draw_text(b, &gs_font_medium, T("Game Paused"), 12, 48, 185, GS_ALIGN_LEFT, COL_WHITE, false, 0);
        draw_lone_button(b, 12, 110, T("Main Menu"), g->modal_cursor == 0);
        draw_lone_button(b, 148, 110, T("Continue"), g->modal_cursor == 1);
    } else if (g->overlay == GS_OVERLAY_QUIT) {
        gs_gfx_fill_rect_alpha(b, 0, 0, GS_SCREEN_W, GS_SCREEN_H, COL_BLACK, 14);
        gs_gfx_draw_alpha_rle(b, &gs_ui_generic_plate, 0, 42, 32u);
        gs_gfx_draw_text(b, &gs_font_medium, T("Quit to menu?"), 12, 48, 185, GS_ALIGN_LEFT, COL_WHITE, false, 0);
        draw_lone_button(b, 12, 110, T("Yes"), g->modal_cursor == 0);
        draw_lone_button(b, 148, 110, T("No"), g->modal_cursor == 1);
    } else if (g->overlay == GS_OVERLAY_ORB) {
        gs_gfx_fill_rect_alpha(b, 0, 0, GS_SCREEN_W, GS_SCREEN_H, COL_BLACK, 14);
        gs_gfx_draw_alpha_rle(b, &gs_ui_generic_plate, 0, 42, 32u);
        gs_gfx_draw_text(b, &gs_font_medium, T("Secret Orb Found"), 12, 48, 190, GS_ALIGN_LEFT, COL_WHITE, false, 0);
        const char *desc = (g->save.unlocked_chars_mask == 0xFFu)
            ? T("Last character unlocked! All orbs found!")
            : T("New character unlocked!");
        gs_gfx_draw_text(b, &gs_font_small, desc, 8, 76, 256, GS_ALIGN_CENTER, COL_WHITE, false, 0);
        if (g->char_just_unlocked >= 1 && g->char_just_unlocked <= 7) {
            gs_gfx_draw_player(b, (uint8_t)g->char_just_unlocked, g->menu_runner_frame, 122, 92, 0.0f, false, 32);
        }
        draw_lone_button(b, 68, 128, T("Continue"), true);
    } else if (g->overlay == GS_OVERLAY_WINNER) {
        gs_gfx_fill_rect_alpha(b, 0, 0, GS_SCREEN_W, GS_SCREEN_H, COL_BLACK, 16);
        gs_gfx_draw_alpha_rle(b, &gs_ui_generic_plate, 0, 42, 32u);
        bool is_tie = (g->multi_num_winners >= 2u);
        gs_gfx_draw_text(b, &gs_font_medium, is_tie ? T("Tie!") : T("Winner"), 12, 48, 185, GS_ALIGN_LEFT,
                         COL_WHITE, false, 0);
        if (is_tie) {
            gs_gfx_draw_text(b, &gs_font_medium, T("Players are tied\nfor first place!"),
                             12, 82, 246, GS_ALIGN_CENTER, COL_WHITE, false, 0);
        } else if (g->char_that_won_multi >= 0) {
            uint8_t w = (uint8_t)g->char_that_won_multi;
            bool cpu = ((g->save.multi_humans_mask & (uint8_t)(1u << w)) == 0u);
            render_key_badge(b, 38, 74, cpu ? "CPU" : gs_key_label(g->save.multi_keys[w]), 32, cpu);
            gs_gfx_draw_text(b, &gs_font_small, T("has won the tournament!"), 68, 77, 195, GS_ALIGN_LEFT,
                             COL_WHITE, false, 0);
            gs_gfx_draw_player(b, w, g->menu_runner_frame, 122, 94, 0.0f, false, 32);
        }
        draw_lone_button(b, 68, 128, T("Continue"), true);
    }
}

static void render_menu_band(const GsBand *b, const GsGame *g) {
    render_parallax(b, g, true);

    if (g->screen == GS_SCREEN_MENU || g->screen == GS_SCREEN_CONTINUE_MODAL) {
        /* Rotating curved track wheel on bottom-left (MenuState.js floor.png) */
        gs_gfx_draw_menu_wheel(b, g->menu_wheel_angle, 102, 272, 122, 100);

        /* Unlocked characters standing on the wheel */
        uint8_t chars[GS_NUM_CHARS];
        uint8_t nchars = list_unlocked_chars(g, chars);
        int sel_idx = 0;
        for (uint8_t i = 0; i < nchars; i++) {
            if (chars[i] == g->save.current_char) sel_idx = i;
        }
        if (nchars > 1u && g->screen == GS_SCREEN_MENU) {
            /* Authentic char_glow + left_arrow / right_arrow (MenuState.js L198) */
            gs_gfx_draw_alpha_rle(b, &gs_ui_char_glow, 86, 118, 32u);
            if (sel_idx > 0) {
                gs_gfx_draw_alpha_rle(b, &gs_ui_left_arrow, 68, 122, 32u);
            }
            if (sel_idx + 1 < (int)nchars) {
                gs_gfx_draw_alpha_rle(b, &gs_ui_right_arrow, 124, 122, 32u);
            }
        }
        for (uint8_t i = 0; i < nchars; i++) {
            float deg = (float)((int)i - sel_idx) * 21.0f + g->menu_char_angle_off;
            if (fabsf(deg) > 48.0f) continue;
            float rad = (deg - 90.0f) * GS_DEG2RAD;
            int px = (int)(102.0f + cosf(rad) * 134.0f) - 16;
            int py = (int)(272.0f + sinf(rad) * 134.0f) - 16;
            gs_gfx_draw_player(b, chars[i], g->menu_runner_frame, px, py, deg, false, 32);
        }

        /* Title logo banner */
        gs_gfx_draw_rle(b, &gs_ui_title, 0, 10);

        /* Authentic G-Switch 2 slanted right_button & left_button sprites */
        static const char *s_btns[3] = { T("Play"), T("Endless"), T("Multiplayer") };
        static const int   s_bx[3]   = { 216, 203, 189 };
        static const int   s_by[3]   = {  83, 122, 161 };
        for (int i = 0; i < 3; i++) {
            bool sel = (g->screen == GS_SCREEN_MENU && g->menu_cursor == i);
            gs_gfx_draw_alpha_rle(b, &gs_ui_right_btn[sel ? 1 : 0], s_bx[i], s_by[i], 32u);
            gs_gfx_draw_text(b, &gs_font_medium, s_btns[i], s_bx[i] + 30, s_by[i] + 10, 110,
                             GS_ALIGN_LEFT, COL_WHITE, false, 0);
        }

        /* Credits bottom-left button */
        bool csel = (g->screen == GS_SCREEN_MENU && g->menu_cursor == 3);
        gs_gfx_draw_alpha_rle(b, &gs_ui_left_btn[csel ? 1 : 0], -48, 182, 32u);
        gs_gfx_draw_text(b, &gs_font_medium, T("Credits"), 4, 192, 68, GS_ALIGN_RIGHT, COL_WHITE, false, 0);

        /* Small port credit at bottom of main menu (no controls tooltip bar) */
        gs_gfx_draw_text(b, &gs_font_tiny, T("Made as part of NumPlay"),
                         0, 228, GS_SCREEN_W, GS_ALIGN_CENTER, COL_WHITE, true, COL_DARK);

        /* Continue Previous Game Modal (authentic generic_plate + lone_button) */
        if (g->screen == GS_SCREEN_CONTINUE_MODAL) {
            gs_gfx_fill_rect_alpha(b, 0, 0, GS_SCREEN_W, GS_SCREEN_H, COL_BLACK, 18);
            gs_gfx_draw_alpha_rle(b, &gs_ui_generic_plate, 0, 42, 32u);
            gs_gfx_draw_text(b, &gs_font_medium, T("Continue?"), 12, 48, 185, GS_ALIGN_LEFT, COL_WHITE, false, 0);
            gs_gfx_draw_text(b, &gs_font_medium, T("Continue Previous Game?"), 10, 86, 250,
                             GS_ALIGN_CENTER, COL_WHITE, false, 0);

            const char *left_lbl = g->menu_ask_start_over ? T("Start Over") : T("Select Level");
            draw_lone_button(b, 12, 118, left_lbl, g->modal_cursor == 0);
            draw_lone_button(b, 148, 118, T("Yes"), g->modal_cursor == 1);
        }
    } else if (g->screen == GS_SCREEN_LEVEL_SELECT) {
        gs_gfx_draw_alpha_rle(b, &gs_ui_title_backdrop, 0, 0, 32u);
        gs_gfx_draw_text(b, &gs_font_medium, T("Select Level"), 12, 8, 185, GS_ALIGN_LEFT, COL_WHITE, false, 0);

        for (int i = 0; i < 3; i++) {
            int cx = 28 + i * 96;
            int cy = 48;
            bool unlocked = (g->save.highest_checkpoint >= (uint8_t)(10 * i));
            bool sel = (g->level_select_cursor == i);
            const GsAlphaRleSprite *card = unlocked ? &gs_ui_level_card[sel ? 1 : 0] : &gs_ui_level_inactive;
            gs_gfx_draw_alpha_rle(b, card, cx, cy, 32u);
            if (sel) {
                /* Subtle bright top cursor bar over selected level card */
                gs_gfx_fill_rect(b, cx + 6, cy - 3, 60, 2, COL_WHITE);
            }

            char title[32], ln[4];
            gs_fmt_int(ln, i + 1);
            gs_fmt_fill(title, sizeof title, T("Level %s"), ln, NULL);
            gs_gfx_draw_text(b, &gs_font_small, title, cx + 2, cy + 8, 66, GS_ALIGN_CENTER, COL_BLACK, false, 0);

            gs_gfx_draw_text(b, &gs_font_tiny, T("Best time"), cx + 8, cy + 38, 64, GS_ALIGN_CENTER, COL_WHITE, false, 0);
            char tbuf[16];
            gs_fmt_time(tbuf, unlocked ? g->save.best_times[i] : 0.0f);
            gs_gfx_draw_text(b, &gs_font_small, tbuf, cx + 8, cy + 51, 64, GS_ALIGN_CENTER, COL_WHITE, false, 0);

            int orbs = 0;
            if ((g->save.unlocked_chars_mask & (uint8_t)(1u << (1 + i * 2))) != 0u) orbs++;
            if ((g->save.unlocked_chars_mask & (uint8_t)(1u << (2 + i * 2))) != 0u) orbs++;
            gs_gfx_draw_rle(b, &gs_ui_lone_orb, cx + 17, cy + 88);
            char obuf[8];
            obuf[0] = ':'; obuf[1] = ' '; obuf[2] = (char)('0' + orbs); obuf[3] = '/'; obuf[4] = '2'; obuf[5] = '\0';
            gs_gfx_draw_text(b, &gs_font_small, obuf, cx + 33, cy + 89, 36, GS_ALIGN_LEFT, COL_WHITE, false, 0);
        }

        /* Authentic bottom-left Back button */
        bool bsel = (g->level_select_cursor == 3);
        gs_gfx_draw_alpha_rle(b, &gs_ui_left_btn[bsel ? 1 : 0], -58, 195, 32u);
        gs_gfx_draw_text(b, &gs_font_medium, T("Back"), 0, 205, 60, GS_ALIGN_RIGHT, COL_WHITE, false, 0);
    } else if (g->screen == GS_SCREEN_MULTI_SETUP || g->screen == GS_SCREEN_CHOOSE_KEY) {
        gs_gfx_draw_alpha_rle(b, &gs_ui_title_backdrop, 0, 0, 32u);
        gs_gfx_draw_text(b, &gs_font_medium, T("Select Players"), 12, 8, 185, GS_ALIGN_LEFT, COL_WHITE, false, 0);

        /* Row 0: Authentic multi_numbers_backdrop + 2..8 rounded buttons */
        bool r0 = (g->screen == GS_SCREEN_MULTI_SETUP && g->multi_row == 0);
        gs_gfx_draw_alpha_rle(b, &gs_ui_multi_num_bg, 12, 37, 32u);
        gs_gfx_draw_text(b, &gs_font_tiny, T("Number of players:"), 26, 39, 130, GS_ALIGN_LEFT, COL_BLACK, false, 0);
        for (int n = 2; n <= 8; n++) {
            int bx = 52 + (n - 2) * 38;
            int by = 50;
            bool active = (g->save.num_multi_players == (uint8_t)n);
            gs_gfx_draw_alpha_rle(b, active ? &gs_ui_num_sel_btn : &gs_ui_num_btn, bx, by, 32u);
            if (r0 && active) {
                draw_focus_box(b, bx - 2, by - 2, 28, 28);
            }
            char nb[4];
            gs_fmt_int(nb, n);
            gs_gfx_draw_text(b, &gs_font_large, nb, bx, by + 4, 24, GS_ALIGN_CENTER,
                             active ? COL_WHITE : COL_BLACK, false, 0);
        }

        /* Rows 1 & 2: 8 Authentic player_tab pills with Human/CPU circles & Keybind keycaps */
        bool r1 = (g->screen == GS_SCREEN_MULTI_SETUP && g->multi_row == 1);
        bool r2 = (g->screen == GS_SCREEN_MULTI_SETUP && g->multi_row == 2);
        for (int i = 0; i < 8; i++) {
            int tx = 10 + i * 38;
            int ty = 85;
            bool enabled = (i < (int)g->save.num_multi_players);
            bool is_human = ((g->save.multi_humans_mask & (uint8_t)(1u << i)) != 0u);
            bool foc_hum = (r1 && g->multi_col == i);
            bool foc_key = (r2 && g->multi_col == i);

            gs_gfx_draw_alpha_rle(b, &gs_ui_player_tab, tx, ty, 32u);
            if (enabled) {
                gs_gfx_draw_player(b, (uint8_t)i, g->menu_runner_frame, tx, ty + 2, 0.0f, false, 32);
            }

            /* Row 1: Human / CPU circular button */
            int hx = tx + 3, hy = ty + 38;
            if (!enabled) {
                gs_gfx_draw_alpha_rle(b, &gs_ui_no_human, hx, hy, 32u);
            } else {
                const GsAlphaRleSprite *hb = is_human ? &gs_ui_human_btn[foc_hum ? 1 : 0]
                                                      : &gs_ui_cpu_btn[foc_hum ? 1 : 0];
                gs_gfx_draw_alpha_rle(b, hb, hx, hy, 32u);
                if (foc_hum) {
                    draw_focus_box(b, hx - 2, hy - 2, 29, 29);
                }
            }

            /* Row 2: Keycap button (click OK to rebind!) */
            int kx = tx + 3, ky = ty + 68;
            if (enabled && is_human) {
                gs_gfx_draw_alpha_rle(b, &gs_ui_key_btn[foc_key ? 1 : 0], kx, ky, 32u);
                draw_key_label_in_box(b, kx, ky, 26, 26, gs_key_label(g->save.multi_keys[i]), COL_BLUE_KEY);
            } else {
                gs_gfx_draw_alpha_rle(b, &gs_ui_no_key, kx, ky, 32u);
            }
            if (foc_key) {
                draw_focus_box(b, kx - 2, ky - 2, 30, 30);
            }
        }

        /* Row 3: Authentic play_against_back + checkmark centered between Back and Play */
        bool r3 = (g->screen == GS_SCREEN_MULTI_SETUP && g->multi_row == 3);
        int humans = 0;
        for (int i = 0; i < (int)g->save.num_multi_players; i++)
            if ((g->save.multi_humans_mask & (uint8_t)(1u << i)) != 0u) humans++;
        bool vs_cpu = (humans == 1);
        gs_gfx_draw_alpha_rle(b, &gs_ui_play_against, 95, 202, 32u);
        if (vs_cpu) {
            gs_gfx_draw_alpha_rle(b, &gs_ui_checkmark, 94, 202, 32u);
        }
        gs_gfx_draw_text(b, &gs_font_tiny, T("Play against computer"), 116, 207, 105, GS_ALIGN_LEFT,
                         COL_BLACK, false, 0);
        if (r3) {
            draw_focus_box(b, 93, 200, 132, 24);
        }

        /* Row 4: Authentic Back / Play slanted buttons */
        bool r4 = (g->screen == GS_SCREEN_MULTI_SETUP && g->multi_row == 4);
        bool bsel = (r4 && g->multi_col == 0);
        bool psel = (r4 && g->multi_col != 0);
        gs_gfx_draw_alpha_rle(b, &gs_ui_left_btn[bsel ? 1 : 0], -58, 195, 32u);
        gs_gfx_draw_text(b, &gs_font_medium, T("Back"), 0, 205, 60, GS_ALIGN_RIGHT, COL_WHITE, false, 0);
        gs_gfx_draw_alpha_rle(b, &gs_ui_right_btn[psel ? 1 : 0], 227, 195, 32u);
        gs_gfx_draw_text(b, &gs_font_medium, T("Play"), 258, 205, 58, GS_ALIGN_LEFT, COL_WHITE, false, 0);

        /* Choose New Key Modal (authentic ChooseKeyWindowState) */
        if (g->screen == GS_SCREEN_CHOOSE_KEY) {
            gs_gfx_fill_rect_alpha(b, 0, 0, GS_SCREEN_W, GS_SCREEN_H, COL_BLACK, 18);
            gs_gfx_draw_alpha_rle(b, &gs_ui_generic_plate, 0, 42, 32u);
            gs_gfx_draw_text(b, &gs_font_medium, T("Choose New Key"), 12, 48, 190, GS_ALIGN_LEFT, COL_WHITE, false, 0);

            if (!g->choose_key_conflict) {
                gs_gfx_draw_text(b, &gs_font_medium, T("Press new key..."), 12, 88, 246,
                                 GS_ALIGN_CENTER, COL_WHITE, false, 0);
            } else {
                char msg[120];
                gs_fmt_fill(msg, sizeof msg, T("\"%s\" is already in use.\nPlease choose another key."),
                            gs_key_label(g->choose_key_conflict_key), NULL);
                gs_gfx_draw_text(b, &gs_font_small, msg, 8, 82, 250,
                                 GS_ALIGN_CENTER, COL_WHITE, false, 0);
            }
            /* Show which runner is being rebound on the translucent white right wing */
            gs_gfx_draw_player(b, (uint8_t)g->choose_key_player, g->menu_runner_frame, 276, 94, 0.0f, false, 32);
            draw_lone_button(b, 12, 124, T("Cancel"), true);
        }
    } else if (g->screen == GS_SCREEN_CREDITS) {
        gs_gfx_fill_rect_alpha(b, 0, 0, GS_SCREEN_W, GS_SCREEN_H, COL_BLACK, 18);
        gs_gfx_draw_alpha_rle(b, &gs_ui_generic_plate, 0, 38, 32u);
        gs_gfx_draw_text(b, &gs_font_medium, T("Credits"), 12, 44, 185, GS_ALIGN_LEFT, COL_WHITE, false, 0);

        gs_gfx_draw_text(b, &gs_font_tiny, T("Game Design and Programming"), 12, 68, 210, GS_ALIGN_CENTER,
                         GS_RGB565(216, 236, 255), false, 0);
        gs_gfx_draw_text(b, &gs_font_small, "VASCO FREITAS", 12, 78, 210, GS_ALIGN_CENTER, COL_WHITE, false, 0);

        gs_gfx_draw_text(b, &gs_font_tiny, T("Artwork"), 12, 92, 210, GS_ALIGN_CENTER,
                         GS_RGB565(216, 236, 255), false, 0);
        gs_gfx_draw_text(b, &gs_font_small, "FREDERICO MARTINS", 12, 102, 210, GS_ALIGN_CENTER, COL_WHITE, false, 0);

        gs_gfx_draw_text(b, &gs_font_tiny, T("Sound: POP POPOV   Testing: WESLEY JUE"),
                         10, 118, 216, GS_ALIGN_CENTER, COL_WHITE, false, 0);

        gs_gfx_fill_rect_alpha(b, 20, 134, 196, 1, COL_WHITE, 18);
        gs_gfx_draw_text(b, &gs_font_small, T("Made as part of NumPlay"),
                         8, 141, 216, GS_ALIGN_CENTER, COL_WHITE, true, COL_BLUE_DARK);

        gs_gfx_draw_alpha_rle(b, &gs_ui_serius_logo, 224, 128, 32u);

        gs_gfx_draw_alpha_rle(b, &gs_ui_left_btn[1], -58, 195, 32u);
        gs_gfx_draw_text(b, &gs_font_medium, T("Back"), 0, 205, 60, GS_ALIGN_RIGHT, COL_WHITE, false, 0);
    }
}

void gs_game_render(const GsGame *g) {
    uint8_t flash_a32 = (g->cam.flash_alpha > 0.0f) ? (uint8_t)(g->cam.flash_alpha * 32.0f) : 0u;
    if (flash_a32 > 32u) flash_a32 = 32u;
    uint8_t fade_a32  = (g->cam.fade_alpha > 0.0f) ? (uint8_t)(g->cam.fade_alpha * 32.0f) : 0u;
    if (fade_a32 > 32u) fade_a32 = 32u;

    for (int y0 = 0; y0 < GS_SCREEN_H; y0 += GS_BAND_H) {
        GsBand band;
        gs_gfx_begin_band(&band, y0);

        if (g->screen == GS_SCREEN_PLAY) {
            render_play_band(&band, g);
        } else {
            render_menu_band(&band, g);
        }

        if (flash_a32 > 0u) gs_gfx_apply_tint(&band, g->cam.flash_color, flash_a32);
        if (fade_a32  > 0u) gs_gfx_apply_tint(&band, g->cam.fade_color,  fade_a32);

        gs_gfx_end_band(&band);
    }
}
