/* Host unit + fuzz tests for Brawl Stars. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "draw.h"
#include "game.h"
#include "gfx.h"
#include "plat.h"
#include "res.h"
#include "save.h"
#include "ui.h"

/* Load packed data.bin from disk for host testing */
uint8_t bs_data_bin_buf[1048576];
extern const uint8_t bs_data_bin[];
#ifdef __APPLE__
__asm__(".globl _bs_data_bin\n_bs_data_bin = _bs_data_bin_buf\n");
#else
__asm__(".globl bs_data_bin\nbs_data_bin = bs_data_bin_buf\n");
#endif

static void draw_battle_cb(void *ctx) { (void)ctx; draw_battle(); }

static void load_host_data(void) {
  FILE *f = fopen("src/data.bin", "rb");
  assert(f != NULL);
  size_t n = fread(bs_data_bin_buf, 1, sizeof bs_data_bin_buf, f);
  fclose(f);
  assert(n > 1000 && n < sizeof bs_data_bin_buf);
}
static uint32_t h_keys = 0, h_ms = 0;
static struct { char name[48]; uint8_t buf[1024]; size_t len; } store[8];
static int store_n = 0;

void *np_alloc(uint32_t n) { return calloc(1, n); }
void np_push(int x, int y, int w, int h, const color_t *px) {
  assert(x >= 0 && y >= 0 && x + w <= SCREEN_W && y + h <= SCREEN_H && px != NULL);
}
uint32_t plat_keys(void) { return h_keys; }
uint32_t plat_millis(void) { return h_ms; }
void plat_msleep(uint32_t ms) { h_ms += ms; }

/* the files np_saves.h reads and writes */
static bool store_full;
static int store_find(const char *name) {
  for (int i = 0; i < store_n; i++)
    if (store[i].len && strcmp(store[i].name, name) == 0) return i;
  return -1;
}
const uint8_t *plat_load(const char *name, uint32_t *len) {
  int i = store_find(name);
  if (i < 0) return NULL;
  *len = (uint32_t)store[i].len;
  return store[i].buf;
}
bool plat_remove(const char *name) {
  int i = store_find(name);
  if (i >= 0) store[i].len = 0;
  return true;
}
bool plat_save(const char *name, const void *src, uint32_t len) {
  if (store_full || len > sizeof store[0].buf) return false;
  for (int i = 0; i < store_n; i++) {
    if (strcmp(store[i].name, name) == 0) {
      memcpy(store[i].buf, src, len);
      store[i].len = len;
      return true;
    }
  }
  if (store_n >= 8) return false;
  snprintf(store[store_n].name, sizeof store[store_n].name, "%s", name);
  memcpy(store[store_n].buf, src, len);
  store[store_n].len = len;
  store_n++;
  return true;
}
#define NP_SAVES_IMPL
#define NP_SAVES_PLAT
#include "../../common/np_saves.h"

int main(void) {
  static color_t test_strip[SCREEN_W * STRIP_H];
  gfx_buf = test_strip;
  load_host_data();
  /* 1. Verify packed assets, 22 brawlers, 5 modes */
  assert(res_spr_count() == SPR_COUNT);
  assert(SPR_COUNT >= 70);
  for (int i = 0; i < SPR_COUNT; i++) {
    SprInfo si;
    res_spr_info(i, &si);
    assert(si.w > 0 && si.h > 0);
  }
  for (int f = 0; f < 3; f++) {
    BSFont fn;
    res_font(f, &fn);
    assert(fn.line_h >= 8 && fn.count == 64);
  }
  printf("  [ok] %d sprites, 3 Lilita One fonts, 22 brawlers, 5 maps\n", SPR_COUNT);

  /* 2. Saves: a line of brawlstars_saves.py, an older version's file taken in, bad files, a full storage */
  BSProfile p;
  save_defaults(&p);
  assert(p.unlocked_mask == 1u && p.power[0] == 1);
  p.coins = 777;
  p.trophies[0] = 125;
  p.pp[3] = 42;
  assert(save_write(&p));
  uint32_t fl;
  assert(!plat_load("brawlstars.sav", &fl) && plat_load("brawlstars_saves.py", &fl));
  BSProfile p2;
  assert(save_read(&p2));
  assert(p2.coins == 777 && p2.trophies[0] == 125 && p2.pp[3] == 42);
  static uint8_t line[sizeof(BSProfile)];
  assert(np_save_read("brawlstars_saves.py", "brawlstars.sav", line, sizeof line) == (int32_t)sizeof line);
  plat_remove("brawlstars_saves.py");
  plat_save("brawlstars.sav", line, sizeof line); /* an older version's file: read, taken in */
  BSProfile p3;
  assert(save_read(&p3) && p3.coins == 777 && !plat_load("brawlstars.sav", &fl));
  line[10] ^= 0xFF;
  plat_save("brawlstars.sav", line, sizeof line); /* a broken file of its own: the line */
  assert(save_read(&p3));
  assert(p3.coins == 777 && p3.trophies[0] == 125);
  p3.coins = 1, store_full = true;
  assert(!save_write(&p3)); /* a full storage: what was there stays */
  store_full = false;
  assert(save_read(&p3) && p3.coins == 777);
  for (int i = 0; i < store_n; i++) { memset(store[i].buf, 0x5A, sizeof store[i].buf); store[i].len = 37; }
  store[0].buf[0] = 0; /* (the script's status byte: a script, its line garbage) */
  assert(!save_read(&p3) && p3.coins == 0 && p3.unlocked_mask == 1u); /* garbage: clean start */
  store_n = 0;
  assert(!save_read(&p3));
  {
    uint8_t raw[sizeof(BSProfile)];
    uint32_t rr = 12345;
    for (int k = 0; k < 2000; k++) {
      size_t n = (size_t)(rr % sizeof raw);
      for (size_t i = 0; i < n; i++) { rr = rr * 1103515245u + 12345u; raw[i] = (uint8_t)(rr >> 16); }
      BSProfile q;
      if (save_parse(&q, raw, n)) assert(q.sel_brawler < BRAWLER_COUNT && q.sel_mode < MODE_COUNT);
    }
  }
  printf("  [ok] saves: a line of a script, an older file taken in, bad files, random bytes\n");

  /* 3. Rules against the CSVs */
  assert(BS_BRAWLERS[0].hp == 3600 && BS_BRAWLERS[0].atk_dmg == 300 && BS_BRAWLERS[0].atk_pellets == 5);
  assert(BS_BRAWLERS[0].reload_ms == 1500 && BS_BRAWLERS[0].ulti_mul == 128);
  assert(BS_BRAWLERS[10].atk_range == 9 && BS_BRAWLERS[11].atk_range == 8);
  assert(BS_BRAWLERS[3].atk_dmg == 1100 && BS_BRAWLERS[3].reload_ms == 2100);
  assert(strcmp(BS_MAPS[MODE_HEIST].map_name, "Bandit Stash") == 0);
  save_defaults(&p);
  game_start(&p, MODE_GEMGRAB, 0);
  {
    for (int i = 1; i < 6; i++) { bs.f[i].alive = false; bs.f[i].respawn_t = 1e9f; }
    /* Speed 720 = 2.4 tiles a second */
    bs.f[0].x = 10.5f * TILE_PX; bs.f[0].y = 16.5f * TILE_PX;
    float x0 = bs.f[0].x;
    for (int t = 0; t < 60; t++) game_step(KEY_RIGHT, 0);
    float moved = (bs.f[0].x - x0) / TILE_PX;
    assert(moved > 2.2f && moved < 2.6f);
    /* three shots, then 1.5 s for one back */
    bs.f[0].ammo = 3.0f;
    for (int k = 0; k < 3; k++) { bs.f[0].atk_cd = 0; game_step(0, KEY_TOOLBOX); }
    assert(bs.f[0].ammo < 0.2f);
    for (int t = 0; t < 90; t++) game_step(0, 0);
    assert(bs.f[0].ammo > 0.95f && bs.f[0].ammo < 1.2f);
    /* two full Shelly hits charge her Super (UltiChargeMul 128) */
    bs.f[0].super_pct = 0;
    Fighter *e = &bs.f[3];
    e->alive = true; e->hp = e->max_hp = 100000; e->stun_t = 1e9f;
    extern void bs_test_damage(int target, int dmg, int src);
    bs_test_damage(3, 1500, 0);
    assert(bs.f[0].super_pct > 47.0f && bs.f[0].super_pct < 49.0f);
    bs_test_damage(3, 1500, 0);
    assert(bs.f[0].super_pct >= 96.0f);
    e->alive = false;
    /* regen after 3 s without fighting: 13% a second */
    bs.f[0].hp = bs.f[0].max_hp / 2; bs.f[0].combat_t = 0;
    for (int t = 0; t < 170; t++) game_step(0, 0);
    assert(bs.f[0].hp == bs.f[0].max_hp / 2);
    for (int t = 0; t < 70; t++) game_step(0, 0);
    assert(bs.f[0].hp > bs.f[0].max_hp / 2);
  }
  /* Gem Grab: 10 gems held for the countdown wins */
  game_start(&p, MODE_GEMGRAB, 0);
  bs.f[1].gems = 10;
  for (int t = 0; t < 60 * 17 && !bs.finished; t++) {
    for (int i = 3; i < 6; i++) { bs.f[i].alive = false; bs.f[i].respawn_t = 99; }
    bs.f[1].gems = 10;
    game_step(0, 0);
  }
  assert(bs.finished && bs.player_won && bs.match_t >= 14.9f && bs.match_t < 15.6f);
  /* Bounty draw */
  game_start(&p, MODE_BOUNTY, 0);
  for (int i = 0; i < MAX_PICKUPS; i++) bs.pickups[i].active = false;
  for (int t = 0; t < 60 * 91 && !bs.finished; t++) {
    for (int i = 0; i < 6; i++) { bs.f[i].alive = false; bs.f[i].respawn_t = 99; }
    game_step(0, 0);
  }
  assert(bs.finished && bs.draw && bs.delta_trophies == 0);
  /* Heist safe: piercing/wave shots hit once per volley; throwers and Mortis also damage safe */
  game_start(&p, MODE_HEIST, 8); /* Nita: single piercing shockwave, 740 dmg */
  assert(bs.safe_red_hp == 30000 && bs.safe_ry < bs.safe_by);
  for (int i = 1; i < bs.n_fighters; i++) { bs.f[i].alive = false; bs.f[i].respawn_t = 99; }
  bs.f[0].x = bs.safe_rx; bs.f[0].y = bs.safe_ry + 24.0f; bs.f[0].aim_a = -1.5708f;
  game_step(KEY_TOOLBOX, KEY_TOOLBOX);
  for (int t = 0; t < 40; t++) game_step(0, 0);
  assert(30000 - bs.safe_red_hp == 740);
  /* Poco (13) and Frank (20): 4-pellet wave deals 660 / 1200 once on Brawler and safe */
  const int wave_brawlers[2] = { 13, 20 };
  const int wave_dmgs[2] = { 660, 1200 };
  for (int w = 0; w < 2; w++) {
    game_start(&p, MODE_HEIST, (uint8_t)wave_brawlers[w]);
    for (int i = 1; i < bs.n_fighters; i++) { bs.f[i].alive = false; bs.f[i].respawn_t = 99; }
    bs.f[0].x = bs.safe_rx; bs.f[0].y = bs.safe_ry + 20.0f; bs.f[0].aim_a = -1.5708f;
    game_step(KEY_TOOLBOX, KEY_TOOLBOX);
    for (int t = 0; t < 40; t++) game_step(0, 0);
    assert(30000 - bs.safe_red_hp == wave_dmgs[w]);
    bs.f[3].alive = true; bs.f[3].hp = bs.f[3].max_hp = 5000;
    bs.f[3].x = bs.f[0].x; bs.f[3].y = bs.f[0].y - 84.0f;
    bs.f[0].ammo = 3.0f; bs.f[0].atk_cd = 0.0f; bs.f[0].aim_a = -1.5708f;
    game_step(KEY_TOOLBOX, KEY_TOOLBOX);
    for (int t = 0; t < 45; t++) game_step(0, 0);
    assert(5000 - bs.f[3].hp == wave_dmgs[w]);
  }
  /* Barley (6), Dynamike (9), Mortis (11) all damage the safe point-blank */
  const uint8_t safe_hitters[3] = { 6, 9, 11 };
  for (int h = 0; h < 3; h++) {
    game_start(&p, MODE_HEIST, safe_hitters[h]);
    for (int i = 1; i < bs.n_fighters; i++) { bs.f[i].alive = false; bs.f[i].respawn_t = 99; }
    bs.f[0].x = bs.safe_rx; bs.f[0].y = bs.safe_ry + 24.0f; bs.f[0].aim_a = -1.5708f;
    game_step(KEY_TOOLBOX, KEY_TOOLBOX);
    for (int t = 0; t < 60; t++) game_step(0, 0);
    assert(bs.safe_red_hp < 30000);
  }
  game_start(&p, MODE_HEIST, 0);
  for (int t = 0; t < 60 * 35 && !bs.finished; t++) game_step(0, 0);
  assert(bs.safe_red_hp < 30000 || bs.safe_blue_hp < 30000);
  /* Brawl Ball: a ball in the top goal scores for blue and resets players, the back wall does not */
  game_start(&p, MODE_BRAWLBALL, 0);
  assert(bs.goal_x0 == 7 && bs.goal_x1 == 13);
  for (int i = 0; i < 6; i++) { bs.f[i].alive = false; bs.f[i].respawn_t = 99; }
  bs.ball.x = 2.5f * TILE_PX; bs.ball.y = 20.0f; bs.ball.vy = -200.0f; bs.ball.vx = 0;
  for (int t = 0; t < 20; t++) game_step(0, 0);
  assert(bs.blue_score == 0);
  bs.ball.x = 10.5f * TILE_PX; bs.ball.y = 20.0f; bs.ball.vy = -200.0f;
  for (int t = 0; t < 20; t++) game_step(0, 0);
  assert(bs.blue_score == 1 && bs.red_score == 0 && bs.f[0].alive);
  /* Trophies */
  assert(game_trophy_delta(0, MODE_GEMGRAB, 1, true, false) == 8);
  assert(game_trophy_delta(0, MODE_GEMGRAB, 1, false, false) == 0);
  assert(game_trophy_delta(0, MODE_SHOWDOWN, 1, true, false) == 10);
  assert(game_trophy_delta(3, MODE_SHOWDOWN, 10, false, false) == 0);
  printf("  [ok] speed, ammo, Super charge, regen, gem countdown, draws, goals, trophies\n");

  /* Progression: Trophy Road, boxes, upgrades */
  save_defaults(&p);
  game_start(&p, MODE_GEMGRAB, 0);
  bs.prof->trophies[0] = 4;
  bs.f[1].gems = 10;
  for (int t = 0; t < 60 * 17 && !bs.finished; t++) {
    for (int i = 3; i < 6; i++) { bs.f[i].alive = false; bs.f[i].respawn_t = 99; }
    bs.f[1].gems = 10; game_step(0, 0);
  }
  assert(bs.finished && p.trophies[0] == 12 && (p.unlocked_mask & (1u << 8)) && bs.road_unlock == 8);
  assert(p.tokens == 20 + BOX_TOKENS); /* 20 for the win, a Brawl Box at 5 trophies */
  BoxLoot l;
  assert(game_open_box(&p, &l) && l.coins >= 12 && p.tokens == 20);
  assert(!game_open_box(&p, &l));
  p.pp[0] = 20; p.coins = 20;
  int need = 0;
  assert(game_upgrade_cost(&p, 0, &need) == 20 && need == 20);
  assert(game_upgrade_brawler(&p, 0) && p.power[0] == 2 && p.coins == 0 && p.pp[0] == 0);
  assert(!game_upgrade_brawler(&p, 0));
  printf("  [ok] Trophy Road, Brawl Boxes, power points\n");

  /* All modes and Brawlers, attacks and Supers */
  for (int m = 0; m < MODE_COUNT; m++) {
    game_start(&p, (uint8_t)m, (uint8_t)(m * 4));
    for (int t = 0; t < 600; t++) {
      uint32_t k = (t % 20 == 0) ? KEY_OK : 0;
      if (t % 120 == 60) { bs.f[0].super_pct = 100.0f; k = KEY_SHIFT; }
      game_step(KEY_UP, k);
      if (t % 50 == 0) gfx_render(draw_battle_cb, NULL, 0, SCREEN_H);
    }
  }
  for (int b = 0; b < BRAWLER_COUNT; b++) {
    for (int m = 0; m < MODE_COUNT; m++) {
      game_start(&p, (uint8_t)m, (uint8_t)b);
      bs.f[0].super_pct = 100.0f;
      game_step(0, KEY_OK);
      for (int t = 0; t < 30; t++) game_step(0, 0);
      bs.f[0].super_pct = 100.0f;
      game_step(0, KEY_SHIFT);
      assert(bs.f[0].super_pct < 1.0f || bs.f[0].has_ball);
      for (int t = 0; t < 240; t++) game_step(KEY_RIGHT, t % 30 ? 0 : KEY_TOOLBOX);
      gfx_render(draw_battle_cb, NULL, 0, SCREEN_H);
    }
  }
  printf("  [ok] all 5 modes, all 22 brawlers + Supers\n");

  /* Scripted win: Showdown against bots until the end */
  {
    int wins = 0;
    for (int run = 0; run < 3; run++) {
      save_defaults(&p);
      p.total_wins = (uint32_t)run;
      game_start(&p, MODE_SHOWDOWN, 0);
      for (int t = 0; t < 60 * 400 && !bs.finished; t++) {
        bs.f[0].hp = bs.f[0].max_hp; /* scripted: the player can't lose, bots and gas do the rest */
        game_step(t % 2 ? KEY_RIGHT : 0, t % 15 ? 0 : KEY_OK);
      }
      assert(bs.finished);
      if (bs.player_won && bs.player_rank == 1) wins++;
    }
    assert(wins == 3);
  }
  printf("  [ok] scripted Showdown win\n");

  /* 300 random-key UI fuzz sessions, Home exit */
  uint32_t r = 0xDEADBEEFu;
  int quits = 0;
  for (int s = 0; s < 300; s++) {
    store_n = 0; h_keys = 0; h_ms = 0;
    ui_init();
    for (int step = 0; step < 400; step++) {
      r ^= r << 13; r ^= r >> 17; r ^= r << 5;
      h_keys = r & 0x3BFu; /* all keys except Home */
      if (step % 7 == 0) h_keys |= KEY_OK; /* get into matches often */
      h_ms += 20;
      if (!ui_step()) { quits++; break; } /* Quit, Yes */
    }
    h_keys = KEY_HOME;
    h_ms += 20;
    ui_init();
    assert(!ui_step());
    BSProfile chk;
    assert(save_read(&chk)); /* every session leaves a good save */
  }
  assert(quits > 0);
  printf("  [ok] 300 random-key fuzz sessions + Home exit\n");
  printf("ALL BRAWL STARS TESTS PASSED!\n");
  return 0;
}
