/* Core 60 Hz Zombie Tsunami simulation engine, in 24.8 fixed point. */
#include <stdio.h>
#include <string.h>
#include "data.h"
#include "game.h"

Game g;

/* Screen-scale product: both operands small enough for 32 bits */
#define FM(a, b) (((a) * (b)) >> 8)
#define FABS(a) ((a) < 0 ? -(a) : (a))
#define GY I2FX(GROUND_Y)

/* 64-entry sine table ([-127..127]) */
static const int8_t SIN64[64] = {
    0,  12,  25,  37,  49,  60,  71,  81,  90,  98, 106, 112, 117, 122, 125, 126,
  127, 126, 125, 122, 117, 112, 106,  98,  90,  81,  71,  60,  49,  37,  25,  12,
    0, -12, -25, -37, -49, -60, -71, -81, -90, -98,-106,-112,-117,-122,-125,-126,
 -127,-126,-125,-122,-117,-112,-106, -98, -90, -81, -71, -60, -49, -37, -25, -12,
};

static inline fx_t fast_sin(int phase64) { return (fx_t)SIN64[phase64 & 63] * 2; }

static uint32_t grng(void) {
  g.rng ^= g.rng << 13;
  g.rng ^= g.rng >> 17;
  g.rng ^= g.rng << 5;
  return g.rng;
}

static int grng_range(int lo, int hi) {
  if (hi <= lo) return lo;
  return lo + (int)(grng() % (uint32_t)(hi - lo + 1));
}

const char *pwr_name(uint8_t pwr) {
  static const char *const N[PWR_COUNT] = {
    "", "TSUNAMI!", "NINJA!", "GIANTZ!", "QUARTERBACK!",
    "GOLD!", "DRAGON!", "U.F.O.!", "BALLOON!",
  };
  return (pwr < PWR_COUNT) ? N[pwr] : "";
}

const char *world_name(uint8_t wid) {
  static const char *const W[BG_WORLD_COUNT] = {
    "PARIS", "EGYPT", "SAN FRANCISCO", "NEW YORK",
    "BEACH", "GRAND CANYON", "HONG KONG", "JUNGLE",
    "LOS ANGELES", "MEXICO", "EASTER ISLAND", "THE MOON",
  };
  return W[wid % BG_WORLD_COUNT];
}

static void show_banner(const char *msg, uint16_t col, uint8_t dur) {
  snprintf(g.banner, sizeof g.banner, "%s", msg);
  g.banner_col = col;
  g.banner_t = dur;
}

static void spawn_fx(uint8_t kind, fx_t x, fx_t y, fx_t vx, fx_t vy, uint8_t dur, const char *txt) {
  for (int i = 0; i < MAX_FX; i++) {
    if (!g.fx[i].active) {
      g.fx[i].active = 1;
      g.fx[i].kind = kind;
      g.fx[i].x = x;
      g.fx[i].y = y;
      g.fx[i].vx = vx;
      g.fx[i].vy = vy;
      g.fx[i].t = dur;
      g.fx[i].max_t = dur;
      if (txt) snprintf(g.fx[i].text, sizeof g.fx[i].text, "%s", txt);
      else g.fx[i].text[0] = 0;
      return;
    }
  }
}

/* ------------------------------------------------------------------ Missions */
static void mev(int kind, int v) {
  if (g.demo_mode || !g.prof) return;
  if (mission_add(g.prof, kind, v)) show_banner("MISSION COMPLETE!", 0xFFE0, 110);
}

/* ------------------------------------------------------------------ Spawners */
static void add_road_seg(fx_t x0, fx_t x1) {
  for (int i = 0; i < MAX_SEGS; i++) {
    if (g.segs[i].x1 <= g.segs[i].x0) {
      g.segs[i].x0 = x0;
      g.segs[i].x1 = x1;
      return;
    }
  }
  int best = 0;
  for (int i = 1; i < MAX_SEGS; i++) {
    if (g.segs[i].x1 < g.segs[best].x1) best = i;
  }
  g.segs[best].x0 = x0;
  g.segs[best].x1 = x1;
}

static void spawn_platform(fx_t x, fx_t y, fx_t w) {
  for (int i = 0; i < MAX_PLATS; i++) {
    if (g.plats[i].w <= 0) {
      g.plats[i].x = x;
      g.plats[i].y = y;
      g.plats[i].w = w;
      return;
    }
  }
}

static void spawn_civ(fx_t x, fx_t y) {
  for (int i = 0; i < MAX_CIVS; i++) {
    if (!g.civs[i].active) {
      g.civs[i].active = 1;
      g.civs[i].x = x;
      g.civs[i].y = y;
      g.civs[i].vy = 0;
      g.civs[i].variant = (uint8_t)(grng() & 3);
      g.civs[i].panic_t = (uint8_t)(grng() & 63);
      return;
    }
  }
}

static void spawn_bomb(fx_t x, fx_t y, uint8_t parachute) {
  for (int i = 0; i < MAX_BOMBS; i++) {
    if (!g.bombs[i].active) {
      g.bombs[i].active = 1;
      g.bombs[i].x = x;
      g.bombs[i].y = y;
      g.bombs[i].base_y = y;
      g.bombs[i].parachute = parachute;
      g.bombs[i].phase = (uint8_t)(grng() & 63);
      return;
    }
  }
}

static void spawn_coin_raw(fx_t x, fx_t y, uint8_t gid) {
  for (int i = 0; i < MAX_COINS; i++) {
    if (!g.coins[i].active) {
      g.coins[i].active = 1;
      g.coins[i].x = x;
      g.coins[i].y = y;
      g.coins[i].group_id = gid;
      return;
    }
  }
}

static void spawn_coin_arc(fx_t x, fx_t base_y, int count, int arc_h) {
  uint8_t gid = g.next_group_id & 15;
  g.next_group_id++;
  g.group_total[gid] = (uint8_t)count;
  g.group_got[gid] = 0;
  int n1 = count > 1 ? count - 1 : 1;
  for (int i = 0; i < count; i++) {
    /* 4 t (1 - t) h with t = i / (count - 1), a mid coin for one */
    fx_t dy = (count > 1) ? I2FX(4 * i * (n1 - i) * arc_h) / (n1 * n1) : I2FX(arc_h);
    spawn_coin_raw(x + I2FX(i * 16), base_y - dy, gid);
  }
}

static void spawn_zbox(fx_t x, fx_t y, uint8_t forced) {
  for (int i = 0; i < MAX_ZBOXES; i++) {
    if (!g.zboxes[i].active) {
      g.zboxes[i].active = 1;
      g.zboxes[i].x = x;
      g.zboxes[i].y = y;
      g.zboxes[i].forced_pwr = forced;
      return;
    }
  }
}

static void spawn_traffic_light(fx_t x) {
  for (int i = 0; i < MAX_LIGHTS; i++) {
    if (!g.lights[i].active) {
      g.lights[i].active = 1;
      g.lights[i].x = x;
      g.lights[i].y = I2FX(GROUND_Y - 38);
      g.lights[i].green = 0;
      return;
    }
  }
}

void game_spawn_vehicle(uint8_t kind, fx_t x) {
  for (int i = 0; i < MAX_VEHICLES; i++) {
    if (!g.vehs[i].active) {
      Vehicle *v = &g.vehs[i];
      memset(v, 0, sizeof *v);
      v->active = 1;
      v->kind = kind;
      v->x = x;
      v->y = GY;
      switch (kind) {
        case VEH_CAR:
          v->req = 4; v->surv = 1; v->w = 38; v->h = 26;
          v->sub_spr = (uint8_t)(grng() % 3); /* taxi / white / police */
          break;
        case VEH_BUS:
          v->req = 8; v->surv = 2; v->w = 70; v->h = 38;
          break;
        case VEH_TANK:
          v->req = 12; v->surv = 3; v->w = 60; v->h = 32;
          break;
        case VEH_PLANE:
          v->req = 16; v->surv = 4; v->w = 78; v->h = 38;
          break;
        case VEH_HELI:
          /* Flying helicopter hazard: avoid or duck/touch underside */
          v->req = 99; v->surv = 0; v->w = 60; v->h = 26;
          v->y = I2FX(GROUND_Y - 36);
          v->vx = FX(-1.25);
          break;
        case VEH_ONCOMING:
          v->req = 99; v->surv = 0; v->w = 38; v->h = 26;
          v->sub_spr = (uint8_t)(grng() % 3);
          v->x = I2FX(360);
          v->warn_t = 54; /* ~0.9 s flashing '!' warning */
          v->vx = FX(-3.8);
          break;
      }
      /* Coin cars item: 20% of moving vehicles are coins */
      if ((kind == VEH_HELI || kind == VEH_ONCOMING) && g.item_on[ITEM_COINCAR] && grng_range(0, 99) < 20) v->coin = 1;
      return;
    }
  }
}

void game_add_zombie(fx_t x, fx_t y) {
  g.horde_count++;
  if (g.horde_count > g.peak_horde) g.peak_horde = g.horde_count;
  mev(EV_HORDE, g.horde_count);

  for (int i = 0; i < MAX_ZOMBIES; i++) {
    if (!g.z[i].alive) {
      Zombie *z = &g.z[i];
      memset(z, 0, sizeof *z);
      z->alive = 1;
      z->x = x;
      z->y = y;
      z->vy = FX(-2.2);
      z->variant = (uint8_t)(grng() & 1);
      z->anim = (uint8_t)(grng() & 31);
      z->last_jump_id = g.jump_seq;
      return;
    }
  }
}

static void kill_zombie_slot(int idx, uint8_t cause) {
  if (!g.z[idx].alive) return;
  g.z[idx].alive = 0;
  g.death_cause = cause;
  if (g.horde_count > 0) g.horde_count--;
  /* If reserve zombies exist beyond MAX_ZOMBIES, bring one in */
  int vis = 0;
  for (int i = 0; i < MAX_ZOMBIES; i++) if (g.z[i].alive) vis++;
  if (g.horde_count > vis) {
    fx_t sx = I2FX(86), sy = GY;
    for (int i = 0; i < MAX_ZOMBIES; i++) {
      if (g.z[i].alive) { sx = g.z[i].x - I2FX(8); sy = g.z[i].y; break; }
    }
    Zombie *z = &g.z[idx];
    memset(z, 0, sizeof *z);
    z->alive = 1;
    z->x = sx;
    z->y = sy;
    z->variant = (uint8_t)(grng() & 1);
    z->anim = (uint8_t)(grng() & 31);
    z->last_jump_id = g.jump_seq;
  }
}

static void collect_coin(int amount, bool from_gold) {
  int mult = (!g.demo_mode && g.prof && g.prof->coin_doubler) ? 2 : 1;
  int tot = amount * mult;
  g.run_coins += tot;
  mev(EV_COINS, tot);
  if (from_gold) mev(EV_GOLD_COINS, tot);
}

static void infect_civilian(fx_t x, fx_t y) {
  g.run_brains++;
  game_add_zombie(x, y);
  mev(EV_EAT, 1);
  mev(EV_BRAINS, g.run_brains);
  spawn_fx(2, x, y - I2FX(24), 0, FX(-0.7), 24, "+1");
}

static void gold_convert(fx_t x, fx_t y, int base_coins) {
  int bonus = (g.prof ? g.prof->upg[UPG_GOLD] * 3 : 0);
  int n = base_coins + bonus;
  collect_coin(n, true);
  int drop = n > 6 ? 6 : n;
  for (int i = 0; i < drop; i++) {
    spawn_coin_raw(x + I2FX((i - drop / 2) * 10), y - I2FX(16 + (i & 1) * 10), 255);
  }
  char buf[16];
  snprintf(buf, sizeof buf, "+%dG", n);
  spawn_fx(2, x, y - I2FX(28), 0, FX(-0.8), 28, buf);
}

/* Coin bombs and coin cars become a row of coins (the original's starter patterns) */
static void coin_row(fx_t x, fx_t y, int n) {
  for (int i = 0; i < n; i++) spawn_coin_raw(x + I2FX((i - n / 2) * 14), y, 255);
  spawn_fx(4, x, y, 0, 0, 14, NULL);
}

static void flip_vehicle(Vehicle *v, bool smash_power) {
  if (v->flipped) return;
  v->flipped = 1;
  v->vx = smash_power ? FX(4.2) : FX(2.6);
  v->vy = FX(-5.4);
  g.shake_t = 10;
  g.run_flips++;
  mev(EV_FLIP, 1);
  if (v->kind == VEH_BUS) mev(EV_FLIP_BUS, 1);
  if (v->kind == VEH_TANK) mev(EV_FLIP_TANK, 1);
  if (g.pwr == PWR_QUARTERBACK && g.prof && g.prof->upg[UPG_QUARTERBACK] > 0) collect_coin(g.prof->upg[UPG_QUARTERBACK] * 2, false);
  if (g.pwr == PWR_GIANTZ) { mev(EV_GIANTZ, 1); mev(EV_GIANTZ_VEH, 1); }
  if (g.pwr == PWR_TSUNAMI) { mev(EV_TSUNAMI, 1); mev(EV_TSUNAMI_VEH, 1); }

  spawn_fx(0, v->x, v->y - I2FX(16), 0, 0, 18, NULL);
  if (g.pwr == PWR_NINJA) spawn_fx(1, v->x, v->y - I2FX(18), FX(0.5), 0, 14, NULL);

  if (g.pwr == PWR_GOLD) {
    int val = (v->kind == VEH_CAR) ? 8 : (v->kind == VEH_BUS) ? 14 : (v->kind == VEH_TANK) ? 20 : 28;
    gold_convert(v->x, v->y, val);
    v->active = 0;
    return;
  }

  /* Release survivors directly into the horde */
  for (int s = 0; s < v->surv; s++) {
    infect_civilian(v->x + I2FX(s * 8 - 6), v->y - I2FX(6));
  }
}

void game_trigger_powerup(uint8_t pwr) {
  if (pwr == PWR_NONE || pwr >= PWR_COUNT) return;
  g.pwr = pwr;
  int extra_global = g.prof ? g.prof->upg[UPG_BONUS_TIME] : 0;
  int upg_idx = UPG_TSUNAMI + (pwr - 1);
  int extra_self = (g.prof && upg_idx < UPG_COUNT) ? g.prof->upg[upg_idx] : 0;
  /* 8 s + 1.5 s a level, +10 s with the scratch card item */
  int item_extra = g.item_on[ITEM_BONUS10] ? 600 : 0;
  uint16_t dur = (uint16_t)(480 + (extra_global + extra_self) * 90 + item_extra);
  g.pwr_t = dur;
  g.pwr_max = dur;
  g.run_bonuses++;
  g.ufo_cd = 60;
  g.ufo_beam_t = 0;
  g.wave_y = GY;
  g.dragon_y = I2FX(GROUND_Y - 38);
  g.dragon_vy = 0;
  g.dragon_sec_acc = 0;
  g.balloon_low = 0;

  for (int i = 0; i < MAX_ZOMBIES; i++) {
    if (g.z[i].alive) {
      if (g.z[i].y > GY) g.z[i].y = GY;
      g.z[i].double_used = 0;
    }
  }
  show_banner(pwr_name(pwr), 0x07FF, 85);
  mev(EV_BONUS, 1);
  if (pwr == PWR_DRAGON) mev(EV_DRAGON_SIZE, g.horde_count);
}

/* ------------------------------------------------------------------ Procedural Street Chunks */
static void generate_next_road(void) {
  while (g.next_seg_x < I2FX(480)) {
    int seg_len = grng_range(190, 340);
    if (g.chunk_idx < 2) seg_len = 360;
    fx_t x0 = g.next_seg_x;
    fx_t x1 = x0 + I2FX(seg_len);
    add_road_seg(x0, x1);

    g.chunk_idx++;
    if (g.chunk_idx >= 2) {
      fx_t cursor = x0 + I2FX(46);
      while (cursor < x1 - I2FX(56)) {
        int roll = grng_range(0, 99);
        if (roll < 20) {
          /* Civilian(s) + coin arc + occasional traffic light */
          spawn_civ(cursor, GY);
          if (grng_range(0, 99) < 40 && cursor + I2FX(34) < x1 - I2FX(40)) spawn_civ(cursor + I2FX(26), GY);
          if (!g.in_tunnel && grng_range(0, 99) < 55) spawn_traffic_light(cursor + I2FX(44));
          spawn_coin_arc(cursor - I2FX(10), I2FX(GROUND_Y - 26), 5, 22);
          cursor += I2FX(96);
        } else if (roll < 48) {
          /* Vehicle, scaling with distance */
          uint8_t vk = VEH_CAR;
          int d = FX2I(g.dist_m);
          int vr = grng_range(0, 99);
          if (d > 420 && vr < 16) vk = VEH_PLANE;
          else if (!g.in_tunnel && d > 260 && vr < 26) vk = VEH_HELI;
          else if (d > 200 && vr < 42) vk = VEH_TANK;
          else if (d > 85 && vr < 65) vk = VEH_BUS;
          if (cursor + I2FX(86) < x1 - I2FX(36)) {
            if (!g.in_tunnel && vk == VEH_CAR && grng_range(0, 99) < 35) spawn_traffic_light(cursor - I2FX(10));
            game_spawn_vehicle(vk, cursor + I2FX(32));
            spawn_coin_arc(cursor + I2FX(6), I2FX(GROUND_Y - 56), 5, 18);
            cursor += I2FX(vk == VEH_CAR ? 105 : 132);
          } else {
            cursor += I2FX(64);
          }
        } else if (roll < 64) {
          /* Rooftop platform with civilians, coins or a Z-Box */
          int pw = grng_range(88, 132);
          fx_t py = I2FX(grng_range(134, 146));
          if (cursor + I2FX(pw) < x1 - I2FX(24)) {
            spawn_platform(cursor, py, I2FX(pw));
            spawn_coin_arc(cursor + I2FX(12), py - I2FX(14), 5, 10);
            if (grng_range(0, 99) < 55) spawn_civ(cursor + I2FX(pw / 2), py);
            if (grng_range(0, 99) < 38) spawn_zbox(cursor + I2FX(pw * 72 / 100), py - I2FX(16), 0);
            if (grng_range(0, 99) < 50) spawn_bomb(cursor + I2FX(pw * 45 / 100), GY, 0);
            else spawn_civ(cursor + I2FX(pw * 4 / 10), GY);
            cursor += I2FX(pw + 56);
          } else {
            cursor += I2FX(64);
          }
        } else if (roll < 78) {
          /* Ground or parachute bomb + coin jump arc over it */
          uint8_t para = (g.dist_m > I2FX(120) && grng_range(0, 99) < 42) ? 1 : 0;
          spawn_bomb(cursor + I2FX(16), para ? I2FX(grng_range(128, 152)) : GY, para);
          spawn_coin_arc(cursor - I2FX(12), I2FX(GROUND_Y - 38), 5, 24);
          cursor += I2FX(88);
        } else if (roll < 90) {
          spawn_zbox(cursor + I2FX(16), I2FX((grng() & 1) ? GROUND_Y - 22 : GROUND_Y - 56), 0);
          cursor += I2FX(84);
        } else {
          /* Oncoming speeding car with '!' warning */
          if (!g.demo_mode && g.dist_m > I2FX(75)) game_spawn_vehicle(VEH_ONCOMING, I2FX(360));
          else spawn_civ(cursor, GY);
          cursor += I2FX(88);
        }
      }
    } else if (g.chunk_idx == 1) {
      /* Friendly intro chunk */
      spawn_civ(I2FX(215), GY);
      spawn_coin_arc(I2FX(255), I2FX(GROUND_Y - 24), 5, 18);
      spawn_traffic_light(I2FX(312));
      spawn_civ(I2FX(340), GY);
      if (!g.demo_mode) spawn_zbox(I2FX(405), I2FX(GROUND_Y - 24), 0);
    }

    /* Street pit, always within jump reach */
    int max_gap = 52 + FX2I(g.speed * 11);
    if (max_gap > 92) max_gap = 92;
    int gap = (g.chunk_idx < 2) ? 54 : grng_range(48, max_gap);
    spawn_coin_arc(x1 - I2FX(4), I2FX(GROUND_Y - 26), 4, 28);
    g.next_seg_x = x1 + I2FX(gap);
  }
}

/* ------------------------------------------------------------------ Init */
void game_init(Profile *prof, bool demo, uint32_t seed) {
  memset(&g, 0, sizeof g);
  g.prof = prof;
  g.demo_mode = demo;
  g.rng = seed ? seed : 0x20AB1E55u;
  g.speed = FX(2.40);
  g.quake_cd = 900;
  g.active_jump_idx = -1;
  g.next_tunnel_m = I2FX(450);

  add_road_seg(I2FX(-60), I2FX(440));
  g.next_seg_x = I2FX(492);

  /* Scratch card items: one of each is used in this game */
  if (!demo && prof) {
    for (int k = 0; k < ITEM_COUNT; k++) {
      if (prof->items[k]) { prof->items[k]--; g.item_on[k] = 1; }
    }
    for (int s = 0; s < MISSION_SLOTS; s++) {
      MissionSlot *ms = &prof->missions[s];
      if (!ms->done && mission_one_game(ms->idx)) ms->prog = 0;
    }
  }

  int start_n = demo ? 6 : (1 + (prof ? prof->upg[UPG_EXTRA_ZOMBIE] : 0));
  if (g.item_on[ITEM_X2]) start_n *= 2;
  if (start_n < 1) start_n = 1;
  if (start_n > 10) start_n = 10;

  for (int i = 0; i < start_n; i++) {
    Zombie *z = &g.z[i];
    z->alive = 1;
    z->x = I2FX(106 - i * 11);
    z->y = GY;
    z->on_ground = 1;
    z->variant = (uint8_t)(i & 1);
    z->anim = (uint8_t)((i * 5) & 31);
  }
  g.horde_count = start_n;
  g.peak_horde = start_n;
  generate_next_road();
  /* Pack of civilians: 4 at the start, 20 apart */
  if (g.item_on[ITEM_CIVS]) {
    for (int i = 0; i < 4; i++) spawn_civ(I2FX(150 + i * 20), GY);
  }
}

/* ------------------------------------------------------------------ Ground / Roof Support Query */
enum { SUP_ROAD = 0, SUP_PLAT, SUP_CAR, SUP_BUS, SUP_VEH };

static bool find_support(fx_t x, fx_t prev_y, fx_t cur_y, fx_t *out_y, int *what) {
  fx_t best_y = I2FX(9999);
  bool hit = false;

  if (prev_y <= GY + I2FX(4) && cur_y >= GY) {
    for (int i = 0; i < MAX_SEGS; i++) {
      if (g.segs[i].x1 > g.segs[i].x0 && x >= g.segs[i].x0 - I2FX(4) && x <= g.segs[i].x1 + I2FX(4)) {
        best_y = GY;
        *what = SUP_ROAD;
        hit = true;
        break;
      }
    }
  }
  for (int i = 0; i < MAX_PLATS; i++) {
    Platform *p = &g.plats[i];
    if (p->w <= 0) continue;
    if (x >= p->x - I2FX(4) && x <= p->x + p->w + I2FX(4)) {
      if (prev_y <= p->y + I2FX(5) && cur_y >= p->y && p->y < best_y) {
        best_y = p->y;
        *what = SUP_PLAT;
        hit = true;
      }
    }
  }
  for (int i = 0; i < MAX_VEHICLES; i++) {
    Vehicle *v = &g.vehs[i];
    if (!v->active || v->flipped || v->warn_t > 0 || v->kind == VEH_ONCOMING || v->kind == VEH_HELI) continue;
    fx_t hw = I2FX(v->w) / 2;
    fx_t roof_y = v->y - I2FX(v->h);
    if (x >= v->x - hw - I2FX(3) && x <= v->x + hw + I2FX(3)) {
      if (prev_y <= roof_y + I2FX(7) && cur_y >= roof_y && roof_y < best_y) {
        best_y = roof_y;
        *what = v->kind == VEH_CAR ? SUP_CAR : v->kind == VEH_BUS ? SUP_BUS : SUP_VEH;
        hit = true;
      }
    }
  }
  if (hit) *out_y = best_y;
  return hit;
}

/* Commit coins, brains, records, missions and scratch cards (on death or Home/Quit mid-run). */
void game_bank_run(void) {
  if (g.demo_mode || g.run_banked || !g.prof) return;
  g.run_banked = true;
  Profile *p = g.prof;

  p->total_runs++;
  p->coins += (uint32_t)g.run_coins;
  p->total_brains += (uint32_t)g.run_brains;
  p->total_civs += (uint16_t)g.run_brains;
  p->total_flips += (uint16_t)g.run_flips;

  uint32_t dm = (uint32_t)FX2I(g.dist_m);
  if (dm > p->best_dist) {
    p->best_dist = dm;
    g.new_record = true;
  }
  if (g.peak_horde > p->best_horde) p->best_horde = (uint16_t)g.peak_horde;

  /* Brain tank: every 100 brains win a scratch card */
  int bt = p->brains_tank + g.run_brains;
  while (bt >= 100) {
    bt -= 100;
    if (p->tickets < 255) p->tickets++;
    g.tickets_won++;
    mev(EV_TICKET, 1);
  }
  p->brains_tank = (uint8_t)bt;

  int owned = 0;
  for (int i = 0; i < UPG_COUNT; i++) owned += p->upg[i];
  mev(EV_GAMES, 1);
  mev(EV_UPGRADES, owned);
  if (p->upg[UPG_GIANTZ]) mev(EV_PLAY_GIANTZ, 1);
  if (p->upg[UPG_GOLD]) mev(EV_PLAY_GOLD, 1);

  uint16_t lv = p->level;
  g.missions_paid = mission_settle(p);
  g.missions_done = (uint8_t)(p->level - lv);
  save_write(p);
}

static void finish_run(void) {
  if (g.game_over || g.demo_mode) return;
  g.game_over = true;
  if (g.death_cause == DIE_CAR) mev(EV_DIE_CAR, 1);
  else if (g.death_cause == DIE_HELI) mev(EV_DIE_HELI, 1);
  else if (g.death_cause == DIE_PUSHED) mev(EV_DIE_PUSHED, 1);
  if (g.in_tunnel) {
    mev(EV_DIE_TUNNEL, 1);
    mev(EV_DIE_IN_TUNNEL_N, g.tunnel_num);
  }
  game_bank_run();
}

/* Last chance item: one zombie drops onto the road */
static bool last_chance(void) {
  if (!g.item_on[ITEM_LAST] || g.last_used) return false;
  g.last_used = 1;
  fx_t x = I2FX(106);
  for (int px = 106; px >= 30; px -= 4) {
    bool road = false;
    for (int i = 0; i < MAX_SEGS; i++)
      if (g.segs[i].x1 > g.segs[i].x0 && I2FX(px) >= g.segs[i].x0 + I2FX(8) && I2FX(px) <= g.segs[i].x1 - I2FX(8)) road = true;
    if (road) { x = I2FX(px); break; }
  }
  g.horde_count = 0;
  game_add_zombie(x, I2FX(60));
  show_banner("LAST CHANCE!", 0xFFE0, 85);
  return true;
}

/* ------------------------------------------------------------------ Fixed 60 Hz Step */
void game_step(bool jump_down, bool jump_pressed) {
  if (g.game_over) return;

  /* Auto-play for the title screen demo */
  if (g.demo_mode) {
    jump_down = false;
    jump_pressed = false;
    fx_t lx = I2FX(106);
    for (int i = 0; i < MAX_ZOMBIES; i++) {
      if (g.z[i].alive && g.z[i].x > lx - I2FX(20)) { lx = g.z[i].x; break; }
    }
    bool need_jump = false;
    for (int i = 0; i < MAX_SEGS; i++) {
      if (g.segs[i].x1 > g.segs[i].x0 && lx >= g.segs[i].x1 - I2FX(24) && lx <= g.segs[i].x1 + I2FX(6)) need_jump = true;
    }
    for (int i = 0; i < MAX_BOMBS; i++) {
      if (g.bombs[i].active && !g.bombs[i].parachute && g.bombs[i].x > lx && g.bombs[i].x < lx + I2FX(42)) need_jump = true;
    }
    if (need_jump && !g.jump_held) jump_pressed = true;
    jump_down = need_jump || (g.jump_hold_cur > 0 && g.jump_hold_cur < 10);
  }

  g.tick++;
  if (g.banner_t > 0) g.banner_t--;
  if (g.shake_t > 0) g.shake_t--;

  /* Speed curve + earthquake bursts */
  fx_t target_spd = FX(2.40) + g.dist_m * 11 / 10000;
  if (target_spd > FX(4.05)) target_spd = FX(4.05);
  if (g.pwr == PWR_TSUNAMI || g.pwr == PWR_QUARTERBACK) target_spd += FX(0.55);
  if (g.quake_t > 0) {
    g.quake_t--;
    target_spd += FX(0.45);
  } else if (!g.demo_mode && g.dist_m > I2FX(180)) {
    if (g.quake_cd > 0) g.quake_cd--;
    else {
      g.quake_t = 120;
      g.quake_cd = (uint16_t)grng_range(1100, 1600);
      show_banner("EARTHQUAKE!", 0xFD20, 70);
    }
  }
  g.speed += FM(target_spd - g.speed, FX(0.08));
  fx_t dx = g.speed;
  g.world_x += dx;
  g.dist_m += dx * 14 / 100;

  /* Cycle the worlds through a tunnel every 450 m */
  if (!g.in_tunnel && g.dist_m >= g.next_tunnel_m) {
    g.in_tunnel = 1;
    g.tunnel_num++;
    g.tunnel_end_m = g.dist_m + I2FX(110);
    mev(EV_REACH_TUNNEL, g.tunnel_num);
    if (!g.demo_mode) {
      char tb[24];
      snprintf(tb, sizeof tb, "TUNNEL %d", g.tunnel_num);
      show_banner(tb, 0xFFE0, 85);
    }
  } else if (g.in_tunnel && g.dist_m >= g.tunnel_end_m) {
    g.in_tunnel = 0;
    g.world_id = (uint8_t)((g.world_id + 1) % BG_WORLD_COUNT);
    g.next_tunnel_m = g.dist_m + I2FX(450);
    mev(EV_TUNNELS, 1);
    if (!g.demo_mode) show_banner(world_name(g.world_id), 0x87FF, 85);
  }

  /* Powerup timer & special behaviors */
  if (g.pwr != PWR_NONE) {
    if (g.pwr_t > 0) g.pwr_t--;
    if (g.pwr == PWR_TSUNAMI) {
      fx_t goal = jump_down ? I2FX(GROUND_Y - 54) : GY;
      g.wave_y += FM(goal - g.wave_y, FX(0.14));
    } else if (g.pwr == PWR_DRAGON) {
      if (jump_down) g.dragon_vy -= FX(0.44);
      else g.dragon_vy += FX(0.24);
      if (g.dragon_vy < FX(-3.6)) g.dragon_vy = FX(-3.6);
      if (g.dragon_vy > FX(3.2)) g.dragon_vy = FX(3.2);
      g.dragon_y += g.dragon_vy;
      if (g.dragon_y < I2FX(46)) { g.dragon_y = I2FX(46); g.dragon_vy = 0; }
      if (g.dragon_y > I2FX(GROUND_Y - 12)) { g.dragon_y = I2FX(GROUND_Y - 12); g.dragon_vy = 0; }
      if (++g.dragon_sec_acc >= 60) {
        g.dragon_sec_acc = 0;
        mev(EV_DRAGON_SEC, 1);
      }
    } else if (g.pwr == PWR_UFO) {
      if (g.ufo_beam_t > 0) g.ufo_beam_t--;
      if (g.ufo_cd > 0) g.ufo_cd--;
      else {
        int cd = 105 - (g.prof ? g.prof->upg[UPG_UFO] * 14 : 0);
        if (cd < 45) cd = 45;
        g.ufo_cd = (uint16_t)cd;
        g.ufo_beam_t = 22;
        game_add_zombie(I2FX(92), I2FX(88));
        mev(EV_UFO, 1);
        spawn_fx(2, I2FX(92), I2FX(68), 0, FX(-0.6), 24, "CLONE!");
      }
    }
    if (g.pwr_t == 0) {
      g.pwr = PWR_NONE;
      /* Keep zombies out of a pit as an airborne powerup ends */
      for (int i = 0; i < MAX_ZOMBIES; i++) {
        if (g.z[i].alive && g.z[i].y > I2FX(GROUND_Y - 10)) g.z[i].vy = FX(-3.5);
      }
    }
  }

  /* Scroll road segments & platforms */
  g.next_seg_x -= dx;
  for (int i = 0; i < MAX_SEGS; i++) {
    if (g.segs[i].x1 > g.segs[i].x0) {
      g.segs[i].x0 -= dx;
      g.segs[i].x1 -= dx;
      if (g.segs[i].x1 < I2FX(-80)) g.segs[i].x0 = g.segs[i].x1 = 0;
    }
  }
  for (int i = 0; i < MAX_PLATS; i++) {
    if (g.plats[i].w > 0) {
      g.plats[i].x -= dx;
      if (g.plats[i].x + g.plats[i].w < I2FX(-40)) g.plats[i].w = 0;
    }
  }
  generate_next_road();

  /* Staggered horde formation slots, lead first */
  int order[MAX_ZOMBIES];
  int vis_n = 0;
  for (int i = 0; i < MAX_ZOMBIES; i++) {
    if (g.z[i].alive) order[vis_n++] = i;
  }
  for (int i = 1; i < vis_n; i++) {
    int key = order[i];
    int j = i - 1;
    while (j >= 0 && g.z[order[j]].x < g.z[key].x) {
      order[j + 1] = order[j];
      j--;
    }
    order[j + 1] = key;
  }
  fx_t spacing = (vis_n <= 6) ? FX(11.5) : (vis_n <= 14 ? FX(6.2) : FX(2.9));
  for (int s = 0; s < vis_n; s++) {
    fx_t tx = I2FX(108) - s * spacing;
    if (tx < I2FX(22)) tx = I2FX(22) + (s & 7) * FX(2.5);
    g.z[order[s]].target_x = tx;
  }

  /* Jump input & staggered wave command queue */
  if (jump_pressed && vis_n > 0 && g.pwr != PWR_TSUNAMI && g.pwr != PWR_DRAGON && g.pwr != PWR_BALLOON) {
    Zombie *lead = &g.z[order[0]];
    bool can_ground = lead->on_ground || lead->coyote > 0;
    bool can_double = (g.pwr == PWR_NINJA && !can_ground && !lead->double_used);
    if (!can_ground && !can_double) {
      for (int k = 1; k < vis_n && k < 4; k++) {
        if (g.z[order[k]].on_ground || g.z[order[k]].coyote > 0) {
          lead = &g.z[order[k]];
          can_ground = true;
          break;
        }
      }
    }
    if (can_ground || can_double) {
      g.jump_seq++;
      int slot = g.jump_seq & (MAX_JUMPS - 1);
      g.jcmds[slot].world_x = g.world_x + lead->x;
      g.jcmds[slot].hold_ticks = 1;
      g.jcmds[slot].is_double = can_double ? 1 : 0;
      g.jcmds[slot].id = g.jump_seq;
      g.active_jump_idx = slot;
      g.jump_hold_cur = 1;
      mev(EV_JUMP, 1);
      if (can_double) mev(EV_NINJA, 1);
      if (g.pwr == PWR_GIANTZ) mev(EV_GIANTZ_JUMP, 1);
    }
  }
  if (jump_down && g.active_jump_idx >= 0 && g.jump_hold_cur < 14) {
    g.jump_hold_cur++;
    g.jcmds[g.active_jump_idx].hold_ticks = g.jump_hold_cur;
  } else if (!jump_down) {
    if (g.active_jump_idx >= 0 && g.jump_hold_cur <= 4) mev(EV_SHORT_JUMP, 1);
    g.active_jump_idx = -1;
    g.jump_hold_cur = 0;
  }
  g.jump_held = jump_down;

  /* Update every alive zombie */
  for (int s = 0; s < vis_n; s++) {
    int idx = order[s];
    Zombie *z = &g.z[idx];
    if (z->bite_t > 0) z->bite_t--;

    if (g.pwr == PWR_TSUNAMI) {
      z->x += FM(z->target_x - z->x, FX(0.14));
      fx_t crest = g.wave_y - I2FX(34) + fast_sin((int)(g.tick * 2 + s * 6)) * 5;
      z->y += FM(crest - z->y, FX(0.25));
      z->vy = 0;
      z->on_ground = 0;
      continue;
    }
    if (g.pwr == PWR_DRAGON) {
      z->x += FM(z->target_x - z->x, FX(0.18));
      fx_t wy = g.dragon_y + fast_sin((int)(g.tick * 2 - s * 5)) * 8;
      z->y += FM(wy - z->y, FX(0.25));
      z->vy = 0;
      z->on_ground = 0;
      continue;
    }
    if (g.pwr == PWR_BALLOON) {
      z->x += FM(z->target_x - z->x, FX(0.10));
      if (jump_down) z->vy -= FX(0.34);
      else z->vy += FX(0.14);
      if (z->vy < FX(-3.2)) z->vy = FX(-3.2);
      if (z->vy > FX(2.2)) z->vy = FX(2.2);
      z->y += z->vy + FM(fast_sin((int)(g.tick + s * 10)), FX(0.4));
      if (z->y < I2FX(44)) { z->y = I2FX(44); z->vy = 0; }
      if (z->y > GY) { z->y = GY; z->vy = 0; }
      z->on_ground = (z->y >= GY - I2FX(1));
      if (s == 0) {
        if (z->on_ground && !g.balloon_low) mev(EV_BALLOON_BRUSH, 1);
        g.balloon_low = z->on_ground;
      }
      continue;
    }

    /* Staggered jump-wave commands */
    for (int j = 0; j < MAX_JUMPS; j++) {
      JumpCmd *jc = &g.jcmds[j];
      if (jc->id == 0 || jc->id == z->last_jump_id) continue;
      fx_t wx = g.world_x + z->x;
      if (wx >= jc->world_x - FX(3.5) && wx <= jc->world_x + I2FX(48)) {
        if (!jc->is_double && (z->on_ground || z->coyote > 0)) {
          z->vy = FX(-5.65);
          z->on_ground = 0;
          z->coyote = 0;
          z->hold_left = jc->hold_ticks;
          z->last_jump_id = jc->id;
          break;
        } else if (jc->is_double && g.pwr == PWR_NINJA && !z->on_ground && !z->double_used) {
          z->vy = FX(-5.4);
          z->double_used = 1;
          z->hold_left = jc->hold_ticks;
          z->last_jump_id = jc->id;
          spawn_fx(1, z->x + I2FX(8), z->y - I2FX(12), FX(0.4), 0, 10, NULL);
          break;
        }
      }
    }

    if (jump_down && g.active_jump_idx >= 0 && z->last_jump_id == g.jcmds[g.active_jump_idx].id && z->vy < 0) {
      if (z->hold_left < 14 && g.jump_hold_cur > 0) z->hold_left++;
    }

    z->x += FM(z->target_x - z->x, FX(0.075));

    /* Gravity, lighter while the jump is held */
    fx_t prev_y = z->y;
    fx_t grav = FX(0.42);
    if (z->vy < 0 && z->hold_left > 0) {
      grav = FX(0.185);
      z->hold_left--;
    }
    z->vy += grav;
    if (z->vy > I2FX(9)) z->vy = I2FX(9);
    z->y += z->vy;

    fx_t sup_y = 0;
    int what = SUP_ROAD;
    if (z->vy >= 0 && find_support(z->x, prev_y, z->y, &sup_y, &what)) {
      if (!z->on_ground && s == 0) {
        if (what == SUP_CAR) mev(EV_ROOF, 1);
        else if (what == SUP_BUS) mev(EV_BUS_ROOF, 1);
      }
      z->y = sup_y;
      z->vy = 0;
      z->on_ground = 1;
      z->coyote = 6;
      z->double_used = 0;
    } else {
      z->on_ground = 0;
      if (z->coyote > 0) z->coyote--;
    }

    /* GiantZ stomps over shallow pits */
    if (g.pwr == PWR_GIANTZ && z->y > GY) {
      z->y = GY;
      z->vy = 0;
      z->on_ground = 1;
    }

    if (z->y > I2FX(250) || z->x < I2FX(-14)) {
      if (g.demo_mode) {
        z->x = I2FX(96);
        z->y = I2FX(GROUND_Y - 24);
        z->vy = I2FX(-3);
      } else {
        kill_zombie_slot(idx, z->y > I2FX(250) ? DIE_PIT : DIE_PUSHED);
      }
    }
  }

  bool smash_pwr = (g.pwr == PWR_TSUNAMI || g.pwr == PWR_NINJA || g.pwr == PWR_QUARTERBACK ||
                    g.pwr == PWR_GOLD || g.pwr == PWR_GIANTZ || g.pwr == PWR_DRAGON);

  /* Vehicles & collisions */
  for (int i = 0; i < MAX_VEHICLES; i++) {
    Vehicle *v = &g.vehs[i];
    if (!v->active) continue;
    if (v->warn_t > 0) {
      v->warn_t--;
      continue;
    }
    if (v->flipped) {
      v->x += v->vx;
      v->y += v->vy;
      v->vy += FX(0.35);
      if (v->y > I2FX(280) || v->x > I2FX(390)) v->active = 0;
      continue;
    }
    v->x -= dx;
    if (v->kind == VEH_ONCOMING || v->kind == VEH_HELI) v->x += v->vx;
    if (v->x < I2FX(-90)) { v->active = 0; continue; }

    /* GiantZ laser vaporizes any vehicle ahead */
    if (g.pwr == PWR_GIANTZ && v->x > I2FX(96) && v->x < I2FX(312)) {
      flip_vehicle(v, true);
      continue;
    }

    fx_t hw = I2FX(v->w) / 2;
    fx_t vx0 = v->x - hw;
    fx_t vx1 = v->x + hw;
    fx_t vtop = v->y - I2FX(v->h);

    for (int zi = 0; zi < MAX_ZOMBIES; zi++) {
      Zombie *z = &g.z[zi];
      if (!z->alive) continue;
      if (v->kind == VEH_HELI) {
        if (z->x + I2FX(8) > vx0 && z->x - I2FX(8) < vx1) {
          if (z->y - I2FX(22) < v->y && z->y > vtop + I2FX(4)) {
            if (v->coin) { coin_row(v->x, v->y - I2FX(12), 8); v->active = 0; break; }
            if (smash_pwr) { flip_vehicle(v, true); break; }
            spawn_fx(0, z->x, z->y - I2FX(12), 0, 0, 16, NULL);
            kill_zombie_slot(zi, DIE_HELI);
            continue;
          } else if (v->sub_spr == 0 && z->y >= v->y + I2FX(10)) {
            v->sub_spr = 1;
            mev(EV_HELI, 1);
          }
        }
        continue;
      }
      if (z->x + I2FX(9) > vx0 && z->x - I2FX(7) < vx1 && z->y > vtop + I2FX(6) && z->y - I2FX(20) < v->y) {
        if (v->coin) { coin_row(v->x, v->y - I2FX(14), 6); v->active = 0; break; }
        if (smash_pwr) { flip_vehicle(v, true); break; }
        if (v->kind == VEH_ONCOMING) {
          spawn_fx(0, z->x, z->y - I2FX(12), 0, 0, 16, NULL);
          kill_zombie_slot(zi, DIE_CAR);
          continue;
        }
        if (g.horde_count >= v->req) {
          flip_vehicle(v, false);
          break;
        } else {
          /* Push the zombie back against the bumper */
          z->x = vx0 - I2FX(9);
          if (z->x < I2FX(-12)) kill_zombie_slot(zi, DIE_PUSHED);
        }
      }
    }
  }

  /* Civilians & infection */
  for (int i = 0; i < MAX_CIVS; i++) {
    Civilian *c = &g.civs[i];
    if (!c->active) continue;
    c->x -= FM(dx, FX(0.90));
    c->panic_t++;
    if (c->x < I2FX(-30)) { c->active = 0; continue; }
    bool big = (g.pwr == PWR_TSUNAMI || g.pwr == PWR_GIANTZ);
    fx_t rx = I2FX(big ? 34 : 17), ry = I2FX(big ? 46 : 22);
    for (int zi = 0; zi < MAX_ZOMBIES; zi++) {
      Zombie *z = &g.z[zi];
      if (!z->alive) continue;
      if (FABS(z->x - c->x) < rx && FABS(z->y - c->y) < ry) {
        c->active = 0;
        z->bite_t = 14;
        infect_civilian(c->x, c->y);
        break;
      }
    }
  }

  /* Bombs */
  for (int i = 0; i < MAX_BOMBS; i++) {
    Bomb *b = &g.bombs[i];
    if (!b->active) continue;
    b->x -= dx;
    b->phase++;
    if (b->parachute) b->y = b->base_y + fast_sin(b->phase) * 9;
    if (b->x < I2FX(-30)) { b->active = 0; continue; }

    /* GiantZ laser zaps bombs ahead */
    if (g.pwr == PWR_GIANTZ && b->x > I2FX(96) && b->x < I2FX(312)) {
      b->active = 0;
      spawn_fx(0, b->x, b->y - I2FX(10), 0, 0, 16, NULL);
      mev(EV_GIANTZ, 1);
      mev(EV_BOMB, 1);
      continue;
    }

    fx_t hit_r = I2FX(g.pwr == PWR_TSUNAMI ? 36 : 16);
    fx_t hit_h = I2FX(g.pwr == PWR_TSUNAMI ? 42 : 16);
    for (int zi = 0; zi < MAX_ZOMBIES; zi++) {
      Zombie *z = &g.z[zi];
      if (!z->alive) continue;
      if (FABS(z->x - b->x) < hit_r && FABS((z->y - I2FX(11)) - (b->y - I2FX(10))) < hit_h) {
        b->active = 0;
        if (g.pwr == PWR_GOLD) {
          gold_convert(b->x, b->y, 6);
        } else if (g.item_on[ITEM_COINBOMB] && grng_range(0, 99) < 20) {
          coin_row(b->x, b->y - I2FX(14), 4);
        } else if (smash_pwr) {
          spawn_fx(g.pwr == PWR_NINJA ? 1 : 0, b->x, b->y - I2FX(10), 0, 0, 16, NULL);
          if (g.pwr == PWR_QUARTERBACK) mev(EV_QB_BOMB, 1);
          else mev(EV_BOMB, 1);
          if (g.pwr == PWR_TSUNAMI) mev(EV_TSUNAMI, 1);
          if (g.pwr == PWR_GIANTZ) mev(EV_GIANTZ, 1);
        } else {
          /* Detonate: kills up to 2 nearby zombies */
          spawn_fx(0, b->x, b->y - I2FX(10), 0, 0, 20, NULL);
          g.shake_t = 12;
          mev(EV_BOMB, 1);
          int killed = 0;
          for (int k = 0; k < MAX_ZOMBIES && killed < 2; k++) {
            if (g.z[k].alive && FABS(g.z[k].x - b->x) < I2FX(28) && FABS(g.z[k].y - b->y) < I2FX(30)) {
              kill_zombie_slot(k, DIE_BOMB);
              killed++;
            }
          }
        }
        break;
      }
    }
  }

  /* Coins (+ magnet + Perfect group bonus) */
  int mag_r = (g.prof && g.prof->upg[UPG_COIN_MAGNET] > 0) ? (30 + g.prof->upg[UPG_COIN_MAGNET] * 18) : 0;
  fx_t lead_x = (vis_n > 0) ? g.z[order[0]].x : I2FX(96);
  fx_t lead_y = (vis_n > 0) ? g.z[order[0]].y - I2FX(12) : I2FX(GROUND_Y - 12);
  fx_t cr = I2FX((g.pwr == PWR_TSUNAMI || g.pwr == PWR_GIANTZ) ? 32 : 16);

  for (int i = 0; i < MAX_COINS; i++) {
    Coin *c = &g.coins[i];
    if (!c->active) continue;
    c->x -= dx;
    if (c->x < I2FX(-20)) { c->active = 0; continue; }

    if (mag_r > 0) {
      fx_t mx = lead_x - c->x, my = lead_y - c->y;
      int ix = FX2I(mx), iy = FX2I(my);
      if (ix * ix + iy * iy < mag_r * mag_r) {
        c->x += FM(mx, FX(0.18));
        c->y += FM(my, FX(0.18));
      }
    }

    for (int zi = 0; zi < MAX_ZOMBIES; zi++) {
      Zombie *z = &g.z[zi];
      if (!z->alive) continue;
      if (FABS(z->x - c->x) < cr && FABS((z->y - I2FX(12)) - c->y) < cr) {
        c->active = 0;
        collect_coin(1, false);
        if (c->group_id < 16 && g.group_total[c->group_id] > 0) {
          g.group_got[c->group_id]++;
          if (g.group_got[c->group_id] == g.group_total[c->group_id]) {
            g.group_total[c->group_id] = 0;
            g.run_perfects++;
            collect_coin(10, false);
            mev(EV_PERFECT, 1);
            spawn_fx(2, c->x, c->y - I2FX(12), 0, FX(-0.7), 28, "PERFECT! +10");
          }
        }
        break;
      }
    }
  }

  /* Traffic lights: touch a red light to turn it green */
  for (int i = 0; i < MAX_LIGHTS; i++) {
    TrafficLight *tl = &g.lights[i];
    if (!tl->active) continue;
    tl->x -= dx;
    if (tl->x < I2FX(-24)) { tl->active = 0; continue; }
    if (!tl->green) {
      for (int zi = 0; zi < MAX_ZOMBIES; zi++) {
        Zombie *z = &g.z[zi];
        if (!z->alive) continue;
        if (FABS(z->x - tl->x) < I2FX(18) && z->y - I2FX(24) <= tl->y + I2FX(10) && z->y >= tl->y - I2FX(18)) {
          tl->green = 1;
          collect_coin(5, false);
          mev(EV_LIGHTS, 1);
          spawn_fx(2, tl->x, tl->y - I2FX(14), 0, FX(-0.7), 26, "GREEN! +5");
          break;
        }
      }
    }
  }

  /* Z-Boxes */
  for (int i = 0; i < MAX_ZBOXES; i++) {
    ZBox *zb = &g.zboxes[i];
    if (!zb->active) continue;
    zb->x -= dx;
    if (zb->x < I2FX(-24)) { zb->active = 0; continue; }
    for (int zi = 0; zi < MAX_ZOMBIES; zi++) {
      Zombie *z = &g.z[zi];
      if (!z->alive) continue;
      if (FABS(z->x - zb->x) < I2FX(20) && FABS((z->y - I2FX(12)) - zb->y) < I2FX(22)) {
        uint8_t p = zb->forced_pwr ? zb->forced_pwr : (uint8_t)grng_range(PWR_TSUNAMI, PWR_BALLOON);
        zb->active = 0;
        game_trigger_powerup(p);
        break;
      }
    }
  }

  for (int i = 0; i < MAX_FX; i++) {
    if (!g.fx[i].active) continue;
    g.fx[i].x += g.fx[i].vx;
    g.fx[i].y += g.fx[i].vy;
    if (g.fx[i].t > 0) g.fx[i].t--;
    if (g.fx[i].t == 0) g.fx[i].active = 0;
  }

  /* Horde wiped out */
  int alive_now = 0;
  for (int i = 0; i < MAX_ZOMBIES; i++) if (g.z[i].alive) alive_now++;
  if (alive_now == 0 && !g.demo_mode && !last_chance()) {
    g.horde_count = 0;
    finish_run();
  }
}
