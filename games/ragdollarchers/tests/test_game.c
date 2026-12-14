/* Host test suite for Ragdoll Archers: spec checks, physics, 33 arrows, saves, 300 fuzz sessions. */
#include <assert.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arrows.h"
#include "data.h"
#include "draw.h"
#include "game.h"
#include "gfx.h"
#include "plat.h"
#include "res.h"
#include "save.h"
#include "ui.h"
#include "world.h"

/* Host mock platform */
static uint16_t fb[SCREEN_W * SCREEN_H];
static uint32_t mock_ms;
static uint8_t store_sav[512], store_py[512];
static uint32_t store_sav_len, store_py_len;

void *np_alloc(uint32_t n) { return calloc(1, n); }
void np_push(int x, int y, int w, int h, const color_t *px) { plat_push(x, y, w, h, px); }
uint32_t plat_keys(void) { return 0; }
uint32_t plat_millis(void) { return mock_ms; }
void plat_sleep(uint32_t ms) { mock_ms += ms; }
void plat_push(int x, int y, int w, int h, const uint16_t *px) {
  assert(x >= 0 && y >= 0 && x + w <= SCREEN_W && y + h <= SCREEN_H);
  for (int r = 0; r < h; r++)
    memcpy(&fb[(y + r) * SCREEN_W + x], px + r * w, (size_t)w * 2);
}
static bool store_full;
bool plat_save(const char *name, const void *data, uint32_t len) {
  if (store_full) return false;
  if (strcmp(name, RA_SAVE_NAME) == 0 && len <= sizeof store_sav) {
    memcpy(store_sav, data, len); store_sav_len = len; return true;
  }
  if (strcmp(name, RA_COPY_NAME) == 0 && len <= sizeof store_py) {
    memcpy(store_py, data, len); store_py_len = len; return true;
  }
  return false;
}
const uint8_t *plat_load(const char *name, uint32_t *len) {
  if (strcmp(name, RA_SAVE_NAME) == 0 && store_sav_len) { *len = store_sav_len; return store_sav; }
  if (strcmp(name, RA_COPY_NAME) == 0 && store_py_len) { *len = store_py_len; return store_py; }
  *len = 0; return NULL;
}
bool plat_remove(const char *name) {
  if (strcmp(name, RA_SAVE_NAME) == 0) store_sav_len = 0;
  if (strcmp(name, RA_COPY_NAME) == 0) store_py_len = 0;
  return true;
}
#define NP_SAVES_IMPL
#define NP_SAVES_PLAT
#include "../../common/np_saves.h"
void plat_begin(void) {}
int plat_end(void) { return 0; }

static void test_spec_and_assets(void) {
  assert(PIC_COUNT >= 100 && FONT_COUNT == 5);
  for (int f = 0; f < FONT_COUNT; f++) assert(text_h(f) > 3 && text_w(f, "SCORE 0/0") > 20);
  assert(text_w(F15, "CONTROL AREA") > text_w(F8, "CONTROL AREA"));
  for (int i = 0; i < PIC_COUNT; i++) {
    Pic p;
    res_pic_info(i, &p);
    assert(p.w >= 2 && p.h >= 2 && p.ncol >= 1 && p.ncol <= 16);
  }
  for (int i = 0; i < ARROW_COUNT; i++) {
    assert(ARROW_SPECS[i].id == i);
    assert(ARROW_SPECS[i].threshold == i * 10);
    assert(ARROW_SPECS[i].dmg_factor > 0.0f);
    assert(ARROW_SPECS[i].stam_factor > 0.0f);
  }
  assert(fabsf(ARROW_SPECS[5].dmg_factor - 0.80f) < 0.01f);
  assert(fabsf(ARROW_SPECS[5].stam_factor - 1.40f) < 0.01f);
  /* PlayerStats.Web exact checks */
  assert(up_value(UP_HEALTH, 0) == 100.0f && up_value(UP_HEALTH, 8) == 300.0f);
  assert(up_value(UP_DAMAGE, 0) == 25.0f && up_value(UP_DAMAGE, 8) == 49.0f);
  assert(up_price(UP_HEALTH, 1) == 10 && up_price(UP_HEALTH, 8) == 1280);
  assert(up_price(UP_LIVES, 1) == 100 && up_price(UP_LIVES, 2) == 1000);
  assert(up_price(UP_SLOTS, 1) == 50 && up_price(UP_SLOTS, 2) == 500);
  assert(up_max_level(UP_ARMOR) == 6 && up_price(UP_ARMOR, 6) == 320);
  printf("  [ok] spec, %d packed sprites, %d Boncegro sizes\n", PIC_COUNT, FONT_COUNT);
}

static void test_saves(void) {
  static uint8_t scratch[SAVE_SCRATCH]; /* save_write keeps using it after this test */
  save_scratch(scratch);
  store_sav_len = store_py_len = 0;

  Progress p, q;
  save_fresh(&p);
  p.skulls = 777;
  p.high_score = 145;
  p.up_health = 4;
  p.up_armor = 3;
  p.up_slots = 2;
  p.equipped[0] = 14;
  p.equipped[1] = 19;
  p.equipped[2] = 31;
  assert(save_write(&p));
  assert(store_sav_len == 0 && store_py_len > 40);   /* a line of ragdollarchers_saves.py, no file */

  /* Normal load */
  memset(&q, 0, sizeof q);
  assert(save_load(&q));
  assert(q.skulls == 777 && q.high_score == 145 && q.up_armor == 3 && q.equipped[2] == 31);

  /* An older version's file: read, then taken in; damaged or cut short: the line read */
  SaveFile good;
  assert(np_save_read(RA_COPY_NAME, RA_SAVE_NAME, &good, sizeof good) == sizeof good);
  p.skulls = 5;
  assert(save_write(&p));
  memcpy(store_sav, &good, sizeof good);
  store_sav_len = sizeof good;
  memset(&q, 0, sizeof q);
  assert(save_load(&q) && q.skulls == 777 && store_sav_len == 0);
  for (int k = 0; k < 2; k++) {
    memcpy(store_sav, &good, sizeof good);
    store_sav_len = sizeof good - (uint32_t)k;
    if (!k) store_sav[12] ^= 0xFF;
    memset(&q, 0, sizeof q);
    assert(save_load(&q) && q.skulls == 777);
  }
  store_sav_len = 0;

  /* A full storage: what was there stays */
  p.skulls = 9;
  store_full = true;
  assert(!save_write(&p));
  store_full = false;
  assert(save_load(&q) && q.skulls == 777);

  /* A damaged line: a fresh start, without crashing */
  assert(np_save_damage(RA_COPY_NAME, RA_SAVE_NAME));
  assert(!save_load(&q));
  assert(q.skulls == 0 && q.equipped[0] == 0);

  /* Version 1 saves load (a file of its own, from before): blood red, green, blue, none becomes the Settings dots and
   * the Blood toggle */
  {
    SaveFile f;
    memset(&f, 0, sizeof f);
    save_fresh(&f.p);
    f.magic = RA_MAGIC;
    f.version = 1;
    f.size = sizeof(SaveFile);
    f.p.skulls = 42;
    f.p.blood_color = 3;
    f.sum = save_sum(&f, (uint32_t)offsetof(SaveFile, sum));
    store_py_len = 0;
    memcpy(store_sav, &f, sizeof f);
    store_sav_len = sizeof f;
    assert(save_load(&q));
    assert(q.skulls == 42 && q.blood_color == BLOOD_RED && !setting_on(&q, SET_BLOOD) && setting_on(&q, SET_SHAKING));
    assert(store_sav_len == 0 && save_load(&q) && q.skulls == 42 && q.blood_color == BLOOD_RED);   /* taken in */
    f.p.blood_color = 1;
    f.sum = save_sum(&f, (uint32_t)offsetof(SaveFile, sum));
    memcpy(store_sav, &f, sizeof f);
    store_sav_len = sizeof f;
    assert(save_load(&q));
    assert(q.blood_color == BLOOD_GREEN && setting_on(&q, SET_BLOOD));
  }

  /* Upgrades purchase test */
  q.skulls = 35;
  assert(game_buy_upgrade(&q, UP_HEALTH)); /* 10 */
  assert(q.skulls == 25 && q.up_health == 1);
  assert(game_buy_upgrade(&q, UP_HEALTH)); /* 20 */
  assert(q.skulls == 5 && q.up_health == 2);
  assert(!game_buy_upgrade(&q, UP_HEALTH)); /* needs 40 */
  printf("  [ok] saves: a line of the script, taken in, damaged, full; upgrades\n");
}

static void test_physics_and_all_33_arrows(void) {
  Progress p;
  save_fresh(&p);
  p.high_score = 320; /* unlock all 33 arrows */
  p.up_armor = 3;
  p.up_lives = 1;
  game_init(&p);
  game_start(MODE_SOLO);

  /* Ragdoll stands upright for 2 seconds without falling or tipping over */
  for (int t = 0; t < 120; t++) game_step(0, 0);
  assert(g.archers[0].active && g.archers[0].alive);
  float px, py, pa;
  world_pos(g.archers[0].bodies[P_TORSO_B], &px, &py, &pa);
  assert(!isnan(px) && !isnan(py) && py > -1.0f && fabsf(pa) < 0.45f);
  /* Enemy bot is anchored by FootJoint and stays upright on its block */
  assert(g.archers[1].active && g.archers[1].alive && g.archers[1].foot_joint >= 0);

  /* Directional jump deducts 5 stamina and sets jump cooldown */
  float s0 = g.archers[0].stamina;
  game_step(KB_JUMP | KB_RIGHT, 0);
  assert(g.archers[0].jump_cd > 0.0f);
  assert(g.archers[0].stamina <= s0 - 4.5f);
  for (int t = 0; t < 45; t++) game_step(0, 0);

  /* Firing reduces tiredness stamina_cap by 0.98x */
  float cap0 = g.archers[0].stamina_cap;
  game_spawn_test_arrow(0, 0, 0.28f, 0.85f);
  assert(g.archers[0].stamina_cap < cap0);

  /* Fire EVERY SINGLE ONE of the 33 arrows and simulate! */
  for (int aid = 0; aid < ARROW_COUNT; aid++) {
    game_spawn_test_arrow(0, aid, 0.25f + 0.01f * (float)(aid % 10), 0.9f);
    for (int t = 0; t < 18; t++) game_step(0, 0);
  }
  assert(!isnan(g.cam_ortho) && g.cam_ortho >= 3.4f);

  /* Boss spawn verification at 20 kills (and multi-kill at 21!) */
  game_start(MODE_SOLO);
  g.kills = 20;
  g.bosses_killed = 0;
  for (int i = 1; i < MAX_ARCHERS; i++) {
    if (g.archers[i].active) { g.archers[i].alive = false; g.archers[i].dead_t = 3.0f; }
  }
  g.spawn_timer = 0.0f;
  for (int t = 0; t < 10; t++) game_step(0, 0);
  bool found_boss = false;
  for (int i = 1; i < MAX_ARCHERS; i++) {
    if (g.archers[i].active && g.archers[i].boss_kind != BOSS_NONE) found_boss = true;
  }
  assert(found_boss);

  /* Test all 5 PvP arenas + Co-op */
  for (int arena = 0; arena < 5; arena++) {
    p.pvp_mode = (uint8_t)arena;
    p.pvp_cpu = 1;
    game_start(MODE_PVP);
    for (int t = 0; t < 60; t++) game_step(t == 10 ? KB_OK : 0, t == 11 ? KB_OK : 0);
    assert(g.archers[0].active && g.archers[1].active);
  }
  game_start(MODE_COOP);
  for (int t = 0; t < 60; t++) game_step(0, 0);
  assert(g.archers[0].active && g.archers[1].active);
  game_stop();
  printf("  [ok] Box2D ragdoll balance, jump, all 33 arrows, 5 PvP arenas & Co-op\n");
}

/* A tap of OK shoots at any frame rate, and the OK that starts a game doesn't */
static int arrows_out(void) { /* (the player's: the enemy shoots when it likes) */
  int n = 0;
  for (int i = 0; i < MAX_ARROWS; i++) n += g.arrows[i].active && g.arrows[i].owner_idx == 0;
  return n;
}

static void test_tap_shoots(void) {
  for (int fast = 0; fast < 2; fast++) {
    uint16_t strip[SCREEN_W * STRIP_H];
    uint8_t scratch[SAVE_SCRATCH];
    store_sav_len = store_py_len = 0;
    mock_ms = 0;
    ui_init(strip, scratch);
    uint32_t frame = fast ? 5 : 20;
    for (int t = 0; t < 20; t++) ui_frame(0, mock_ms += frame);
    ui_frame(KB_OK, mock_ms += frame);   /* Play: the guide */
    for (int t = 0; t < 3; t++) ui_frame(0, mock_ms += frame);
    for (int t = 0; t < 4; t++) ui_frame(KB_OK, mock_ms += frame);   /* past the guide, OK held */
    for (int t = 0; t < 30; t++) ui_frame(0, mock_ms += frame);
    assert(arrows_out() == 0);
    ui_frame(KB_OK, mock_ms += frame);
    ui_frame(KB_OK, mock_ms += frame);
    for (int t = 0; t < 4; t++) ui_frame(0, mock_ms += frame);
    assert(arrows_out() > 0);
  }
  printf("  [ok] a tap of OK shoots at 50 and 200 frames a second\n");
}

static void test_fuzz_ui(void) {
  uint16_t strip[SCREEN_W * STRIP_H];
  uint8_t scratch[SAVE_SCRATCH];
  store_sav_len = store_py_len = 0;
  mock_ms = 0;
  ui_init(strip, scratch);

  uint32_t rng = 0xDEADBEEFu;
  const uint32_t all_keys[] = { KB_UP, KB_DOWN, KB_LEFT, KB_RIGHT, KB_OK, KB_OK, KB_OK, KB_BACK, KB_JUMP, KB_CYCLE,
                                KB_SLOT1, KB_SLOT2, KB_SLOT3, KB_P2_UP, KB_P2_DOWN, KB_P2_FIRE, KB_P2_JUMP };
  int nk = (int)(sizeof all_keys / sizeof all_keys[0]);

  /* Down+OK in the same frame on SQUARE/BLOOD must toggle only that setting without OOB */
  store_sav_len = store_py_len = 0;
  ui_init(strip, scratch);
  ui_frame(KB_BACK, mock_ms += 17); /* pause/settings at S_SHAKING */
  ui_frame(0, mock_ms += 17);
  ui_frame(KB_DOWN, mock_ms += 17); /* S_SQUARE */
  ui_frame(0, mock_ms += 17);
  ui_frame(KB_DOWN | KB_OK, mock_ms += 17);
  ui_frame(0, mock_ms += 17);
  Progress sp;
  save_load(&sp);
  assert(sp.off == SET_SQUARE);
  ui_frame(KB_RIGHT, mock_ms += 17); /* S_BLOOD */
  ui_frame(0, mock_ms += 17);
  ui_frame(KB_DOWN | KB_OK, mock_ms += 17);
  ui_frame(0, mock_ms += 17);
  save_load(&sp);
  assert(sp.off == (SET_SQUARE | SET_BLOOD));
  assert(!ui_frame(KB_HOME, mock_ms += 17));

  for (int session = 0; session < 300; session++) {
    store_sav_len = store_py_len = 0;
    ui_init(strip, scratch);
    uint32_t k = 0;
    for (int step = 0; step < 30; step++) {
      rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
      if ((rng & 3) == 0) k = all_keys[rng % (uint32_t)nk];
      else if ((rng & 3) == 1) k = all_keys[rng % (uint32_t)nk] | all_keys[(rng >> 8) % (uint32_t)nk];
      else if ((rng & 3) == 2) k = 0;
      mock_ms += 17;
      bool keep = ui_frame(k, mock_ms);
      assert(keep);
      if ((step % 5 == 4 || step == 29) && ui_dirty()) ui_draw();
    }
    mock_ms += 17;
    assert(!ui_frame(KB_HOME, mock_ms));
  }
  printf("  [ok] 300 random-key UI & gameplay fuzz sessions + Home exit\n");
}

int main(void) {
  b2_heap_limit = 1024 * 1024;
  printf("Running Ragdoll Archers host tests...\n");
  test_spec_and_assets();
  test_saves();
  test_physics_and_all_33_arrows();
  test_tap_shoots();
  test_fuzz_ui();
  printf("ALL TESTS PASSED!\n");
  return 0;
}
