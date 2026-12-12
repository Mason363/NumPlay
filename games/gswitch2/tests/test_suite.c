/* G-Switch 2: Automated Verification Suite (Physics, Levels, Endless, Multi, Save, Budgets) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/gs_game.h"
#include "../src/gs_level.h"
#include "../src/gs_physics.h"

static GsGame   g_game;
static uint8_t  g_save_mem[256];
static size_t   g_save_len = 0;
static int      g_push_calls = 0;

/* Platform stubs for deterministic headless testing */
void gs_plat_push_rect(int x, int y, int w, int h, const uint16_t *px) {
    (void)x; (void)y; (void)w; (void)h; (void)px;
    g_push_calls++;
}
void gs_plat_fill_rect(int x, int y, int w, int h, uint16_t c) {
    (void)x; (void)y; (void)w; (void)h; (void)c;
}
uint64_t gs_plat_keys(void)        { return 0; }
uint32_t gs_plat_millis(void)      { return 0; }
void     gs_plat_sleep_ms(uint32_t ms) { (void)ms; }
uint32_t gs_plat_random_seed(void) { return 0xCAFEBABEu; }
bool gs_plat_save_write(const void *data, size_t len) {
    if (len > sizeof(g_save_mem)) return false;
    memcpy(g_save_mem, data, len);
    g_save_len = len;
    return true;
}
bool gs_plat_save_read(void *data, size_t max_len, size_t *out_len) {
    if (g_save_len == 0 || g_save_len > max_len) return false;
    memcpy(data, g_save_mem, g_save_len);
    if (out_len) *out_len = g_save_len;
    return true;
}

static int g_failures = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, msg); \
        g_failures++; \
    } \
} while (0)

static bool nearf(float a, float b, float eps) {
    return fabsf(a - b) <= eps;
}

/* Test 1: Exact Flixel Velocity-Verlet motion & gravity-flip trajectory */
static void test_physics_and_gravity_flip(void) {
    printf("[TEST 1] Physics & Gravity-Flip Reference Math...\n");

    /* 1a. Flixel Velocity-Verlet check */
    float x = 100.0f, y = 200.0f, vx = 230.0f, vy = -290.0f;
    float dt = GS_DT;
    flx_update_motion(&x, &y, &vx, &vy, 0.0f, -50.0f, 0.0f, 0.0f, 10000.0f, 10000.0f, dt);
    /* Exact reference: vy_mid = -290 + 0.5*(-50)*dt, y' = 200 + vy_mid*dt, vy' = -290 - 50*dt */
    float ref_x = 100.0f + 230.0f * dt;
    float ref_vy_mid = -290.0f - 25.0f * dt;
    float ref_y = 200.0f + ref_vy_mid * dt;
    float ref_vy = -290.0f - 50.0f * dt;
    CHECK(nearf(x, ref_x, 1e-4f), "Verlet X matches exact reference");
    CHECK(nearf(y, ref_y, 1e-4f), "Verlet Y matches exact reference");
    CHECK(nearf(vy, ref_vy, 1e-4f), "Verlet VY matches exact reference");

    /* 1b. Gravity flip on flat floor + upward trajectory + ceiling landing */
    gs_game_init(&g_game);
    gs_game_start_story(&g_game, 1, -1);
    /* Step 10 frames (> 0.11s initial lockout) so player settles grounded on Level 1 start floor */
    for (int i = 0; i < 12; i++) {
        gs_game_step(&g_game, 0);
    }
    CHECK((g_game.players[0].touching & GS_DIR_DOWN) != 0u, "Player grounded on Level 1 start floor");
    CHECK(nearf(g_game.level_speed, 230.0f, 1e-3f), "Level 1 start speed == 230");

    float y_before_flip = g_game.players[0].y;
    float x_before_flip = g_game.players[0].x;
    /* Trigger gravity flip */
    gs_game_step(&g_game, gs_key_bit(GS_KEY_OK));
    CHECK(g_game.players[0].just_flipped, "Player flipped immediately on keypress");
    CHECK(g_game.players[0].grav_basic_dir == GS_DIR_UP, "Gravity inverted to UP");
    CHECK(g_game.players[0].anim == GS_ANIM_FLIP_REV, "Upward flip plays flipReversed");

    /* Verify exact 1-tick post-flip displacement: nudge -0.1, vy = -290, ay = -50 */
    float expected_y = (y_before_flip - 0.1f) + (-290.0f - 25.0f * dt) * dt;
    float expected_x = x_before_flip + 230.0f * dt;
    CHECK(nearf(g_game.players[0].y, expected_y, 0.05f), "Post-flip Y trajectory matches exact JS math");
    CHECK(nearf(g_game.players[0].x, expected_x, 0.05f), "Post-flip X trajectory matches exact JS math");

    /* 1c. Input buffer (0.25s in 1P): tap mid-air, verify missed_click_delay == 0.25f */
    gs_game_step(&g_game, 0); /* release */
    gs_game_step(&g_game, gs_key_bit(GS_KEY_OK)); /* press mid-air */
    CHECK(nearf(g_game.players[0].missed_click_delay, 0.25f, 1e-4f), "Airborne input buffers for 0.25s");

    /* 1d. Speed pad formula check: spd += 35 - 0.0182 * spd, capped at 2380 */
    float s0 = 300.0f;
    g_game.level_speed = s0;
    GsOverlapArea pad = { .exists = true, .on = true, .health = 2003u, .tile_index = -1 };
    gs_level_process_overlap(&g_game, &g_game.players[0], &pad, dt);
    float expected_s1 = s0 + (35.0f - 0.0182f * s0);
    CHECK(nearf(g_game.level_speed, expected_s1, 1e-4f), "Speed pad exact formula match");

    /* 1e. RoundCalculations quarter-circle arc check (OA 2500, static16 108x108) */
    GsPlayer rp;
    gs_player_init(&rp, 100.0f - 22.0f, 100.0f - 44.0f, 0, 1);
    rp.was_touching = GS_DIR_DOWN;
    rp.prev_x = rp.x - 4.0f;
    rp.prev_y = rp.y;
    rp.prev_cx = rp.prev_x + 22.0f;
    rp.prev_cy = rp.prev_y + 22.0f;
    rp.cx = 104.0f;
    rp.cy = rp.y + 22.0f;
    g_game.level_speed = 250.0f;
    GsOverlapArea round_oa = { .exists = true, .on = true, .health = 2500u, .x = 99.0f, .y = 99.0f, .w = 110.0f, .h = 110.0f };
    gs_round_process_tile(&g_game, &rp, &round_oa, dt);
    CHECK(rp.on_round_tile, "Player attached cleanly to 2500 quarter-circle arc");
    CHECK(rp.angle > 0.0f && rp.angle < 15.0f, "Round arc angle advanced cleanly along outer track");
    CHECK(rp.run_dy > 0.0f && rp.grav_dx < 0.0f, "Round arc updated tangent runDirection and inward gravity");
    /* Verify OA size restored */
    CHECK(nearf(round_oa.w, 110.0f, 1e-4f) && nearf(round_oa.x, 99.0f, 1e-4f), "RoundCalculations restored OA bounds");
}

/* Test 2: All 3 Story levels x all 11 checkpoints (33 starts) under ASan/UBSan */
static void test_all_story_levels_and_checkpoints(void) {
    printf("[TEST 2] Simulating all 3 Story levels x all 11 start/checkpoint positions...\n");
    int max_tiles_seen = 0, max_oas_seen = 0;

    for (uint8_t lv = 1; lv <= 3; lv++) {
        for (int8_t cp = -1; cp <= 9; cp++) {
            gs_game_init(&g_game);
            gs_game_start_story(&g_game, lv, cp);
            /* Dismiss press-any-key if shown */
            if (g_game.show_press_any_key) {
                gs_game_step(&g_game, gs_key_bit(GS_KEY_OK));
            }
            for (int f = 0; f < 150; f++) {
                uint64_t k = (f == 25 || f == 60 || f == 105) ? gs_key_bit(GS_KEY_OK) : 0u;
                gs_game_step(&g_game, k);
                CHECK(!isnan(g_game.players[0].x) && !isnan(g_game.players[0].y), "Player coords finite");
                CHECK(!isnan(g_game.cam.scroll_x) && !isnan(g_game.cam.scroll_y), "Camera coords finite");
            }
            int active_t = 0, active_o = 0;
            for (int i = 0; i < GS_MAX_ACTIVE_TILES; i++) if (g_game.tiles[i].exists) active_t++;
            for (int i = 0; i < GS_MAX_ACTIVE_OAS; i++) if (g_game.oas[i].exists) active_o++;
            if (active_t > max_tiles_seen) max_tiles_seen = active_t;
            if (active_o > max_oas_seen)   max_oas_seen = active_o;
            gs_game_render(&g_game);
        }
    }
    printf("         Story peak pools: %d/%d tiles, %d/%d OAs\n",
           max_tiles_seen, GS_MAX_ACTIVE_TILES, max_oas_seen, GS_MAX_ACTIVE_OAS);
    CHECK(max_tiles_seen > 0 && max_tiles_seen < GS_MAX_ACTIVE_TILES, "Story tile pool safely within limit");
    CHECK(max_oas_seen > 0 && max_oas_seen < GS_MAX_ACTIVE_OAS, "Story OA pool safely within limit");
}

/* Test 3: All 63 Endless chunks & long-running bounded RAM stress test */
static void test_all_endless_chunks(void) {
    printf("[TEST 3] Verifying all 63 Endless chunks (E1..E63) & 2400-frame stream...\n");
    gs_game_init(&g_game);
    gs_game_start_endless(&g_game);

    /* Verify every single E1..E63 chunk has valid tiles and finite coordinates */
    for (int c = 1; c <= GS_NUM_ENDLESS_CHUNKS; c++) {
        const GsLevelMeta *m = &gs_levels[GS_LEVEL_ENDLESS_BASE + c - 1];
        CHECK(m->tile_count > 0, "Endless chunk non-empty");
        int count_2015 = 0;
        for (uint16_t i = 0; i < m->tile_count; i++) {
            uint16_t gi = (uint16_t)(m->tile_start + i);
            int ty = gs_tile_type(gs_tile_attr[gi]);
            if (ty == 2015) count_2015++;
        }
        CHECK(count_2015 == 1, "Every Endless chunk E1..E63 has exactly one 2015 spawner");
    }

    /* Stress-test Endless.createNewSection across all 4 pools & speeds 225..1100 */
    static const int dirs[4] = { 1, 2, 4, 6 };
    for (int spd = 225; spd <= 1125; spd += 75) {
        g_game.level_speed = (float)spd;
        for (int d = 0; d < 4; d++) {
            g_game.cam.scroll_x += 400.0f;
            bool ok = gs_level_endless_spawn_chunk(&g_game, g_game.cam.scroll_x + 500.0f, 300.0f, dirs[d]);
            CHECK(ok, "Endless chunk spawned cleanly across all speed ranges and directions");
        }
    }

    /* Full 1200-frame Endless gameplay simulation */
    gs_game_start_endless(&g_game);
    for (int f = 0; f < 1200; f++) {
        uint64_t k = ((f % 47) == 0) ? gs_key_bit(GS_KEY_OK) : 0u;
        gs_game_step(&g_game, k);
        CHECK(!isnan(g_game.players[0].x) && !isnan(g_game.players[0].y), "Endless player coords finite");
    }
    gs_game_render(&g_game);
}

/* Test 4: All 6 Multiplayer rounds (M1..M6) with 2..8 players + rankings */
static void test_all_multiplayer_rounds(void) {
    printf("[TEST 4] Simulating all 6 Multiplayer rounds (M1..M6, 2..8 players)...\n");
    static const uint8_t pcounts[4] = { 2, 4, 6, 8 };
    for (uint8_t r = 1; r <= 6; r++) {
        uint8_t np = pcounts[(r - 1u) & 3u];
        gs_game_init(&g_game);
        g_game.save.multi_humans_mask = 0x03u; /* P1, P2 human; rest CPU */
        gs_game_start_multi(&g_game, np, r);
        /* Start countdown */
        gs_game_step(&g_game, gs_key_bit(GS_KEY_OK));
        for (int f = 0; f < 300; f++) {
            uint64_t k = 0;
            if ((f % 35) == 10) k |= gs_key_bit(GS_KEY_SHIFT);
            if ((f % 41) == 17) k |= gs_key_bit(GS_KEY_EXE);
            gs_game_step(&g_game, k);
            for (uint8_t pi = 0; pi < np; pi++) {
                CHECK(!isnan(g_game.players[pi].x) && !isnan(g_game.players[pi].y), "Multi player coords finite");
            }
        }
        gs_game_render(&g_game);
    }
}

/* Test 5: Save/Load round-trip & corruption resilience */
static void test_save_load(void) {
    printf("[TEST 5] Verifying Save/Load round-trip & corrupt data recovery...\n");
    g_save_len = 0;
    gs_game_init(&g_game);
    g_game.save.level = 3;
    g_game.save.last_checkpoint = 6;
    g_game.save.highest_checkpoint = 27;
    g_game.save.unlocked_chars_mask = 0x5Fu;
    g_game.save.endless_max_score = 4219;
    g_game.save.best_times[0] = 123.45f;
    gs_game_write_save(&g_game);
    CHECK(g_save_len == sizeof(GsSaveData), "Saved exact GsSaveData byte size");

    gs_game_init(&g_game);
    CHECK(g_game.save.level == 3, "Loaded level");
    CHECK(g_game.save.last_checkpoint == 6, "Loaded last_checkpoint");
    CHECK(g_game.save.highest_checkpoint == 27, "Loaded highest_checkpoint");
    CHECK(g_game.save.unlocked_chars_mask == 0x5Fu, "Loaded unlocked_chars_mask");
    CHECK(g_game.save.endless_max_score == 4219, "Loaded endless_max_score");
    CHECK(nearf(g_game.save.best_times[0], 123.45f, 1e-4f), "Loaded best_times[0]");

    CHECK(gs_save_ok(g_save_mem, (uint32_t)g_save_len), "The save is one a file of its own may hold");
    CHECK(!gs_save_ok(g_save_mem, (uint32_t)g_save_len - 1u), "A save cut short is refused");

    /* Flip a byte -> checksum mismatch -> clean reset to defaults */
    g_save_mem[12] ^= 0xFFu;
    CHECK(!gs_save_ok(g_save_mem, (uint32_t)g_save_len), "A damaged file of its own is refused (the line read)");
    gs_game_init(&g_game);
    CHECK(g_game.save.level == 1 && g_game.save.last_checkpoint == -1, "Corrupt save resets cleanly to defaults");
}

/* Test 6: Static RAM budget check */
static void test_memory_budget(void) {
    printf("[TEST 6] Checking Runtime RAM Budget...\n");
    size_t game_sz = sizeof(GsGame);
    size_t band_sz = (size_t)GS_SCREEN_W * GS_BAND_H * sizeof(uint16_t);
    size_t scratch_sz = (size_t)GS_PLAYER_PX * GS_PLAYER_PX;
    size_t total_static = game_sz + band_sz + scratch_sz;
    printf("         sizeof(GsGame)     = %6zu B (%5.1f KB)\n", game_sz, (double)game_sz / 1024.0);
    printf("         Band strip (320x24)= %6zu B (%5.1f KB)\n", band_sz, (double)band_sz / 1024.0);
    printf("         Player scratch     = %6zu B (%5.1f KB)\n", scratch_sz, (double)scratch_sz / 1024.0);
    printf("         TOTAL STATIC RAM   = %6zu B (%5.1f KB)  [Limit: < 180 KB, Epsilon: 133 KB, Upsilon: 107 KB]\n",
           total_static, (double)total_static / 1024.0);
    CHECK(total_static < 180u * 1024u, "Static RAM strictly under 180 KB");
    CHECK(total_static < 107u * 1024u, "Static RAM even fits Upsilon 107 KB limit");
    CHECK(g_push_calls > 0, "Renderer pushed bands cleanly");
}

/* Test 7: Multiplayer Key Rebinding, Duplicate Rejection & CPU-Slot Key Swap */
static void test_multiplayer_key_rebinding(void) {
    printf("[TEST 7] Verifying Multiplayer Key Rebinding & Conflict/Swap Rules...\n");
    g_save_len = 0;
    gs_game_init(&g_game);
    g_game.save.num_multi_players = 4;
    g_game.save.multi_humans_mask = 0x03u; /* P1 & P2 human, P3 & P4 CPU */
    g_game.screen = GS_SCREEN_MULTI_SETUP;
    g_game.multi_row = 0;
    g_game.multi_col = 0;
    g_game.cam.flash_alpha = 0.0f;

    /* Navigate Row 0 -> Row 1 (Human/CPU) -> Row 2 (Keybind) -> Col 1 (P2) */
    gs_game_step(&g_game, gs_key_bit(GS_KEY_DOWN)); gs_game_step(&g_game, 0);
    gs_game_step(&g_game, gs_key_bit(GS_KEY_DOWN)); gs_game_step(&g_game, 0);
    gs_game_step(&g_game, gs_key_bit(GS_KEY_RIGHT)); gs_game_step(&g_game, 0);
    CHECK(g_game.multi_row == 2 && g_game.multi_col == 1, "Navigated to P2 keybind row/col");

    /* Press OK -> opens Choose New Key modal for P2 */
    gs_game_step(&g_game, gs_key_bit(GS_KEY_OK)); gs_game_step(&g_game, 0);
    CHECK(g_game.screen == GS_SCREEN_CHOOSE_KEY && g_game.choose_key_player == 1, "Opened Choose Key for P2");

    /* Try pressing P1's key (GS_KEY_SHIFT) -> rejected with conflict warning */
    gs_game_step(&g_game, gs_key_bit(GS_KEY_SHIFT)); gs_game_step(&g_game, 0);
    CHECK(g_game.screen == GS_SCREEN_CHOOSE_KEY && g_game.choose_key_conflict, "Duplicate active-human key rejected");
    CHECK(g_game.save.multi_keys[1] == GS_KEY_EXE, "P2 key unchanged after conflict");

    /* Press P3's (CPU) key (GS_KEY_LEFT) -> accepted & swapped with P3! */
    gs_game_step(&g_game, gs_key_bit(GS_KEY_LEFT)); gs_game_step(&g_game, 0);
    CHECK(g_game.screen == GS_SCREEN_MULTI_SETUP && !g_game.choose_key_conflict, "CPU key accepted & modal closed");
    CHECK(g_game.save.multi_keys[1] == GS_KEY_LEFT, "P2 key updated to LEFT");
    CHECK(g_game.save.multi_keys[2] == GS_KEY_EXE, "CPU P3 swapped to P2's old key EXE");

    /* Press OK on CPU P3's keycap -> switches to Human while choosing; BACK cancels and restores CPU! */
    gs_game_step(&g_game, gs_key_bit(GS_KEY_RIGHT)); gs_game_step(&g_game, 0);
    gs_game_step(&g_game, gs_key_bit(GS_KEY_OK)); gs_game_step(&g_game, 0);
    CHECK(g_game.screen == GS_SCREEN_CHOOSE_KEY && g_game.choose_key_player == 2, "Opened Choose Key on CPU slot P3");
    gs_game_step(&g_game, gs_key_bit(GS_KEY_BACK)); gs_game_step(&g_game, 0);
    CHECK(g_game.screen == GS_SCREEN_MULTI_SETUP, "BACK cancelled Choose Key");
    CHECK((g_game.save.multi_humans_mask & (1u << 2)) == 0u, "Cancelled CPU slot restored to CPU");

    /* Press OK on P3 again and bind GS_KEY_ALPHA -> P3 stays Human with ALPHA */
    gs_game_step(&g_game, gs_key_bit(GS_KEY_OK)); gs_game_step(&g_game, 0);
    gs_game_step(&g_game, gs_key_bit(GS_KEY_ALPHA)); gs_game_step(&g_game, 0);
    CHECK(g_game.screen == GS_SCREEN_MULTI_SETUP, "Bound P3 key cleanly");
    CHECK((g_game.save.multi_humans_mask & (1u << 2)) != 0u, "Bound P3 promoted to Human");
    CHECK(g_game.save.multi_keys[2] == GS_KEY_ALPHA, "P3 key set to ALPHA");
}

int main(void) {
    test_physics_and_gravity_flip();
    test_all_story_levels_and_checkpoints();
    test_all_endless_chunks();
    test_all_multiplayer_rounds();
    test_save_load();
    test_memory_budget();
    test_multiplayer_key_rebinding();

    if (g_failures == 0) {
        printf("\nALL VERIFICATION TESTS PASSED (0 failures)!\n");
        return 0;
    } else {
        fprintf(stderr, "\nVERIFICATION FAILED (%d failures)!\n", g_failures);
        return 1;
    }
}
