/* G-Switch 2: Core Engine Data Structures & Constants */
#ifndef GSWITCH2_TYPES_H
#define GSWITCH2_TYPES_H

#include <stdbool.h>
#include <stdint.h>
#include "gswitch2_platform.h"
#include "assets/gs_levels_data.h"
#include "assets/gs_sprites_data.h"

/* Exact Flixel & G-Switch 2 world/physics constants */
#define GS_FPS                  60.0f
#define GS_DT                   (1.0f / 60.0f)
#define GS_MAX_ELAPSED          0.0333333f
#define GS_TILE_SIZE            36.0f
#define GS_TILE_HALF            18.0f
#define GS_PLAYER_HITBOX        44.0f
#define GS_PLAYER_HALF          22.0f
#define GS_SEPARATE_BIAS        4.0f
#define GS_LEVEL_SPEED_MAX      2380.0f
#define GS_ENDLESS_ACC          7.0f
#define GS_PI                   3.14159265358979323846f
#define GS_DEG2RAD              (GS_PI / 180.0f)
#define GS_RAD2DEG              (180.0f / GS_PI)

/* 0.5x Render scale -> 640x480 world viewport mapped to 320x240 LCD */
#define GS_VIEW_W               640.0f
#define GS_VIEW_H               480.0f
#define GS_RENDER_SCALE         0.5f

/* Banded renderer strip height (240 / 24 = 10 bands -> 15,360 B static buffer) */
#define GS_BAND_H               24

/* Fixed static pool limits (zero malloc) */
#define GS_MAX_PLAYERS          8
#define GS_MAX_ACTIVE_TILES     384
#define GS_MAX_ACTIVE_OAS       160
#define GS_MAX_ENDLESS_TILES    512
#define GS_MAX_SECTIONS         40
#define GS_MAX_LEVEL_TILES      4096

/* Flixel directional collision bitmasks */
#define GS_DIR_NONE             0x0000u
#define GS_DIR_LEFT             0x0001u
#define GS_DIR_RIGHT            0x0010u
#define GS_DIR_WALL             0x0011u
#define GS_DIR_UP               0x0100u
#define GS_DIR_DOWN             0x1000u
#define GS_DIR_ANY              0x1111u

/* Player animation states */
typedef enum {
    GS_ANIM_RUN = 0,
    GS_ANIM_WALL,
    GS_ANIM_PREFALL,
    GS_ANIM_FALL,
    GS_ANIM_LAND,
    GS_ANIM_FLIP,
    GS_ANIM_FLIP_REV
} GsAnimId;

/* High-level game screens / modal overlays */
typedef enum {
    GS_SCREEN_MENU = 0,
    GS_SCREEN_CONTINUE_MODAL,
    GS_SCREEN_LEVEL_SELECT,
    GS_SCREEN_MULTI_SETUP,
    GS_SCREEN_CHOOSE_KEY,
    GS_SCREEN_CREDITS,
    GS_SCREEN_PLAY
} GsScreenState;

typedef enum {
    GS_OVERLAY_NONE = 0,
    GS_OVERLAY_PAUSE,
    GS_OVERLAY_ORB,
    GS_OVERLAY_WINNER,
    GS_OVERLAY_QUIT     /* the pause menu's Main Menu, asked first */
} GsPlayOverlay;

/* Persistent save struct (packed binary with magic + version + FNV-1a checksum) */
#define GS_SAVE_MAGIC   0x32575347u  /* "GSW2" */
#define GS_SAVE_VERSION 1u

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint8_t  level;                     /* 1..3 */
    int8_t   last_checkpoint;           /* -1..9 */
    uint8_t  highest_checkpoint;        /* 0..30 */
    uint8_t  current_char;              /* 0..7 */
    uint8_t  unlocked_chars_mask;       /* bit 0 always 1, bits 1..7 for orbs 1..7 */
    uint8_t  num_multi_players;         /* 2..8 */
    uint8_t  multi_humans_mask;         /* bits 0..7 */
    uint8_t  multi_keys[GS_MAX_PLAYERS];/* NumWorks eadk_key_t codes */
    uint8_t  reserved[3];
    int32_t  endless_max_score;
    float    best_times[3];
    float    current_best_times[3];
    uint32_t checksum;
} GsSaveData;

/* Player entity (exact 1-to-1 fields from Player.js) */
typedef struct {
    bool     exists;
    bool     alive;
    uint8_t  char_id;
    uint8_t  player_num;
    bool     main_player;
    bool     is_cpu;
    uint8_t  multi_key;

    float    x, y;
    float    last_x, last_y;
    float    prev_x, prev_y;
    float    cx, cy;
    float    prev_cx, prev_cy;
    float    vx, vy;
    float    ax, ay;
    float    angle;
    float    alpha;
    bool     flip_y;

    float    run_dx, run_dy;
    uint16_t run_basic_dir;
    float    grav_dx, grav_dy;
    uint16_t grav_basic_dir;

    uint16_t touching;
    uint16_t was_touching;

    GsAnimId anim;
    uint8_t  anim_idx;
    float    anim_timer;
    bool     anim_paused;

    bool     just_tapped;
    bool     just_flipped;
    bool     tapped_last_frame;
    bool     waiting_to_flip_scale;
    float    missed_click_delay;

    bool     on_top;
    float    prev_round_x;
    bool     on_round_tile;
    bool     on_round_tile_before;
    bool     just_left_round_tile;
    bool     check_for_round_again;
    float    added_vel_end_of_round;

    bool     dont_land_next_frame;
    bool     dont_fall_next_frame;
    bool     round_tile_pos_set;
    bool     speed_tile_inc_set;
    bool     dont_attach;
    bool     dont_flip;
    bool     dont_flip_now;
    bool     just_touched_inverter;
    bool     going_to_attach_in_run_dir;
    bool     touching_front;
    bool     running_vertically;
    bool     multi_dont_accelerate;
    uint16_t can_attach_to_player;

    float    air_time;
    float    air_time_max;

    float    prob_cpu_flipping;
    float    cpu_check_flip_time;

    /* KeyIcon floating badge state (Multiplayer) */
    bool     key_icon_init;
    bool     key_icon_visible;
    float    key_icon_x, key_icon_y;
    float    key_icon_vx, key_icon_vy;
    float    key_icon_alpha;

    /* Multiplayer scoring */
    float    distance_ran;
    int16_t  multi_rank_score;
    float    multi_distance_score;
    bool     multi_finished;
    uint8_t  multi_rank_pos;
    uint8_t  multi_final_pos;
} GsPlayer;

/* Pooled active tile sprite (MyTile.js) */
typedef struct {
    bool     exists;
    bool     visible;
    bool     solid;
    uint8_t  img_id;
    uint16_t health;            /* original LevelData.type (1, 2, 3, 4, 1000..1500) */
    uint16_t allow_collisions;
    uint16_t angle;             /* 0, 90, 180, 270 */
    int16_t  oa_index;          /* -1 if none */
    int16_t  ldata_idx;         /* index into level tile list or endless ring */
    uint8_t  ldata_section;
    float    x, y, w, h;
    float    alpha;
    float    time_to_anim;      /* -999 when inactive */
    uint8_t  anim_frame;        /* 0..21 */
    float    anim_timer;
    bool     anim_off;
} GsTile;

/* Pooled overlap trigger area (MyOverlapArea.js) */
typedef struct {
    bool     exists;
    bool     on;
    uint16_t health;            /* 2003..2503 */
    uint16_t angle;             /* inverter angle or CPU target gravity dir */
    int16_t  tile_index;
    float    x, y, w, h;
} GsOverlapArea;

/* Dynamic Endless stream tile stored in bounded RAM ring */
typedef struct {
    bool     used;
    bool     alive;
    uint8_t  spent;             /* 0=normal, 1=spent speedpad (type 4), 2=disabled (-1) */
    int32_t  x;
    int16_t  y;
    uint32_t attr;
} GsEndlessTile;

/* RoundCalculations scratch state (RoundCalculations.js) */
typedef struct {
    float center_radius;
    float center_radius_sq;
    float radius_sq;
    bool  player_on_top;
    bool  opposite_gravity;
    bool  just_hit_middle;
    float prev_angle;
} GsRoundCalc;

/* Camera & push compensation (PlayState.js + FlxCamera) */
typedef struct {
    float scroll_x, scroll_y;
    float scroll_target_x, scroll_target_y;
    float last_scroll_x, last_scroll_y;
    float min_scroll_x, max_scroll_x;
    float min_scroll_y, max_scroll_y;

    /* Proxy camera_ FlxObject */
    float cx, cy;
    float cvx, cvy;
    float dir_x, dir_y;

    /* Deadzone (1P) */
    bool  use_deadzone;
    float dz_x, dz_y, dz_w, dz_h;

    /* cameraPushCompensation FlxObject */
    bool  doing_push_comp;
    float push_x, push_y;
    float push_vx, push_vy;
    float push_drag_x, push_drag_y;

    /* Flash & fade effects */
    uint16_t flash_color;
    float    flash_alpha;
    float    flash_duration;
    uint8_t  flash_cb;          /* 0=none, 1=orb_caught, 2=menu_flash_end */

    uint16_t fade_color;
    float    fade_alpha;
    float    fade_duration;
    bool     fade_in;
    bool     fade_active;
    uint8_t  fade_cb;           /* 0=none, 1=start_play, 2=ending_next, 3=pause_menu, 4=multi_next, 5=multi_opts */
} GsCamera;

/* 4-layer parallax background state */
typedef struct {
    float x[4];
    float y[4];
    float vx[4];
    float vy[4];
} GsParallax;

/* Story ending dialog state */
typedef struct {
    bool     active;
    bool     loaded;
    bool     is_left;
    int      phase;
    int      step;              /* 0..6 */
    float    timer;
    float    last_time;
    float    duration;
    float    plate_y;
    float    plate_vy;
    float    plate_alpha;
    float    char_x;
    float    char_vx;
    float    char_alpha;
    bool     text_visible;
    float    text_alpha;
    const char *text;
} GsDialogState;

/* Complete top-level engine state (single static instance, zero heap) */
typedef struct {
    bool          running;
    uint32_t      rng_state;

    /* Input tracking */
    uint64_t      keys_now;
    uint64_t      keys_prev;
    uint64_t      keys_pressed;

    /* Persistent Reg / Save state */
    GsSaveData    save;
    bool          checkpoints_completed[10];
    bool          endless_mode;
    uint8_t       num_players;          /* 1 or 2..8 */
    uint8_t       multi_level;          /* 1..6 */
    float         multi_total_scores[GS_MAX_PLAYERS];
    int8_t        multi_prev_ranks[GS_MAX_PLAYERS];
    int8_t        char_that_won_multi;
    uint8_t       multi_num_winners;
    int8_t        char_just_unlocked;
    bool          go_straight_to_multi_options;

    /* Screen & Menu UI state */
    GsScreenState screen;
    GsPlayOverlay overlay;
    int           menu_cursor;          /* 0:Play, 1:Endless, 2:Multi, 3:Credits */
    int           modal_cursor;
    int           level_select_cursor;  /* 0..2: levels, 3: Back */
    int           multi_row;            /* 0:count, 1:human/cpu, 2:keybind, 3:vs_cpu, 4:back/play */
    int           multi_col;            /* 0..7 slot or 0:Back/1:Play */
    int           choose_key_player;
    bool          choose_key_was_cpu;
    bool          choose_key_conflict;
    uint8_t       choose_key_conflict_key;
    int           rank_btn_cursor;      /* Round 6 rankings: 0:Back, 1:Play Again */
    float         menu_wheel_angle;
    float         menu_char_angle_off;
    float         menu_runner_timer;
    uint8_t       menu_runner_frame;
    bool          menu_ask_start_over;

    /* Active PlayState fields */
    uint8_t       active_level_idx;     /* 0..71 */
    float         play_time;
    float         time_scale;
    float         level_speed;
    uint16_t      level_direction;
    uint16_t      level_prev_direction;
    uint16_t      level_next_direction;
    float         change_dir_x, change_dir_y;
    float         change_dir_timeout;
    float         multi_acc;
    bool          waiting_for_multi_start;
    float         multi_countdown;      /* 4 = idle, <=3 counting 3..2..1..GO */
    float         multi_go_alpha;
    float         multi_extra_dist_pool;
    bool          multi_showing_rankings;
    float         multi_rank_anim;      /* 0..1 progress bar animation */
    uint8_t       final_order[GS_MAX_PLAYERS];
    bool          block_jump;
    bool          stop_player_movement;
    bool          show_press_any_key;
    float         press_any_key_timer;
    bool          press_any_key_blink;
    bool          show_tap_hint;
    float         tap_hint_timer;
    bool          tap_hint_visible;
    bool          first_frame;
    bool          second_frame;
    bool          player_died;
    bool          player_will_die;
    bool          stop_camera;
    bool          just_stopped_camera;
    bool          gravity_changed;
    bool          first_player_collide_iter;
    float         restart_time;
    float         orb_slow_down;
    float         orb_speed_up;
    bool          already_showed_endless_orb;
    float         endless_score;
    uint8_t       num_players_alive;
    float         processing_ending;
    float         change_zone_time;

    GsCamera      cam;
    GsParallax    bg;
    GsRoundCalc   round_calc;
    GsDialogState dialog;
    GsPlayer      players[GS_MAX_PLAYERS];

    /* Level streaming state */
    float         ldata_min_x;
    float         ldata_max_x;
    uint16_t      ldata_min_idx[GS_MAX_SECTIONS];
    uint8_t       active_y_secs[GS_MAX_SECTIONS];
    uint8_t       active_y_count;
    uint8_t       prev_y_secs[GS_MAX_SECTIONS];
    uint8_t       prev_y_count;
    uint8_t       tile_state[GS_MAX_LEVEL_TILES]; /* bit0: alive, bit1: spent(type 4), bit2: disabled(-1) */

    GsTile        tiles[GS_MAX_ACTIVE_TILES];
    uint16_t      tiles_min_idx;
    GsOverlapArea oas[GS_MAX_ACTIVE_OAS];
    uint16_t      oas_min_idx;

    GsEndlessTile endless_tiles[GS_MAX_ENDLESS_TILES];
} GsGame;

/* Deterministic PRNG helpers */
static inline uint32_t gs_rand_u32(GsGame *g) {
    uint32_t x = g->rng_state;
    if (x == 0u) x = 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g->rng_state = x;
    return x;
}

static inline int gs_rand_int(GsGame *g, int lo, int hi) {
    if (hi <= lo) return lo;
    uint32_t span = (uint32_t)(hi - lo + 1);
    return lo + (int)(gs_rand_u32(g) % span);
}

static inline float gs_rand_float(GsGame *g) {
    return (float)(gs_rand_u32(g) & 0x00FFFFFFu) * (1.0f / 16777216.0f);
}

#endif /* GSWITCH2_TYPES_H */
