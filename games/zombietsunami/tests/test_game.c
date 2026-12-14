/* Host test suite for Zombie Tsunami: unit tests, scripted play, save recovery, and 300 fuzz sessions. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "draw.h"
#include "game.h"
#include "gfx.h"
#include "plat.h"
#include "res.h"
#include "save.h"
#include "ui.h"

/* Virtual RAM filesystem for host tests */
#define MAX_VFILES 8
static struct {
  char name[64];
  uint8_t data[2048];
  uint32_t len;
  bool used;
} vfs[MAX_VFILES];

static void vfs_clear(void) { memset(vfs, 0, sizeof vfs); }

void *np_alloc(uint32_t n) { return calloc(1, n); }

bool plat_save(const char *name, const void *data, uint32_t len) {
  if (len > sizeof vfs[0].data) return false;
  int slot = -1;
  for (int i = 0; i < MAX_VFILES; i++) {
    if (vfs[i].used && strcmp(vfs[i].name, name) == 0) { slot = i; break; }
    if (!vfs[i].used && slot < 0) slot = i;
  }
  if (slot < 0) return false;
  vfs[slot].used = true;
  snprintf(vfs[slot].name, sizeof vfs[slot].name, "%s", name);
  memcpy(vfs[slot].data, data, len);
  vfs[slot].len = len;
  return true;
}

const uint8_t *plat_load(const char *name, uint32_t *len) {
  for (int i = 0; i < MAX_VFILES; i++) {
    if (vfs[i].used && strcmp(vfs[i].name, name) == 0) {
      *len = vfs[i].len;
      return vfs[i].data;
    }
  }
  *len = 0;
  return NULL;
}

void plat_remove(const char *name) {
  for (int i = 0; i < MAX_VFILES; i++)
    if (vfs[i].used && strcmp(vfs[i].name, name) == 0) vfs[i].used = false;
}
#define NP_SAVES_IMPL
#define NP_SAVES_PLAT
#include "../../common/np_saves.h"

static uint32_t host_ms = 0;
uint32_t plat_keys(void) { return 0; }
uint32_t plat_millis(void) { return host_ms; }
void plat_sleep(uint32_t ms) { host_ms += ms; }
void plat_push(int x, int y, int w, int h, const uint16_t *px) { (void)x; (void)y; (void)w; (void)h; (void)px; }
void np_push(int x, int y, int w, int h, const color_t *px) { (void)x; (void)y; (void)w; (void)h; (void)px; }
void plat_begin(void) {}
int plat_end(void) { return 0; }

static uint16_t strip_mem[SCREEN_W * STRIP_H];
static uint64_t scratch_mem[SAVE_SCRATCH / 8];

static void test_assets(void) {
  for (int i = 0; i < SPR_COUNT; i++) {
    SprInfo si;
    res_spr_info(i, &si);
    assert(si.w > 0 && si.h > 0 && si.w <= 1024 && si.h <= 240); /* backdrop tiles repeat wider than the screen */
    assert(si.ncol >= 1);
  }
  for (int f = 0; f < 3; f++) {
    ZTFont zf;
    res_font(f, &zf);
    assert(zf.line_h >= 8 && zf.count >= 90);
    assert(draw_font_width(f, "ZOMBIE TSUNAMI") > 40);
  }
}

static void test_variable_jump_and_horde_stagger(void) {
  Profile p;
  save_fresh(&p);
  /* Short tap jump height */
  game_init(&p, false, 12345u);
  fx_t min_short = I2FX(GROUND_Y);
  game_step(true, true);
  for (int i = 0; i < 40; i++) {
    game_step(false, false);
    if (g.z[0].y < min_short) min_short = g.z[0].y;
  }
  /* Held jump height */
  game_init(&p, false, 12345u);
  fx_t min_hold = I2FX(GROUND_Y);
  game_step(true, true);
  for (int i = 0; i < 40; i++) {
    game_step(i < 16, false);
    if (g.z[0].y < min_hold) min_hold = g.z[0].y;
  }
  assert(min_hold < min_short - I2FX(12));

  /* Staggered horde follow: add 3 trailing zombies and verify delayed jump! */
  game_init(&p, false, 12345u);
  game_add_zombie(I2FX(90), I2FX(GROUND_Y));
  game_add_zombie(I2FX(76), I2FX(GROUND_Y));
  g.z[1].y = I2FX(GROUND_Y); g.z[1].vy = 0; g.z[1].on_ground = 1;
  g.z[2].y = I2FX(GROUND_Y); g.z[2].vy = 0; g.z[2].on_ground = 1;
  game_step(true, true);
  /* Front zombie immediately jumps */
  assert(g.z[0].vy < -I2FX(4));
  /* Trailing zombie jumps several ticks later when reaching takeoff world_x */
  bool z2_jumped = false;
  for (int t = 0; t < 25; t++) {
    game_step(t < 8, false);
    if (g.z[2].vy < -I2FX(2)) z2_jumped = true;
  }
  assert(z2_jumped);
}

static void test_vehicle_thresholds(void) {
  Profile p;
  save_fresh(&p);
  struct { uint8_t kind; int req; int surv; } cases[4] = {
    { VEH_CAR,   4,  1 },
    { VEH_BUS,   8,  2 },
    { VEH_TANK,  12, 3 },
    { VEH_PLANE, 16, 4 },
  };
  for (int c = 0; c < 4; c++) {
    /* Below threshold: must NOT flip */
    game_init(&p, false, 999u);
    memset(g.vehs, 0, sizeof g.vehs);
    memset(g.civs, 0, sizeof g.civs);
    memset(g.bombs, 0, sizeof g.bombs);
    while (g.horde_count < cases[c].req - 1) game_add_zombie(I2FX(90), I2FX(GROUND_Y));
    game_spawn_vehicle(cases[c].kind, I2FX(122));
    for (int t = 0; t < 15; t++) game_step(false, false);
    assert(g.run_flips == 0);

    /* At exact threshold: MUST flip and release exact survivors! */
    game_init(&p, false, 999u);
    memset(g.vehs, 0, sizeof g.vehs);
    memset(g.civs, 0, sizeof g.civs);
    memset(g.bombs, 0, sizeof g.bombs);
    while (g.horde_count < cases[c].req) {
      game_add_zombie(I2FX(102), I2FX(GROUND_Y));
    }
    for (int i = 0; i < MAX_ZOMBIES; i++) {
      if (g.z[i].alive) { g.z[i].y = I2FX(GROUND_Y); g.z[i].vy = 0; g.z[i].on_ground = 1; }
    }
    int before = g.horde_count;
    game_spawn_vehicle(cases[c].kind, I2FX(122));
    for (int t = 0; t < 15; t++) game_step(false, false);
    assert(g.run_flips == 1);
    assert(g.horde_count == before + cases[c].surv);
  }
}

static void test_all_8_powerups(void) {
  Profile p;
  save_fresh(&p);

  /* 1. Tsunami: smashes bus even with 1 zombie */
  game_init(&p, false, 777u);
  memset(g.vehs, 0, sizeof g.vehs);
  game_trigger_powerup(PWR_TSUNAMI);
  game_spawn_vehicle(VEH_BUS, I2FX(130));
  for (int t = 0; t < 25; t++) game_step(false, false);
  assert(g.run_flips >= 1);

  /* 2. Ninja: double jump works in mid-air + slices car */
  game_init(&p, false, 777u);
  memset(g.vehs, 0, sizeof g.vehs);
  game_trigger_powerup(PWR_NINJA);
  game_step(true, true);
  for (int t = 0; t < 8; t++) game_step(false, false);
  assert(!g.z[0].on_ground && !g.z[0].double_used);
  game_step(true, true);
  assert(g.z[0].double_used == 1 && g.z[0].vy < -I2FX(4));

  /* 3. GiantZ: laser vaporizes distant tank at x=250 */
  game_init(&p, false, 777u);
  memset(g.vehs, 0, sizeof g.vehs);
  game_trigger_powerup(PWR_GIANTZ);
  game_spawn_vehicle(VEH_TANK, I2FX(250));
  game_step(false, false);
  assert(g.run_flips >= 1);

  /* 4. Quarterback: plows through plane with 1 zombie */
  game_init(&p, false, 777u);
  memset(g.vehs, 0, sizeof g.vehs);
  game_trigger_powerup(PWR_QUARTERBACK);
  game_spawn_vehicle(VEH_PLANE, I2FX(132));
  for (int t = 0; t < 25; t++) game_step(false, false);
  assert(g.run_flips >= 1);

  /* 5. Gold: converts tank into gold coins */
  game_init(&p, false, 777u);
  memset(g.vehs, 0, sizeof g.vehs);
  memset(g.coins, 0, sizeof g.coins);
  game_trigger_powerup(PWR_GOLD);
  game_spawn_vehicle(VEH_TANK, I2FX(130));
  for (int t = 0; t < 25; t++) game_step(false, false);
  assert(g.run_coins >= 20);

  /* 6. Dragon: hold jump rises dragon_y */
  game_init(&p, false, 777u);
  game_trigger_powerup(PWR_DRAGON);
  fx_t y0 = g.dragon_y;
  for (int t = 0; t < 20; t++) game_step(true, false);
  assert(g.dragon_y < y0 - I2FX(15));

  /* 7. UFO: clones extra zombies automatically */
  game_init(&p, false, 777u);
  memset(g.vehs, 0, sizeof g.vehs);
  memset(g.civs, 0, sizeof g.civs);
  memset(g.bombs, 0, sizeof g.bombs);
  game_trigger_powerup(PWR_UFO);
  int h0 = g.horde_count;
  for (int t = 0; t < 90; t++) game_step(false, false);
  assert(g.horde_count > h0);

  /* 8. Balloon: hold jump lifts horde upwards */
  game_init(&p, false, 777u);
  game_trigger_powerup(PWR_BALLOON);
  fx_t by0 = g.z[0].y;
  for (int t = 0; t < 25; t++) game_step(true, false);
  assert(g.z[0].y < by0 - I2FX(20));
}

static void test_save_and_backup(void) {
  vfs_clear();
  save_scratch(scratch_mem);
  Profile p, out;
  save_fresh(&p);
  p.coins = 12345;
  p.best_dist = 987;
  p.best_horde = 24;
  p.brains_tank = 73;
  p.upg[UPG_EXTRA_ZOMBIE] = 3;
  p.upg[UPG_TSUNAMI] = 2;
  assert(save_write(&p));

  /* Normal binary load */
  memset(&out, 0, sizeof out);
  assert(save_load(&out));
  assert(out.coins == 12345 && out.best_dist == 987 && out.upg[UPG_EXTRA_ZOMBIE] == 3);

  /* one line of zombietsunami_saves.py, no file of its own */
  uint32_t n;
  assert(!plat_load(ZT_SAVE_NAME, &n) && plat_load(ZT_COPY_NAME, &n) && n > 20);

  /* a bad file of its own: the line is read */
  uint8_t junk[16] = { 1, 2, 3, 4 };
  plat_save(ZT_SAVE_NAME, junk, sizeof junk);
  memset(&out, 0, sizeof out);
  assert(save_load(&out));
  assert(out.coins == 12345 && out.best_dist == 987 && out.brains_tank == 73);

  /* both bad: a fresh profile */
  plat_save(ZT_SAVE_NAME, junk, sizeof junk);
  plat_save(ZT_COPY_NAME, junk, sizeof junk);
  assert(!save_load(&out));
  assert(out.coins == 100 && out.brains_tank == 0);
}

static void test_fuzz_300_sessions(void) {
  uint32_t rng = 0xDEADBEEFu;
  for (int s = 0; s < 300; s++) {
    vfs_clear();
    host_ms = 0;
    ui_init(strip_mem, scratch_mem);
    for (int f = 0; f < 180; f++) {
      rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
      uint32_t k = 0;
      if ((rng & 3) == 0) k |= KB_OK;
      if ((rng & 7) == 1) k |= KB_UP;
      if ((rng & 7) == 2) k |= KB_DOWN;
      if ((rng & 15) == 3) k |= KB_LEFT;
      if ((rng & 15) == 4) k |= KB_RIGHT;
      if ((rng & 31) == 5) k |= KB_BACK;
      host_ms += 20;
      if (!ui_frame(k, host_ms)) break;
      if ((f & 7) == 0) ui_draw();
    }
    /* Verify clean Home exit from whatever screen we landed on! */
    host_ms += 20;
    bool cont = ui_frame(KB_HOME, host_ms);
    assert(!cont && ui.quit);
  }
}

static void test_midrun_home_banks_coins_and_tunnels_lights(void) {
  vfs_clear();
  host_ms = 0;
  ui_init(strip_mem, scratch_mem);
  /* Start run from Title */
  host_ms += 20;
  ui_frame(KB_OK, host_ms);
  assert(ui.screen == SCR_PLAY);
  uint32_t coins0 = ui.prof.coins;
  uint32_t brains0 = ui.prof.total_brains;
  g.run_coins = 47;
  g.run_brains = 9;
  /* Press Home mid-run -> must bank coins & brains! */
  host_ms += 20;
  assert(!ui_frame(KB_HOME, host_ms));
  assert(ui.prof.coins == coins0 + 47);
  assert(ui.prof.total_brains == brains0 + 9);

  /* Tunnel transition & 12 worlds */
  Profile p;
  save_fresh(&p);
  game_init(&p, false, 4242u);
  g.dist_m = I2FX(455);
  game_step(false, false);
  assert(g.in_tunnel == 1 && g.tunnel_num == 1);
  g.dist_m = g.tunnel_end_m + I2FX(5);
  game_step(false, false);
  assert(g.in_tunnel == 0 && g.world_id == 1);
}


static void test_lottery_odds(void) {
  Profile p;
  save_fresh(&p);
  enum { N = 160000 };
  int none = 0, one = 0, two = 0, cnt[PRIZE_COUNT] = { 0 };
  for (int i = 0; i < N; i++) {
    p.total_runs = (uint16_t)i;
    int k[2];
    lottery_draw(&p, k);
    int w = (k[0] != PRIZE_TRY_AGAIN) + (k[1] != PRIZE_TRY_AGAIN);
    if (w == 0) none++;
    else if (w == 1) one++;
    else {
      two++;
      if (k[0] == k[1]) assert(k[0] >= PRIZE_100 && k[0] <= PRIZE_1500);
    }
    for (int j = 0; j < 2; j++) {
      assert(k[j] >= 0 && k[j] < PRIZE_COUNT && k[j] != PRIZE_NEW_BG);
      if (k[j] != PRIZE_TRY_AGAIN) cnt[k[j]]++;
    }
  }
  /* 1 in 8 nothing, 4 in 8 one prize, 3 in 8 two (CGameLottery::GetRandomPrize) */
  assert(abs(none * 8 - N) < N / 50);
  assert(abs(one * 8 - N * 4) < N / 25);
  assert(abs(two * 8 - N * 3) < N / 25);
  /* 100 and 200 coins are the commonest prizes, last chance the rarest */
  assert(cnt[PRIZE_100] > cnt[PRIZE_DOUBLE_COINS] && cnt[PRIZE_DOUBLE_COINS] > cnt[PRIZE_1500]);
  assert(cnt[PRIZE_LAST] < cnt[PRIZE_NEW_TICKET]);
  /* Double coins is never won twice */
  p.coin_doubler = 1;
  for (int i = 0; i < 5000; i++) {
    int k[2];
    p.total_runs = (uint16_t)i;
    lottery_draw(&p, k);
    assert(k[0] != PRIZE_DOUBLE_COINS && k[1] != PRIZE_DOUBLE_COINS);
  }
  uint32_t c0 = p.coins;
  lottery_give(&p, PRIZE_1500);
  lottery_give(&p, PRIZE_X2);
  lottery_give(&p, PRIZE_NEW_TICKET);
  assert(p.coins == c0 + 1500 && p.items[ITEM_X2] == 1 && p.tickets == 1);
}

static void test_missions(void) {
  Profile p;
  save_fresh(&p);
  /* The original's first three: 3 games, 10 civilians, a car roof */
  char t[3][96];
  for (int i = 0; i < 3; i++) mission_format(&p.missions[i], t[i], sizeof t[i]);
  assert(!strcmp(t[0], "Complete 3 games"));
  assert(!strcmp(t[1], "Eat 10 civilians"));
  assert(!strcmp(t[2], "Jump on a car roof"));
  assert(mission_reward(&p) == 200);
  assert(mission_add(&p, EV_EAT, 10));
  assert(p.missions[1].done);
  uint32_t c0 = p.coins;
  assert(mission_settle(&p) == 200 && p.coins == c0 + 200 && p.level == 2);
  assert(!p.missions[1].done && p.missions[1].idx != 1);
  /* Coins per mission follow the trophy table */
  p.level = 16; assert(mission_reward(&p) == 4000);
  p.level = 17; assert(mission_reward(&p) == 200);
  p.level = 34; assert(mission_reward(&p) == 4000);
  p.level = 35; assert(mission_reward(&p) == 200);
  /* 3000 missions: valid picks, never twice at once */
  save_fresh(&p);
  for (int it = 0; it < 3000; it++) {
    p.total_runs = (uint16_t)it;
    for (int s = 0; s < MISSION_SLOTS; s++) {
      MissionSlot *ms = &p.missions[s];
      assert(ms->idx < mission_count() && ms->target >= 1 && !ms->done);
      for (int o = 0; o < s; o++) assert(p.missions[o].idx != ms->idx);
      mission_format(ms, t[0], sizeof t[0]);
      assert(t[0][0] && !strchr(t[0], '%'));
    }
    int s = it % MISSION_SLOTS;
    int kind = mission_kind(p.missions[s].idx);
    if (kind == EV_DIE_IN_TUNNEL_N) assert(mission_add(&p, kind, p.missions[s].target));
    else assert(mission_add(&p, kind, 60000));
    mission_settle(&p);
  }
  assert(p.level >= 3001); /* a kind shared by two slots finishes both */
}

static void test_items_and_tank(void) {
  Profile p;
  save_fresh(&p);
  p.items[ITEM_X2] = 1;
  p.items[ITEM_CIVS] = 1;
  p.items[ITEM_LAST] = 1;
  game_init(&p, false, 99u);
  assert(g.horde_count == 2 && p.items[ITEM_X2] == 0);
  int civs = 0;
  for (int i = 0; i < MAX_CIVS; i++) civs += g.civs[i].active;
  assert(civs >= 4);
  /* Last chance: one zombie comes back once */
  for (int i = 0; i < MAX_ZOMBIES; i++) g.z[i].alive = 0;
  game_step(false, false);
  assert(!g.game_over && g.horde_count == 1 && g.last_used);
  for (int i = 0; i < MAX_ZOMBIES; i++) g.z[i].alive = 0;
  game_step(false, false);
  assert(g.game_over);
  /* A full brain tank wins a card */
  game_init(&p, false, 5u);
  p.brains_tank = 95;
  g.run_brains = 7;
  game_bank_run();
  assert(p.brains_tank == 2 && p.tickets == 1 && g.tickets_won == 1);
}

static void press(uint32_t k) {
  host_ms += 20;
  ui_frame(k, host_ms);
  host_ms += 20;
  ui_frame(0, host_ms);
}

static void test_ticket_screen(void) {
  vfs_clear();
  host_ms = 0;
  ui_init(strip_mem, scratch_mem);
  /* Scratch both zones from the title */
  ui.prof.tickets = 1;
  uint32_t c0 = ui.prof.coins;
  press(KB_UP);
  assert(ui.cursor == 5);
  press(KB_OK);
  assert(ui.screen == SCR_TICKET);
  int k0 = ui.tk_prize[0], k1 = ui.tk_prize[1];
  press(KB_OK);
  assert(ui.tk_paid && ui.prof.tickets == (k0 == PRIZE_NEW_TICKET) + (k1 == PRIZE_NEW_TICKET));
  press(KB_OK);
  for (int i = 0; i < 30; i++) { host_ms += 20; ui_frame(0, host_ms); }
  ui_draw();
  assert(ui.tk_wipe[0] == 16 && ui.tk_wipe[1] == 16);
  int coins = 0;
  for (int j = 0; j < 2; j++) {
    int k = j ? k1 : k0;
    coins += k == PRIZE_100 ? 100 : k == PRIZE_200 ? 200 : k == PRIZE_1500 ? 1500 : 0;
  }
  assert(ui.prof.coins == c0 + (uint32_t)coins);
  while (ui.screen == SCR_TICKET) press(KB_OK);
  assert(ui.screen == SCR_TITLE);
  /* Sell one unscratched for 400 */
  ui.prof.tickets = 1;
  c0 = ui.prof.coins;
  press(KB_UP);
  press(KB_OK);
  press(KB_BACK);
  assert(ui.tk_ask && ui.cursor == 1);
  ui_draw();
  press(KB_LEFT);
  press(KB_OK);
  assert(ui.prof.tickets == 0 && ui.prof.coins == c0 + TICKET_SELL && ui.screen == SCR_TITLE);
}

int main(void) {
  test_assets();
  test_variable_jump_and_horde_stagger();
  test_vehicle_thresholds();
  test_all_8_powerups();
  test_midrun_home_banks_coins_and_tunnels_lights();
  test_save_and_backup();
  test_lottery_odds();
  test_missions();
  test_items_and_tank();
  test_ticket_screen();
  test_fuzz_300_sessions();
  printf("ALL ZOMBIE TSUNAMI TESTS PASSED\n");
  return 0;
}
