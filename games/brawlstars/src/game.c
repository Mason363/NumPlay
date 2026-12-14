/* Brawl Stars matches: 22 Brawlers, 5 modes, Supers, bushes, poison gas, bots. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "plat.h"

MatchState bs;

#define CAM_DY 138.0f

static uint32_t rng_next(void) {
  uint32_t x = bs.rng;
  if (!x) x = 0x13579BDFu;
  x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  bs.rng = x;
  return x;
}

static int rand_i(int lo, int hi) {
  if (hi <= lo) return lo;
  return lo + (int)(rng_next() % (uint32_t)(hi - lo + 1));
}

static float clampf(float v, float lo, float hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

static float dist2(float ax, float ay, float bx, float by) {
  float dx = bx - ax, dy = by - ay;
  return dx * dx + dy * dy;
}

static inline uint8_t tile_at(int tx, int ty) {
  if (tx < 0 || ty < 0 || tx >= bs.map_w || ty >= bs.map_h) return TILE_STONE;
  return bs.tiles[ty * bs.map_w + tx];
}

static inline void tile_set(int tx, int ty, uint8_t v) {
  if (tx >= 0 && ty >= 0 && tx < bs.map_w && ty < bs.map_h)
    bs.tiles[ty * bs.map_w + tx] = v;
}

static bool tile_blocks_move(uint8_t t) {
  return t == TILE_WALL || t == TILE_CACTUS || t == TILE_BARREL ||
         t == TILE_FENCE || t == TILE_STONE || t == TILE_WATER || t == TILE_BONES;
}

static bool tile_blocks_proj(uint8_t t) {
  return t == TILE_WALL || t == TILE_CACTUS || t == TILE_BARREL ||
         t == TILE_FENCE || t == TILE_STONE || t == TILE_BONES;
}

static bool tile_destructible(uint8_t t) {
  return t == TILE_WALL || t == TILE_CACTUS || t == TILE_BARREL || t == TILE_FENCE ||
         t == TILE_BUSH || t == TILE_FOREST || t == TILE_BONES || t == TILE_DECO;
}

static int box_at(int tx, int ty) {
  for (int i = 0; i < bs.n_boxes; i++) {
    if (bs.boxes[i].active && bs.boxes[i].tx == tx && bs.boxes[i].ty == ty) return i;
  }
  return -1;
}

static bool pos_blocked(float x, float y, float r) {
  int x0 = (int)floorf((x - r) / TILE_PX);
  int x1 = (int)floorf((x + r) / TILE_PX);
  int y0 = (int)floorf((y - r) / TILE_PX);
  int y1 = (int)floorf((y + r) / TILE_PX);
  for (int ty = y0; ty <= y1; ty++) {
    for (int tx = x0; tx <= x1; tx++) {
      if (tile_blocks_move(tile_at(tx, ty)) || box_at(tx, ty) >= 0) return true;
    }
  }
  return false;
}

static void spawn_pickup(uint8_t kind, float x, float y) {
  for (int i = 0; i < MAX_PICKUPS; i++) {
    if (!bs.pickups[i].active) {
      bs.pickups[i].active = true;
      bs.pickups[i].kind = kind;
      bs.pickups[i].x = clampf(x, 20.0f, (float)(bs.map_w * TILE_PX - 20));
      bs.pickups[i].y = clampf(y, 20.0f, (float)(bs.map_h * TILE_PX - 20));
      bs.pickups[i].bob = (float)(rng_next() & 31) * 0.2f;
      return;
    }
  }
}

static void spawn_area(uint8_t owner, uint8_t team, uint8_t kind, float x, float y, float r, float ttl, int dmg) {
  for (int i = 0; i < MAX_AREAS; i++) {
    if (!bs.areas[i].active) {
      bs.areas[i].active = true;
      bs.areas[i].owner = owner;
      bs.areas[i].team = team;
      bs.areas[i].kind = kind;
      bs.areas[i].x = x;
      bs.areas[i].y = y;
      bs.areas[i].r = r;
      bs.areas[i].ttl = ttl;
      bs.areas[i].tick = 0.0f;
      bs.areas[i].dmg = dmg;
      bs.areas[i].armed = (kind != AREA_MINE);
      return;
    }
  }
}

static void damage_fighter(Fighter *t, int dmg, int src_idx);

static void break_walls_radius(float x, float y, float r, int src_idx) {
  int x0 = (int)floorf((x - r) / TILE_PX);
  int x1 = (int)floorf((x + r) / TILE_PX);
  int y0 = (int)floorf((y - r) / TILE_PX);
  int y1 = (int)floorf((y + r) / TILE_PX);
  for (int ty = y0; ty <= y1; ty++) {
    for (int tx = x0; tx <= x1; tx++) {
      uint8_t t = tile_at(tx, ty);
      if (tile_destructible(t)) tile_set(tx, ty, TILE_OPEN);
    }
  }
}

static void damage_box(int bidx, int dmg) {
  PowerBox *b = &bs.boxes[bidx];
  if (!b->active) return;
  b->hp -= dmg;
  if (b->hp <= 0) {
    b->active = false;
    spawn_pickup(PICK_CUBE, (b->tx + 0.5f) * TILE_PX, (b->ty + 0.5f) * TILE_PX);
    spawn_area(0, 255, AREA_BOOM, (b->tx + 0.5f) * TILE_PX, (b->ty + 0.5f) * TILE_PX, 16.0f, 0.25f, 0);
  }
}

static int scale_stat(int base, uint8_t pwr, uint8_t cubes) {
  float m = 1.0f + 0.05f * (float)(pwr > 0 ? pwr - 1 : 0) + 0.10f * (float)cubes;
  return (int)((float)base * m);
}

static int calc_max_hp(const Fighter *f) {
  const BrawlerDef *bd = &BS_BRAWLERS[f->brawler];
  int base = (int)((float)bd->hp * (1.0f + 0.05f * (float)(f->power_lvl > 0 ? f->power_lvl - 1 : 0)));
  return base + (int)f->cubes * 400;
}

static void set_banner(const char *s, float dur) {
  snprintf(bs.banner, sizeof bs.banner, "%s", s);
  bs.banner_t = dur;
}

/* Trophy Road from milestones.txt (type 6): brawlers, Brawl Boxes, coins, tokens. */
enum { ROAD_BOX = 6, ROAD_HERO = 3, ROAD_COINS = 1, ROAD_TOKENS = 12, ROAD_BIGBOX = 14 };
static const struct { uint16_t at; uint8_t kind; uint8_t n; } ROAD[] = {
  {5, ROAD_BOX, 1}, {10, ROAD_HERO, 8}, {20, ROAD_BOX, 1}, {40, ROAD_BOX, 1}, {60, ROAD_HERO, 1},
  {200, ROAD_TOKENS, 25}, {250, ROAD_HERO, 2}, {300, ROAD_BOX, 1}, {400, ROAD_TOKENS, 25},
  {450, ROAD_BOX, 1}, {500, ROAD_HERO, 7}, {550, ROAD_COINS, 50}, {600, ROAD_TOKENS, 25},
  {650, ROAD_BIGBOX, 1}, {700, ROAD_COINS, 50}, {750, ROAD_BOX, 1}, {850, ROAD_TOKENS, 25},
  {900, ROAD_COINS, 50}, {1000, ROAD_HERO, 3}, {1100, ROAD_COINS, 50}, {1200, ROAD_BOX, 1},
  {1300, ROAD_TOKENS, 75}, {1400, ROAD_COINS, 50}, {1500, ROAD_TOKENS, 25}, {1600, ROAD_BIGBOX, 1},
  {1700, ROAD_COINS, 50}, {1800, ROAD_BOX, 1}, {1900, ROAD_TOKENS, 25}, {2000, ROAD_HERO, 9},
  {2100, ROAD_COINS, 50}, {2200, ROAD_BOX, 1}, {2300, ROAD_TOKENS, 150}, {2400, ROAD_COINS, 50},
  {2500, ROAD_BOX, 1}, {2600, ROAD_COINS, 150}, {2700, ROAD_BOX, 1}, {2800, ROAD_TOKENS, 25},
  {2900, ROAD_COINS, 50}, {3000, ROAD_HERO, 14},
};

/* Claims every Trophy Road step between two totals; returns a brawler it unlocked or -1. */
static int trophy_road(BSProfile *p, int from, int to) {
  int hero = -1;
  for (unsigned i = 0; i < sizeof ROAD / sizeof ROAD[0]; i++) {
    if (ROAD[i].at <= from || ROAD[i].at > to) continue;
    switch (ROAD[i].kind) {
      case ROAD_HERO: p->unlocked_mask |= 1u << ROAD[i].n; hero = ROAD[i].n; break;
      case ROAD_COINS: p->coins += ROAD[i].n; break;
      case ROAD_TOKENS: p->tokens += ROAD[i].n; break;
      case ROAD_BOX: p->tokens += BOX_TOKENS; break;
      case ROAD_BIGBOX: p->tokens += 3 * BOX_TOKENS; break;
    }
  }
  return hero;
}

int game_road_trophies(int brawler) {
  for (unsigned i = 0; i < sizeof ROAD / sizeof ROAD[0]; i++)
    if (ROAD[i].kind == ROAD_HERO && ROAD[i].n == brawler) return ROAD[i].at;
  return 0;
}

int game_trophy_delta(int trophies, int mode, int rank, bool won, bool draw) {
  int band = trophies / 100; /* each 100 trophies costs a little more */
  if (mode == MODE_SHOWDOWN) {
    static const int8_t SD[10] = { 10, 8, 7, 6, 4, 2, 2, 1, 0, 0 };
    int r = rank < 1 ? 1 : (rank > 10 ? 10 : rank);
    int d = SD[r - 1];
    if (r >= 5) d -= band < 8 ? band : 8;
    if (trophies + d < 0) d = -trophies;
    return d;
  }
  if (draw) return 0;
  if (won) return 8;
  int d = trophies < 50 ? 0 : -(1 + (band < 7 ? band : 7));
  if (trophies + d < 0) d = -trophies;
  return d;
}

static void finish_match(bool won, int sd_rank) {
  if (bs.finished) return;
  bs.finished = true;
  bs.end_t = 0.0f;
  bs.player_won = won;
  bs.player_rank = sd_rank;
  bs.road_unlock = -1;
  int tokens;
  if (bs.mode == MODE_SHOWDOWN) {
    int r = sd_rank < 1 ? 1 : (sd_rank > 10 ? 10 : sd_rank);
    bs.player_won = (r <= 4);
    tokens = r <= 2 ? 20 : (r <= 4 ? 15 : (r <= 7 ? 10 : 5));
  } else {
    tokens = bs.draw ? 15 : (won ? 20 : 10);
  }
  bs.earned_tokens = tokens;
  if (bs.prof) {
    int bi = bs.f[0].brawler;
    int before = save_total_trophies(bs.prof);
    int dt = game_trophy_delta(bs.prof->trophies[bi], bs.mode, sd_rank, bs.player_won, bs.draw);
    bs.delta_trophies = dt;
    bs.prof->trophies[bi] = (uint16_t)((int)bs.prof->trophies[bi] + dt);
    bs.prof->tokens += (uint32_t)tokens;
    if (bs.player_won) bs.prof->total_wins++;
    bs.prof->total_kos += (uint32_t)bs.player_kos;
    bs.road_unlock = trophy_road(bs.prof, before, save_total_trophies(bs.prof));
    save_write(bs.prof);
  }
  if (bs.mode == MODE_SHOWDOWN) {
    char b[16];
    snprintf(b, sizeof b, "RANK #%d", sd_rank);
    set_banner(b, 4.0f);
  } else {
    set_banner(bs.draw ? "DRAW" : (bs.player_won ? "VICTORY!" : "DEFEAT"), 4.0f);
  }
}

static bool g_super_hit; /* the damage being dealt comes from a Super */

static void damage_fighter(Fighter *t, int dmg, int src_idx) {
  if (!t->active || !t->alive || dmg <= 0) return;
  t->hp -= dmg;
  t->combat_t = 0.0f;
  t->hurt_t = 0.18f;
  t->invis_t = 0.0f;
  if (src_idx >= 0 && src_idx < bs.n_fighters && src_idx != t->id && bs.f[src_idx].team != t->team) {
    /* UltiChargeMul (or UltiChargeUltiMul for Super hits): a Super takes about 4000 charged damage */
    Fighter *s = &bs.f[src_idx];
    const BrawlerDef *sd = &BS_BRAWLERS[s->brawler];
    float mul = (float)(g_super_hit ? sd->ulti_ulti_mul : sd->ulti_mul);
    s->super_pct = clampf(s->super_pct + (float)dmg * mul / 4000.0f, 0.0f, 100.0f);
  }
  if (t->hp <= 0) {
    t->hp = 0;
    t->alive = false;
    t->has_ball = false;
    if (bs.ball.active && bs.ball.carrier == t->id) {
      bs.ball.carrier = -1;
      bs.ball.vx = 0.0f; bs.ball.vy = 0.0f;
    }
    spawn_area(t->id, t->team, AREA_BOOM, t->x, t->y, 18.0f, 0.30f, 0);
    if (src_idx == 0) bs.player_kos++;

    if (bs.mode == MODE_GEMGRAB && t->gems > 0) {
      for (int g = 0; g < t->gems; g++) {
        float ang = (float)g * 1.1f;
        spawn_pickup(PICK_GEM, t->x + cosf(ang) * 10.0f, t->y + sinf(ang) * 10.0f);
      }
      t->gems = 0;
    } else if (bs.mode == MODE_SHOWDOWN) {
      int drop = 1 + t->cubes / 2;
      if (drop > 5) drop = 5;
      for (int c = 0; c < drop; c++) {
        float ang = (float)c * 1.3f;
        spawn_pickup(PICK_CUBE, t->x + cosf(ang) * 10.0f, t->y + sinf(ang) * 10.0f);
      }
      t->cubes = 0;
      bs.alive_count--;
      if (t->is_player) {
        finish_match(false, bs.alive_count + 1);
      } else if (bs.alive_count <= 1 && bs.f[0].alive) {
        finish_match(true, 1);
      }
    } else if (bs.mode == MODE_BOUNTY && src_idx >= 0 && src_idx < bs.n_fighters) {
      Fighter *killer = &bs.f[src_idx];
      if (killer->team == 0) bs.blue_score += t->bounty;
      else bs.red_score += t->bounty;
      if (killer->bounty < 7) killer->bounty++;
      t->bounty = 2;
    }
    if (bs.mode != MODE_SHOWDOWN) t->respawn_t = 3.0f;
  }
}

bool game_is_hidden(const Fighter *target, uint8_t viewer_team, float vx, float vy) {
  if (!target->alive) return true;
  if (target->team == viewer_team) return false;
  if (target->invis_t > 0.0f) {
    return dist2(target->x, target->y, vx, vy) > (36.0f * 36.0f);
  }
  int tx = (int)(target->x / TILE_PX), ty = (int)(target->y / TILE_PX);
  if (tile_at(tx, ty) == TILE_BUSH && target->bush_t >= 0.35f && target->combat_t > 0.6f) {
    return dist2(target->x, target->y, vx, vy) > (34.0f * 34.0f);
  }
  return false;
}

static uint16_t g_spawn_wave_id;

static uint16_t next_wave_id(void) {
  uint16_t id = ++bs.wave_seq;
  if (!id) id = ++bs.wave_seq;
  return id;
}

static bool damage_safe_at(uint8_t team, float x, float y, float r, int dmg) {
  if (bs.mode != MODE_HEIST || dmg <= 0) return false;
  float sx = (team == 0) ? bs.safe_rx : bs.safe_bx;
  float sy = (team == 0) ? bs.safe_ry : bs.safe_by;
  if (dist2(x, y, sx, sy) >= r * r) return false;
  if (team == 0) {
    bs.safe_red_hp -= dmg;
    if (bs.safe_red_hp <= 0) { bs.safe_red_hp = 0; finish_match(true, 1); }
  } else {
    bs.safe_blue_hp -= dmg;
    if (bs.safe_blue_hp <= 0) { bs.safe_blue_hp = 0; finish_match(false, 2); }
  }
  return true;
}

static float lob_range_units(const Fighter *f, float ang, float max_rng_u) {
  float max_d = (max_rng_u / 3.0f) * (float)TILE_PX + 8.0f;
  float best_d = max_d;
  float cx = cosf(ang), cy = sinf(ang);
  for (int i = 0; i < bs.n_fighters; i++) {
    const Fighter *o = &bs.f[i];
    if (!o->active || !o->alive || o->team == f->team) continue;
    float dx = o->x - f->x, dy = o->y - f->y;
    float proj = dx * cx + dy * cy;
    if (proj <= 4.0f || proj >= best_d) continue;
    float perp = dx * cy - dy * cx;
    if (perp * perp < 24.0f * 24.0f) best_d = proj;
  }
  if (bs.mode == MODE_SHOWDOWN) {
    for (int i = 0; i < bs.n_boxes; i++) {
      if (!bs.boxes[i].active) continue;
      float dx = (bs.boxes[i].tx + 0.5f) * TILE_PX - f->x;
      float dy = (bs.boxes[i].ty + 0.5f) * TILE_PX - f->y;
      float proj = dx * cx + dy * cy;
      if (proj <= 4.0f || proj >= best_d) continue;
      float perp = dx * cy - dy * cx;
      if (perp * perp < 24.0f * 24.0f) best_d = proj;
    }
  }
  if (bs.mode == MODE_HEIST) {
    float sx = (f->team == 0) ? bs.safe_rx : bs.safe_bx;
    float sy = (f->team == 0) ? bs.safe_ry : bs.safe_by;
    float dx = sx - f->x, dy = sy - f->y;
    float proj = dx * cx + dy * cy;
    if (proj > 4.0f && proj < best_d) {
      float perp = dx * cy - dy * cx;
      if (perp * perp < 28.0f * 28.0f) best_d = proj;
    }
  }
  float d_from_muzzle = best_d - 8.0f;
  if (d_from_muzzle < 4.0f) d_from_muzzle = 4.0f;
  return clampf(d_from_muzzle * 3.0f / (float)TILE_PX, 0.75f, max_rng_u);
}

static void spawn_proj_at(Fighter *f, float x, float y, float ang, float spd_u, float rng_u, int dmg, uint8_t style, bool is_sup, bool brk) {
  for (int i = 0; i < MAX_PROJS; i++) {
    if (!bs.projs[i].active) {
      Proj *p = &bs.projs[i];
      memset(p, 0, sizeof *p);
      p->active = true;
      p->owner = f->id;
      p->team = f->team;
      p->style = style;
      p->is_super = is_sup;
      p->break_walls = brk;
      float spd = (spd_u / 300.0f) * (float)TILE_PX;
      p->x = x;
      p->y = y;
      p->start_x = p->x;
      p->start_y = p->y;
      p->vx = cosf(ang) * spd;
      p->vy = sinf(ang) * spd;
      p->max_dist = (rng_u / 3.0f) * (float)TILE_PX;
      p->dmg = scale_stat(dmg, f->power_lvl, f->cubes);
      p->bounces = (style == 6) ? 3 : 0;
      p->wave_id = g_spawn_wave_id;
      return;
    }
  }
}

static void spawn_proj(Fighter *f, float ang, float spd_u, float rng_u, int dmg, uint8_t style, bool is_sup, bool brk) {
  spawn_proj_at(f, f->x + cosf(ang) * 8.0f, f->y + sinf(ang) * 8.0f, ang, spd_u, rng_u, dmg, style, is_sup, brk);
}

static void spawn_pet(Fighter *f, uint8_t kind, float x, float y, int hp) {
  int slot = -1;
  for (int i = 0; i < MAX_PETS; i++) {
    if (bs.pets[i].active && bs.pets[i].owner == f->id) { slot = i; break; }
    if (!bs.pets[i].active && slot < 0) slot = i;
  }
  if (slot < 0) slot = 0;
  Pet *pt = &bs.pets[slot];
  pt->active = true;
  pt->owner = f->id;
  pt->team = f->team;
  pt->kind = kind;
  pt->x = clampf(x, 20.0f, (float)(bs.map_w * TILE_PX - 20));
  pt->y = clampf(y, 20.0f, (float)(bs.map_h * TILE_PX - 20));
  pt->max_hp = scale_stat(hp, f->power_lvl, f->cubes);
  pt->hp = pt->max_hp;
  pt->cd = 0.5f;
}

static void fire_volley(Fighter *f, float ang, bool is_sup) {
  const BrawlerDef *bd = &BS_BRAWLERS[f->brawler];
  if (is_sup) {
    uint8_t ss = bd->sup_style;
    if (ss == 0) {
      /* Shelly Super Shell: 9 wall-breaking piercing shells */
      for (int k = 0; k < 9; k++) {
        float a = ang + ((float)k - 4.0f) * 0.11f;
        spawn_proj(f, a, 3900.0f, bd->sup_range, bd->sup_dmg, 3, true, true);
      }
    } else if (ss == 1) {
      /* Colt Bullet Storm: 12-bullet wall-breaking burst */
      f->burst_left = 11; f->burst_t = 0.055f; f->burst_super = true; f->burst_a = ang;
      spawn_proj(f, ang, 4600.0f, bd->sup_range, bd->sup_dmg, 3, true, true);
    } else if (ss == 2) {
      /* Bull / Darryl Charge */
      f->dash_t = (f->brawler == 18) ? 0.34f : 0.52f;
      float spd = (f->brawler == 18) ? 210.0f : 225.0f;
      f->dash_vx = cosf(ang) * spd; f->dash_vy = sinf(ang) * spd;
      f->dash_leap = false; f->dash_break = (f->brawler == 2);
      f->dash_dmg = (uint16_t)scale_stat(bd->sup_dmg, f->power_lvl, f->cubes);
    } else if (ss == 3) {
      /* Brock Rocket Rain */
      for (int k = 0; k < 6; k++) {
        float a = ang + ((float)k - 2.5f) * 0.14f;
        float r = (float)bd->sup_range * (0.75f + (float)(k % 3) * 0.14f);
        spawn_proj(f, a, 2100.0f, r, bd->sup_dmg, 2, true, true);
      }
    } else if (ss == 4) {
      /* Rico 12 bouncing Trick Shot */
      f->burst_left = 11; f->burst_t = 0.055f; f->burst_super = true; f->burst_a = ang;
      spawn_proj(f, ang, 4600.0f, bd->sup_range, bd->sup_dmg, 6, true, false);
    } else if (ss == 5) {
      /* Spike slowing Stick Around field */
      float d = (float)bd->sup_range / 3.0f * (float)TILE_PX * 0.8f;
      spawn_area(f->id, f->team, AREA_SLOW,
                 clampf(f->x + cosf(ang) * d, 24.0f, (float)(bs.map_w * TILE_PX - 24)),
                 clampf(f->y + sinf(ang) * d, 24.0f, (float)(bs.map_h * TILE_PX - 24)),
                 36.0f, 4.5f, scale_stat(bd->sup_dmg, f->power_lvl, f->cubes));
    } else if (ss == 6) {
      /* Barley 5-bottle Last Call */
      float lr = lob_range_units(f, ang, (float)bd->sup_range);
      for (int k = 0; k < 5; k++) {
        float a = ang + ((float)k - 2.0f) * 0.22f;
        spawn_proj(f, a, 1750.0f, lr, bd->sup_dmg, 2, true, false);
      }
    } else if (ss == 7) {
      spawn_pet(f, 1, f->x + cosf(ang) * 36.0f, f->y + sinf(ang) * 36.0f, 2800);
    } else if (ss == 8) {
      spawn_pet(f, 0, f->x + cosf(ang) * 36.0f, f->y + sinf(ang) * 36.0f, 4000);
    } else if (ss == 9) {
      /* Dynamike Big Barrel o' Boom */
      spawn_proj(f, ang, 1750.0f, lob_range_units(f, ang, (float)bd->sup_range), bd->sup_dmg, 2, true, true);
    } else if (ss == 10 || ss == 12 || ss == 15) {
      /* El Primo / Crow / Piper leap */
      float a = (ss == 15) ? (ang + 3.14159f) : ang;
      if (ss == 15) {
        int bdmg = scale_stat(800, f->power_lvl, f->cubes);
        for (int k = 0; k < 3; k++) {
          spawn_area(f->id, f->team, AREA_BOOM, f->x + cosf((float)k * 2.1f) * 14.0f,
                     f->y + sinf((float)k * 2.1f) * 14.0f, 26.0f, 0.35f, 0);
          break_walls_radius(f->x, f->y, 26.0f, f->id);
          for (int e = 0; e < bs.n_fighters; e++) {
            if (bs.f[e].alive && bs.f[e].team != f->team && dist2(bs.f[e].x, bs.f[e].y, f->x, f->y) < 34.0f * 34.0f)
              damage_fighter(&bs.f[e], bdmg, f->id);
          }
          damage_safe_at(f->team, f->x, f->y, 34.0f, bdmg);
        }
      }
      if (ss == 12) {
        for (int k = 0; k < 8; k++)
          spawn_proj(f, (float)k * 0.7854f, 3200.0f, 22, bd->sup_dmg, 4, true, false);
      }
      f->dash_t = 0.45f;
      f->dash_vx = cosf(a) * 195.0f; f->dash_vy = sinf(a) * 195.0f;
      f->dash_leap = true; f->dash_break = (ss == 10);
      f->dash_dmg = (uint16_t)scale_stat(bd->sup_dmg, f->power_lvl, f->cubes);
    } else if (ss == 11) {
      /* Mortis Life Blood piercing healing bats */
      spawn_proj(f, ang, 2800.0f, bd->sup_range, bd->sup_dmg, 7, true, false);
    } else if (ss == 13) {
      /* Poco Encore team heal wave */
      int heal = scale_stat(bd->sup_dmg, f->power_lvl, f->cubes);
      f->hp += heal; if (f->hp > f->max_hp) f->hp = f->max_hp;
      for (int e = 0; e < bs.n_fighters; e++) {
        if (bs.f[e].alive && bs.f[e].team == f->team && dist2(bs.f[e].x, bs.f[e].y, f->x, f->y) < 130.0f * 130.0f) {
          bs.f[e].hp += heal; if (bs.f[e].hp > bs.f[e].max_hp) bs.f[e].hp = bs.f[e].max_hp;
        }
      }
      spawn_area(f->id, f->team, AREA_BOOM, f->x, f->y, 44.0f, 0.35f, 0);
    } else if (ss == 14) {
      /* Bo 3 Snare-a-Bear mines */
      float d = 56.0f;
      for (int k = 0; k < 3; k++) {
        float ma = ang + ((float)k - 1.0f) * 0.25f;
        spawn_area(f->id, f->team, AREA_MINE,
                   clampf(f->x + cosf(ma) * d, 20.0f, (float)(bs.map_w * TILE_PX - 20)),
                   clampf(f->y + sinf(ma) * d, 20.0f, (float)(bs.map_h * TILE_PX - 20)),
                   22.0f, 25.0f, scale_stat(bd->sup_dmg, f->power_lvl, f->cubes));
      }
    } else if (ss == 16) {
      spawn_pet(f, 2, f->x + cosf(ang) * 28.0f, f->y + sinf(ang) * 28.0f, 2800);
    } else if (ss == 17) {
      /* Tara Gravity black hole */
      float d = 76.0f;
      spawn_area(f->id, f->team, AREA_VORTEX,
                 clampf(f->x + cosf(ang) * d, 24.0f, (float)(bs.map_w * TILE_PX - 24)),
                 clampf(f->y + sinf(ang) * d, 24.0f, (float)(bs.map_h * TILE_PX - 24)),
                 42.0f, 0.9f, scale_stat(bd->sup_dmg, f->power_lvl, f->cubes));
    } else if (ss == 18) {
      spawn_pet(f, 3, f->x + cosf(ang) * 32.0f, f->y + sinf(ang) * 32.0f, 2800);
    } else if (ss == 19) {
      /* Frank Stunning Blow (7-ray solid arc, single-hit per target via wave_id) */
      g_spawn_wave_id = next_wave_id();
      for (int k = 0; k < 7; k++) {
        float frac = (float)k / 6.0f - 0.5f;
        float a = ang + frac * 1.05f;
        spawn_proj(f, a, 5200.0f, bd->sup_range, bd->sup_dmg, 8, true, true);
      }
      g_spawn_wave_id = 0;
    } else if (ss == 20) {
      /* Leon Smoke Bomb invisibility */
      f->invis_t = 7.0f;
    }
    return;
  }

  /* Primary Attack */
  uint8_t st = bd->atk_style;
  if (st == 8) {
    /* Mortis Shovel Dash */
    f->dash_t = 0.22f;
    f->dash_vx = cosf(ang) * 240.0f;
    f->dash_vy = sinf(ang) * 240.0f;
    f->dash_leap = false; f->dash_break = false;
    f->dash_dmg = (uint16_t)scale_stat(bd->atk_dmg, f->power_lvl, f->cubes);
    return;
  }
  uint8_t pstyle = 0;
  if (st == 2) pstyle = 1;
  else if (st == 3) pstyle = 6;
  else if (st == 4) pstyle = 5;
  else if (st == 5) pstyle = 2;
  else if (st == 6) pstyle = 9;
  else if (st == 7) pstyle = 3;
  else if (st == 9) pstyle = 4;
  else if (st == 10) pstyle = 0;
  else if (st == 11) pstyle = 10;
  else if (st == 12) pstyle = 11;

  int pellets = bd->atk_pellets;
  float spread_rad = (float)bd->atk_spread * 0.01745f;
  float rng = (pstyle == 2) ? lob_range_units(f, ang, (float)bd->atk_range) : (float)bd->atk_range;
  /* Poco (13) and Frank (20) fire solid wide single-hit waves (7 rays so zero gap straight ahead) */
  if (f->brawler == 13 || f->brawler == 20) {
    g_spawn_wave_id = next_wave_id();
    pellets = 7;
  }
  for (int k = 0; k < pellets; k++) {
    float frac = pellets > 1 ? ((float)k / (float)(pellets - 1) - 0.5f) : 0.0f;
    float a = ang + frac * spread_rad;
    spawn_proj(f, a, (float)bd->proj_spd, rng, bd->atk_dmg, pstyle, false, false);
  }
  g_spawn_wave_id = 0;
  if (bd->atk_burst > 1) {
    f->burst_left = (uint8_t)(bd->atk_burst - 1);
    f->burst_t = 0.075f;
    f->burst_super = false;
    f->burst_a = ang;
  }
}

static float find_auto_aim(const Fighter *f) {
  float best_d = 1e9f;
  float best_a = f->aim_a;
  bool found = false;
  for (int i = 0; i < bs.n_fighters; i++) {
    const Fighter *o = &bs.f[i];
    if (!o->active || !o->alive || o->team == f->team) continue;
    if (game_is_hidden(o, f->team, f->x, f->y)) continue;
    float d = dist2(f->x, f->y, o->x, o->y);
    if (d < best_d && d < 175.0f * 175.0f) {
      best_d = d; best_a = atan2f(o->y - f->y, o->x - f->x); found = true;
    }
  }
  if (!found && bs.mode == MODE_SHOWDOWN) {
    for (int i = 0; i < bs.n_boxes; i++) {
      if (!bs.boxes[i].active) continue;
      float bx = (bs.boxes[i].tx + 0.5f) * TILE_PX, by = (bs.boxes[i].ty + 0.5f) * TILE_PX;
      float d = dist2(f->x, f->y, bx, by);
      if (d < best_d && d < 145.0f * 145.0f) {
        best_d = d; best_a = atan2f(by - f->y, bx - f->x); found = true;
      }
    }
  }
  if (!found && bs.mode == MODE_HEIST) {
    float sx = (f->team == 0) ? bs.safe_rx : bs.safe_bx;
    float sy = (f->team == 0) ? bs.safe_ry : bs.safe_by;
    if (dist2(f->x, f->y, sx, sy) < 165.0f * 165.0f) {
      best_a = atan2f(sy - f->y, sx - f->x);
    }
  }
  return best_a;
}

static void kick_ball(Fighter *f, float ang, bool is_super) {
  if (!f->has_ball) return;
  f->has_ball = false;
  bs.ball.carrier = -1;
  float spd = is_super ? 260.0f : 175.0f;
  bs.ball.vx = cosf(ang) * spd;
  bs.ball.vy = sinf(ang) * spd;
  bs.ball.x = f->x + cosf(ang) * 12.0f;
  bs.ball.y = f->y + sinf(ang) * 12.0f;
  if (is_super) {
    f->super_pct = 0.0f;
    break_walls_radius(f->x + cosf(ang) * 28.0f, f->y + sinf(ang) * 28.0f, 22.0f, f->id);
  }
}

static void init_fighter(int idx, uint8_t brawler, uint8_t team, uint8_t pwr, float x, float y, bool is_pl) {
  Fighter *f = &bs.f[idx];
  memset(f, 0, sizeof *f);
  f->active = true;
  f->alive = true;
  f->id = (uint8_t)idx;
  f->brawler = brawler;
  f->team = team;
  f->power_lvl = pwr;
  f->is_player = is_pl;
  f->x = f->spawn_x = x;
  f->y = f->spawn_y = y;
  f->aim_a = (team == 0) ? -1.5708f : 1.5708f;
  f->max_hp = calc_max_hp(f);
  f->hp = f->max_hp;
  f->ammo = 3.0f;
  f->bounty = 2;
}

void game_start(BSProfile *prof, uint8_t mode, uint8_t brawler) {
  static uint32_t match_seq = 0;
  match_seq++;
  memset(&bs, 0, sizeof bs);
  bs.prof = prof;
  bs.mode = mode % MODE_COUNT;
  if (brawler >= BRAWLER_COUNT) brawler = 0;
  bs.rng = 0xB5202611u ^ (plat_millis() * 2654435761u) ^ (match_seq * 1597334677u)
         ^ (uint32_t)(mode * 997 + brawler * 37 + (prof ? prof->total_wins * 13 : 0));
  if (bs.rng == 0) bs.rng = 0xB5202611u;

  const MapDef *md = &BS_MAPS[bs.mode];
  bs.theme = md->theme;
  bs.map_w = md->w;
  bs.map_h = md->h;
  bs.countdown_team = -1;
  bs.safe_max_hp = 30000;
  bs.safe_blue_hp = bs.safe_max_hp;
  bs.safe_red_hp = bs.safe_max_hp;

  float sp_blue[10][2], sp_red[10][2];
  int n_blue = 0, n_red = 0;
  int safe_n = 0;

  for (int y = 0; y < md->h; y++) {
    for (int x = 0; x < md->w; x++) {
      char ch = md->rows[y * md->w + x];
      uint8_t t = TILE_OPEN;
      float cx = (x + 0.5f) * TILE_PX, cy = (y + 0.5f) * TILE_PX;
      if (ch == 'M' || ch == 'X' || ch == 'T') t = TILE_WALL;
      else if (ch == 'B') t = TILE_BONES;
      else if (ch == 'D') t = TILE_DECO;
      else if (ch == 'C') t = TILE_CACTUS;
      else if (ch == 'Y') t = TILE_BARREL;
      else if (ch == 'N') t = TILE_FENCE;
      else if (ch == 'I') t = TILE_STONE;
      else if (ch == 'R') t = TILE_BUSH;
      else if (ch == 'F') t = TILE_FOREST;
      else if (ch == 'W' || ch == 'V') t = TILE_WATER;
      else if (ch == '6' || ch == '7') {
        if (bs.goal_x1 == 0 || x < bs.goal_x0) bs.goal_x0 = x;
        if (x > bs.goal_x1) bs.goal_x1 = x;
      } else if (ch == '1' && n_blue < 10) { sp_blue[n_blue][0] = cx; sp_blue[n_blue][1] = cy; n_blue++; }
      else if (ch == '2' && n_red < 10)  { sp_red[n_red][0] = cx; sp_red[n_red][1] = cy; n_red++; }
      else if (ch == '4' && bs.n_boxes < MAX_BOXES && bs.mode == MODE_SHOWDOWN) {
        PowerBox *b = &bs.boxes[bs.n_boxes++];
        b->active = true; b->tx = (uint8_t)x; b->ty = (uint8_t)y; b->hp = b->max_hp = 6000;
      } else if (ch == '8') {
        if (safe_n == 0) { bs.safe_rx = cx; bs.safe_ry = cy; }
        else { bs.safe_bx = cx; bs.safe_by = cy; }
        safe_n++;
      }
      bs.tiles[y * md->w + x] = t;
    }
  }

  float mid_x = md->w * 0.5f * TILE_PX;
  float mid_y = md->h * 0.5f * TILE_PX;
  bs.gem_x = mid_x; bs.gem_y = mid_y;
  bs.gem_spawn_t = 7.0f;
  bs.goal_x0--; bs.goal_x1++; /* the goal spans one tile past its markers */

  uint8_t pl_pwr = prof ? prof->power[brawler] : 1;
  if (bs.mode == MODE_SHOWDOWN) {
    /* 10 Brawlers on Skull Creek (spawns '1' and '2') */
    float all_sp[10][2];
    int nsp = 0;
    for (int i = 0; i < n_blue && nsp < 10; i++) { all_sp[nsp][0] = sp_blue[i][0]; all_sp[nsp][1] = sp_blue[i][1]; nsp++; }
    for (int i = 0; i < n_red && nsp < 10; i++)  { all_sp[nsp][0] = sp_red[i][0]; all_sp[nsp][1] = sp_red[i][1]; nsp++; }
    while (nsp < 10) {
      all_sp[nsp][0] = mid_x + cosf((float)nsp * 0.62f) * 200.0f;
      all_sp[nsp][1] = mid_y + sinf((float)nsp * 0.62f) * 200.0f;
      nsp++;
    }
    bs.n_fighters = 10;
    bs.alive_count = 10;
    init_fighter(0, brawler, 0, pl_pwr, all_sp[0][0], all_sp[0][1], true);
    for (int i = 1; i < 10; i++) {
      uint8_t bb = (uint8_t)rand_i(0, BRAWLER_COUNT - 1);
      init_fighter(i, bb, (uint8_t)i, pl_pwr, all_sp[i][0], all_sp[i][1], false);
    }
    bs.gas_margin = 0.0f;
  } else {
    /* 3v3 modes: Blue bottom (sp_blue or bottom), Red top (sp_red or top) */
    bs.n_fighters = 6;
    bs.alive_count = 6;
    for (int i = 0; i < 3; i++) {
      float sx = i < n_blue ? sp_blue[i][0] : (mid_x + ((float)i - 1.0f) * 40.0f);
      float sy = i < n_blue ? sp_blue[i][1] : ((float)(md->h - 4) * TILE_PX);
      uint8_t bb = (i == 0) ? brawler : (uint8_t)((brawler + i * 5) % BRAWLER_COUNT);
      init_fighter(i, bb, 0, i == 0 ? pl_pwr : 1, sx, sy, i == 0);
    }
    for (int i = 0; i < 3; i++) {
      float sx = i < n_red ? sp_red[i][0] : (mid_x + ((float)i - 1.0f) * 40.0f);
      float sy = i < n_red ? sp_red[i][1] : (4.0f * TILE_PX);
      uint8_t bb = (uint8_t)rand_i(0, BRAWLER_COUNT - 1);
      init_fighter(3 + i, bb, 1, 1, sx, sy, false);
    }
    if (bs.mode == MODE_BRAWLBALL) {
      bs.ball.active = true;
      bs.ball.x = mid_x; bs.ball.y = mid_y;
      bs.ball.carrier = -1;
    } else if (bs.mode == MODE_BOUNTY) {
      spawn_pickup(PICK_BLUESTAR, mid_x, mid_y);
    } else if (bs.mode == MODE_HEIST && safe_n < 2) {
      bs.safe_rx = mid_x; bs.safe_ry = 4.5f * TILE_PX;
      bs.safe_bx = mid_x; bs.safe_by = (float)(md->h - 4.5f) * TILE_PX;
    }
  }

  bs.cam_x = clampf(bs.f[0].x - 160.0f, -8.0f, (float)(bs.map_w * TILE_PX - 312));
  bs.cam_y = clampf(bs.f[0].y - CAM_DY, -22.0f, (float)(bs.map_h * TILE_PX - 214));
  set_banner(md->map_name, 1.6f);
}

/* Tile-grid BFS from goal back to fighter for 3v3 maps (21x33) */
static bool nav_bfs_dir(float sx, float sy, float tx, float ty, float *odx, float *ody) {
  int mw = bs.map_w, mh = bs.map_h;
  int stx = (int)(sx / TILE_PX), sty = (int)(sy / TILE_PX);
  int gtx = (int)(tx / TILE_PX), gty = (int)(ty / TILE_PX);
  if (stx < 0) stx = 0;
  if (stx >= mw) stx = mw - 1;
  if (sty < 0) sty = 0;
  if (sty >= mh) sty = mh - 1;
  if (gtx < 0) gtx = 0;
  if (gtx >= mw) gtx = mw - 1;
  if (gty < 0) gty = 0;
  if (gty >= mh) gty = mh - 1;
  if (stx == gtx && sty == gty) { *odx = tx - sx; *ody = ty - sy; return true; }

  int ncells = mw * mh;
  if (ncells > 21 * 33) { *odx = tx - sx; *ody = ty - sy; return false; }

  uint16_t q[21 * 33];
  uint8_t dist[21 * 33];
  memset(dist, 0xFF, (size_t)ncells);

  int goal = gty * mw + gtx;
  int start = sty * mw + stx;
  int qh = 0, qt = 0;
  dist[goal] = 0;
  q[qt++] = (uint16_t)goal;

  /* Expand backwards from goal to start */
  static const int DX[4] = { 1, -1, 0, 0 };
  static const int DY[4] = { 0, 0, 1, -1 };
  while (qh < qt) {
    int cur = q[qh++];
    if (cur == start) break;
    int cx = cur % mw, cy = cur / mw;
    uint8_t nd = (uint8_t)(dist[cur] + 1);
    if (nd == 0xFF) continue;
    for (int d = 0; d < 4; d++) {
      int nx = cx + DX[d], ny = cy + DY[d];
      if (nx < 0 || nx >= mw || ny < 0 || ny >= mh) continue;
      int ni = ny * mw + nx;
      if (dist[ni] != 0xFF) continue;
      uint8_t tile = bs.tiles[ni];
      if (ni != start && tile_blocks_move(tile)) continue;
      dist[ni] = nd;
      q[qt++] = (uint16_t)ni;
    }
  }

  if (dist[start] == 0xFF) { *odx = tx - sx; *ody = ty - sy; return false; }
  int best_x = stx, best_y = sty, best_d = dist[start];
  for (int d = 0; d < 4; d++) {
    int nx = stx + DX[d], ny = sty + DY[d];
    if (nx < 0 || nx >= mw || ny < 0 || ny >= mh) continue;
    int nd = dist[ny * mw + nx];
    if (nd < best_d) { best_d = nd; best_x = nx; best_y = ny; }
  }
  *odx = ((best_x + 0.5f) * TILE_PX) - sx;
  *ody = ((best_y + 0.5f) * TILE_PX) - sy;
  return true;
}

static void move_fighter(Fighter *f, float dx, float dy, float dt) {
  if (dx == 0.0f && dy == 0.0f) return;
  float len = sqrtf(dx * dx + dy * dy);
  if (len > 0.001f) { dx /= len; dy /= len; }
  const BrawlerDef *bd = &BS_BRAWLERS[f->brawler];
  float spd = (float)bd->speed * (float)TILE_PX / 300.0f; /* Speed: 300 = a tile per second */
  if (f->slow_t > 0.0f) spd *= 0.58f;
  if (f->invis_t > 0.0f) spd *= 1.22f;
  float nx = f->x + dx * spd * dt;
  float ny = f->y + dy * spd * dt;
  float ox = f->x, oy = f->y;
  if (!pos_blocked(nx, f->y, 6.0f)) f->x = nx;
  if (!pos_blocked(f->x, ny, 6.0f)) f->y = ny;
  if (f->x != ox || f->y != oy) { f->walk_t += dt; f->walk_tick = bs.tick; }
  f->x = clampf(f->x, 7.0f, (float)(bs.map_w * TILE_PX - 7));
  f->y = clampf(f->y, 7.0f, (float)(bs.map_h * TILE_PX - 7));
  f->aim_a = atan2f(dy, dx);
}

static void step_ai(Fighter *f, float dt) {
  f->bot_t -= dt;
  /* Find nearest visible enemy */
  int foe = -1;
  float foe_d = 1e9f;
  for (int i = 0; i < bs.n_fighters; i++) {
    const Fighter *o = &bs.f[i];
    if (!o->active || !o->alive || o->team == f->team) continue;
    if (game_is_hidden(o, f->team, f->x, f->y)) continue;
    float d = dist2(f->x, f->y, o->x, o->y);
    if (d < foe_d) { foe_d = d; foe = i; }
  }

  float tx = bs.map_w * 0.5f * TILE_PX;
  float ty = bs.map_h * 0.5f * TILE_PX;
  bool want_goal = false;
  bool use_bfs = false;

  if (bs.mode == MODE_SHOWDOWN) {
    /* Stay inside poison gas first */
    float mpx = (bs.gas_margin + 3.0f) * TILE_PX;
    if (f->x < mpx || f->x > bs.map_w * TILE_PX - mpx || f->y < mpx || f->y > bs.map_h * TILE_PX - mpx) {
      want_goal = true;
    } else if (bs.alive_count <= 3 || bs.gas_margin > 18.0f) {
      /* late game: hunt the nearest one left, seen or not */
      float hd = 1e12f;
      for (int i = 0; i < bs.n_fighters; i++) {
        const Fighter *o = &bs.f[i];
        if (!o->alive || o->team == f->team) continue;
        float d = dist2(f->x, f->y, o->x, o->y);
        if (d < hd) { hd = d; tx = o->x; ty = o->y; want_goal = true; }
      }
    } else {
      /* Look for nearby cube */
      float cd = 120.0f * 120.0f;
      for (int i = 0; i < MAX_PICKUPS; i++) {
        if (bs.pickups[i].active) {
          float d = dist2(f->x, f->y, bs.pickups[i].x, bs.pickups[i].y);
          if (d < cd) { cd = d; tx = bs.pickups[i].x; ty = bs.pickups[i].y; want_goal = true; }
        }
      }
    }
  } else if (bs.mode == MODE_GEMGRAB) {
    if (f->gems >= 5) { tx = f->spawn_x; ty = f->spawn_y; want_goal = true; use_bfs = true; }
    else {
      float gd = 160.0f * 160.0f;
      for (int i = 0; i < MAX_PICKUPS; i++) {
        if (bs.pickups[i].active) {
          float d = dist2(f->x, f->y, bs.pickups[i].x, bs.pickups[i].y);
          if (d < gd) { gd = d; tx = bs.pickups[i].x; ty = bs.pickups[i].y; want_goal = true; }
        }
      }
      if (!want_goal) { tx = bs.gem_x; ty = bs.gem_y; want_goal = true; }
      use_bfs = true;
    }
  } else if (bs.mode == MODE_BRAWLBALL && bs.ball.active) {
    use_bfs = true;
    float goal_cx = (bs.goal_x0 + bs.goal_x1 + 1) * 0.5f * TILE_PX;
    if (f->has_ball) {
      tx = goal_cx;
      ty = (f->team == 0) ? (0.5f * TILE_PX) : ((bs.map_h - 0.5f) * TILE_PX);
      want_goal = true;
      /* Kick toward goal when lined up and in range */
      bool aligned_x = (f->x >= (bs.goal_x0 - 1) * TILE_PX && f->x <= (bs.goal_x1 + 2) * TILE_PX);
      if (aligned_x && fabsf(f->y - ty) < 105.0f) {
        kick_ball(f, atan2f(ty - f->y, tx - f->x), f->super_pct >= 100.0f);
      }
    } else {
      tx = bs.ball.x; ty = bs.ball.y; want_goal = true;
    }
  } else if (bs.mode == MODE_HEIST) {
    use_bfs = true;
    tx = (f->team == 0) ? bs.safe_rx : bs.safe_bx;
    ty = (f->team == 0) ? bs.safe_ry : bs.safe_by;
    want_goal = true;
  } else if (bs.mode == MODE_BOUNTY) {
    use_bfs = true;
    /* Contest the center Blue Star first, then hunt enemies */
    for (int i = 0; i < MAX_PICKUPS; i++) {
      if (bs.pickups[i].active && bs.pickups[i].kind == PICK_BLUESTAR) {
        tx = bs.pickups[i].x; ty = bs.pickups[i].y; want_goal = true; break;
      }
    }
    if (!want_goal) {
      float hd = 1e12f;
      for (int i = 0; i < bs.n_fighters; i++) {
        const Fighter *o = &bs.f[i];
        if (!o->active || !o->alive || o->team == f->team) continue;
        float d = dist2(f->x, f->y, o->x, o->y);
        if (d < hd) { hd = d; tx = o->x; ty = o->y; want_goal = true; }
      }
    }
  }

  const BrawlerDef *bd = &BS_BRAWLERS[f->brawler];
  float rng_px = ((float)bd->atk_range / 3.0f) * (float)TILE_PX;
  bool ball_carrier_push = (bs.mode == MODE_BRAWLBALL && f->has_ball);

  if (f->bot_t <= 0.0f) {
    float dx = 0.0f, dy = 0.0f;
    if (f->hp < f->max_hp / 4 && !ball_carrier_push && foe >= 0 && foe_d < 95.0f * 95.0f) {
      /* Retreat to heal */
      dx = f->x - bs.f[foe].x; dy = f->y - bs.f[foe].y;
    } else if (!ball_carrier_push && foe >= 0 && foe_d < (rng_px * 1.15f) * (rng_px * 1.15f) &&
               !(bs.mode == MODE_HEIST && dist2(f->x, f->y, tx, ty) < rng_px * rng_px)) {
      float d = sqrtf(foe_d);
      if (d > rng_px * 0.72f) { dx = bs.f[foe].x - f->x; dy = bs.f[foe].y - f->y; }
      else { dx = -(bs.f[foe].y - f->y); dy = (bs.f[foe].x - f->x); }
    } else if (want_goal) {
      if (use_bfs) {
        nav_bfs_dir(f->x, f->y, tx, ty, &dx, &dy);
      } else {
        dx = tx - f->x; dy = ty - f->y;
      }
    }
    f->bot_t = use_bfs ? (0.20f + (float)(rng_next() & 3) * 0.02f) : (0.32f + (float)(rng_next() & 7) * 0.05f);
    float jitter = use_bfs ? 3.0f : 18.0f;
    f->bot_dx = dx + (float)rand_i(-(int)jitter, (int)jitter);
    f->bot_dy = dy + (float)rand_i(-(int)jitter, (int)jitter);
  }
  move_fighter(f, f->bot_dx, f->bot_dy, dt);

  /* Shoot enemy, Heist Safe, or Showdown Box */
  if (f->atk_cd <= 0.0f && !f->has_ball) {
    float tgt_a = 0.0f;
    bool shoot = false;
    if (bs.mode == MODE_HEIST && dist2(f->x, f->y, tx, ty) < (rng_px * 1.1f) * (rng_px * 1.1f)) {
      tgt_a = atan2f(ty - f->y, tx - f->x);
      shoot = true;
    } else if (foe >= 0 && foe_d < (rng_px * 1.05f) * (rng_px * 1.05f)) {
      tgt_a = atan2f(bs.f[foe].y - f->y, bs.f[foe].x - f->x);
      shoot = true;
    } else if (bs.mode == MODE_SHOWDOWN) {
      for (int b = 0; b < bs.n_boxes; b++) {
        if (!bs.boxes[b].active) continue;
        float bx = (bs.boxes[b].tx + 0.5f) * TILE_PX, by = (bs.boxes[b].ty + 0.5f) * TILE_PX;
        if (dist2(f->x, f->y, bx, by) < rng_px * rng_px) {
          tgt_a = atan2f(by - f->y, bx - f->x); shoot = true; break;
        }
      }
    }
    if (shoot) {
      if (f->super_pct >= 100.0f) {
        f->super_pct = 0.0f;
        f->atk_cd = 0.45f;
        f->combat_t = 0.0f; f->invis_t = 0.0f;
        fire_volley(f, tgt_a, true);
      } else if (f->ammo >= 1.0f) {
        f->ammo -= 1.0f;
        f->atk_cd = 0.35f;
        f->combat_t = 0.0f; f->invis_t = 0.0f;
        fire_volley(f, tgt_a, false);
      }
    }
  }
}

void game_step(uint32_t keys, uint32_t pressed) {
  const float dt = 1.0f / 60.0f;
  bs.tick++;
  if (bs.banner_t > 0.0f) bs.banner_t -= dt;
  if (bs.finished) { bs.end_t += dt; return; }

  bs.match_t += dt;

  /* 1. Update Fighters */
  for (int i = 0; i < bs.n_fighters; i++) {
    Fighter *f = &bs.f[i];
    if (!f->active) continue;
    if (!f->alive) {
      if (bs.mode != MODE_SHOWDOWN) {
        f->respawn_t -= dt;
        if (f->respawn_t <= 0.0f) {
          f->alive = true;
          f->x = f->spawn_x; f->y = f->spawn_y;
          f->hp = f->max_hp; f->ammo = 3.0f;
          f->poison_t = 0.0f; f->stun_t = 0.0f; f->slow_t = 0.0f;
        }
      }
      continue;
    }

    const BrawlerDef *bd = &BS_BRAWLERS[f->brawler];
    /* Reload ammo and passive Darryl super charge */
    float rrate = 1000.0f / (float)bd->reload_ms;
    f->ammo = clampf(f->ammo + rrate * dt, 0.0f, 3.0f);
    if (f->brawler == 18) f->super_pct = clampf(f->super_pct + 3.4f * dt, 0.0f, 100.0f);
    if (f->atk_cd > 0.0f) f->atk_cd -= dt;
    if (f->hurt_t > 0.0f) f->hurt_t -= dt;
    if (f->slow_t > 0.0f) f->slow_t -= dt;
    if (f->invis_t > 0.0f) f->invis_t -= dt;
    if (tile_at((int)(f->x / TILE_PX), (int)(f->y / TILE_PX)) == TILE_BUSH && f->combat_t > 0.6f) {
      f->bush_t += dt;
    } else {
      f->bush_t = 0.0f;
    }

    /* Poison DoT */
    if (f->poison_t > 0.0f) {
      float old = f->poison_t;
      f->poison_t -= dt;
      if ((int)old != (int)f->poison_t) {
        damage_fighter(f, scale_stat(90, 1, 0), f->poison_src);
        if (!f->alive) continue;
      }
    }

    /* Auto-heal after 3.0s out of combat */
    f->combat_t += dt;
    if (f->combat_t >= 3.0f && f->hp < f->max_hp && f->poison_t <= 0.0f) {
      static float heal_acc[MAX_FIGHTERS];
      heal_acc[i] += (float)f->max_hp * 0.13f * dt;
      if (heal_acc[i] >= 1.0f) {
        int add = (int)heal_acc[i];
        heal_acc[i] -= (float)add;
        f->hp += add;
        if (f->hp > f->max_hp) f->hp = f->max_hp;
      }
    }

    /* Multi-shot burst queue */
    if (f->burst_left > 0) {
      f->burst_t -= dt;
      if (f->burst_t <= 0.0f) {
        f->burst_left--;
        f->burst_t = f->burst_super ? 0.055f : 0.075f;
        uint8_t pstyle = (f->brawler == 4) ? 6 : (f->brawler == 21 ? 11 : (f->burst_super ? 3 : 0));
        float spd = f->burst_super ? 4500.0f : (float)bd->proj_spd;
        uint8_t rng = f->burst_super ? bd->sup_range : bd->atk_range;
        int dmg = f->burst_super ? bd->sup_dmg : bd->atk_dmg;
        spawn_proj(f, f->burst_a + (float)rand_i(-3, 3) * 0.015f, spd, rng, dmg, pstyle, f->burst_super, f->burst_super && f->brawler == 1);
      }
    }

    /* Active Dash / Leap */
    if (f->dash_t > 0.0f) {
      f->dash_t -= dt;
      float nx = f->x + f->dash_vx * dt;
      float ny = f->y + f->dash_vy * dt;
      if (f->dash_break && !f->dash_leap) break_walls_radius(nx, ny, 14.0f, f->id);
      if (f->dash_leap || !pos_blocked(nx, ny, 6.0f)) {
        f->x = clampf(nx, 14.0f, (float)(bs.map_w * TILE_PX - 14));
        f->y = clampf(ny, 14.0f, (float)(bs.map_h * TILE_PX - 14));
      } else {
        f->dash_t = 0.0f;
      }
      if (!f->dash_leap) {
        for (int e = 0; e < bs.n_fighters && f->dash_dmg > 0; e++) {
          if (bs.f[e].alive && bs.f[e].team != f->team && dist2(bs.f[e].x, bs.f[e].y, f->x, f->y) < 18.0f * 18.0f) {
            damage_fighter(&bs.f[e], f->dash_dmg, f->id);
            f->dash_dmg = 0;
          }
        }
        if (f->dash_dmg > 0 && damage_safe_at(f->team, nx, ny, 24.0f, f->dash_dmg))
          f->dash_dmg = 0;
      } else if (f->dash_t <= 0.0f) {
        /* Landing impact */
        if (f->dash_break) break_walls_radius(f->x, f->y, 28.0f, f->id);
        spawn_area(f->id, f->team, AREA_BOOM, f->x, f->y, 28.0f, 0.35f, 0);
        for (int e = 0; e < bs.n_fighters; e++) {
          if (bs.f[e].alive && bs.f[e].team != f->team && dist2(bs.f[e].x, bs.f[e].y, f->x, f->y) < 34.0f * 34.0f)
            damage_fighter(&bs.f[e], f->dash_dmg, f->id);
        }
        damage_safe_at(f->team, f->x, f->y, 34.0f, f->dash_dmg);
        if (f->brawler == 12) {
          for (int k = 0; k < 8; k++)
            spawn_proj(f, (float)k * 0.7854f, 3200.0f, 22, bd->sup_dmg, 4, true, false);
        }
      }
      continue;
    }

    if (f->stun_t > 0.0f) { f->stun_t -= dt; continue; }

    /* Player or bot control */
    if (f->is_player) {
      float dx = 0.0f, dy = 0.0f;
      if (keys & KEY_LEFT)  dx -= 1.0f;
      if (keys & KEY_RIGHT) dx += 1.0f;
      if (keys & KEY_UP)    dy -= 1.0f;
      if (keys & KEY_DOWN)  dy += 1.0f;
      move_fighter(f, dx, dy, dt);

      bool ok_p = (pressed & KEY_OK) != 0;
      bool sh_p = (pressed & KEY_SHIFT) != 0;
      bool tb_p = (pressed & KEY_TOOLBOX) != 0;
      if (f->has_ball) {
        if (sh_p && f->super_pct >= 100.0f) kick_ball(f, f->aim_a, true);
        else if (ok_p || tb_p) kick_ball(f, f->aim_a, false);
      } else {
        if (sh_p && f->super_pct >= 100.0f) {
          float a = find_auto_aim(f);
          f->aim_a = a;
          f->super_pct = 0.0f;
          f->atk_cd = 0.25f;
          f->combat_t = 0.0f; f->invis_t = 0.0f;
          fire_volley(f, a, true);
        } else if ((ok_p || tb_p) && f->ammo >= 1.0f && f->atk_cd <= 0.0f) {
          float a = ok_p ? find_auto_aim(f) : f->aim_a;
          f->aim_a = a;
          f->ammo -= 1.0f;
          f->atk_cd = 0.22f;
          f->combat_t = 0.0f; f->invis_t = 0.0f;
          fire_volley(f, a, false);
        }
      }
    } else {
      step_ai(f, dt);
    }

    /* Showdown Poison Gas damage */
    if (bs.mode == MODE_SHOWDOWN) {
      float mpx = bs.gas_margin * TILE_PX;
      if (f->x < mpx || f->x > bs.map_w * TILE_PX - mpx || f->y < mpx || f->y > bs.map_h * TILE_PX - mpx) {
        if ((bs.tick % 60) == 0) damage_fighter(f, 1000, -1);
      }
    }
  }

  /* 2. Update Pets / Summons */
  for (int i = 0; i < MAX_PETS; i++) {
    Pet *pt = &bs.pets[i];
    if (!pt->active) continue;
    pt->cd -= dt;
    if (pt->kind == 2) {
      /* Pam Healing Station */
      if (pt->cd <= 0.0f) {
        pt->cd = 1.0f;
        for (int k = 0; k < bs.n_fighters; k++) {
          if (bs.f[k].alive && bs.f[k].team == pt->team && dist2(bs.f[k].x, bs.f[k].y, pt->x, pt->y) < 53.0f * 53.0f) {
            bs.f[k].hp += 320;
            if (bs.f[k].hp > bs.f[k].max_hp) bs.f[k].hp = bs.f[k].max_hp;
          }
        }
      }
      continue;
    }
    int foe = -1; float best = 1e9f;
    for (int k = 0; k < bs.n_fighters; k++) {
      if (!bs.f[k].alive || bs.f[k].team == pt->team) continue;
      if (game_is_hidden(&bs.f[k], pt->team, pt->x, pt->y)) continue;
      float d = dist2(pt->x, pt->y, bs.f[k].x, bs.f[k].y);
      if (d < best) { best = d; foe = k; }
    }
    if (foe < 0) continue;
    if (pt->kind == 0) {
      /* Bruce Bear chases and swipes */
      float ang = atan2f(bs.f[foe].y - pt->y, bs.f[foe].x - pt->x);
      if (best > 18.0f * 18.0f) {
        float nx = pt->x + cosf(ang) * 52.0f * dt;
        float ny = pt->y + sinf(ang) * 52.0f * dt;
        if (!pos_blocked(nx, pt->y, 6.0f)) pt->x = nx;
        if (!pos_blocked(pt->x, ny, 6.0f)) pt->y = ny;
      } else if (pt->cd <= 0.0f) {
        pt->cd = 0.65f;
        damage_fighter(&bs.f[foe], 400, pt->owner);
      }
    } else if (pt->cd <= 0.0f && best < (pt->kind == 3 ? 190.0f * 190.0f : 130.0f * 130.0f)) {
      pt->cd = (pt->kind == 3) ? 2.2f : 0.45f;
      float ang = atan2f(bs.f[foe].y - pt->y, bs.f[foe].x - pt->x);
      Fighter *own = &bs.f[pt->owner];
      spawn_proj(own, ang, pt->kind == 3 ? 1600.0f : 3200.0f, pt->kind == 3 ? 34 : 24,
                 pt->kind == 3 ? 1200 : 240, pt->kind == 3 ? 2 : 0, false, false);
    }
  }

  /* 3. Update Projectiles */
  for (int i = 0; i < MAX_PROJS; i++) {
    Proj *p = &bs.projs[i];
    if (!p->active) continue;
    float nx = p->x + p->vx * dt;
    float ny = p->y + p->vy * dt;
    float step = sqrtf((nx - p->x) * (nx - p->x) + (ny - p->y) * (ny - p->y));
    p->dist += step;

    bool lob = (p->style == 2);
    if (lob) {
      float u = clampf(p->dist / (p->max_dist > 1.0f ? p->max_dist : 1.0f), 0.0f, 1.0f);
      p->z = 26.0f * 4.0f * u * (1.0f - u);
      p->x = nx; p->y = ny;
      if (p->dist >= p->max_dist) {
        p->active = false;
        if (p->break_walls) break_walls_radius(p->x, p->y, 26.0f, p->owner);
        if (bs.f[p->owner].brawler == 6) {
          spawn_area(p->owner, p->team, AREA_PUDDLE, p->x, p->y, 26.0f, 2.0f, p->dmg);
        } else {
          spawn_area(p->owner, p->team, AREA_BOOM, p->x, p->y, 26.0f, 0.30f, 0);
          for (int e = 0; e < bs.n_fighters; e++) {
            if (bs.f[e].alive && bs.f[e].team != p->team && dist2(bs.f[e].x, bs.f[e].y, p->x, p->y) < 30.0f * 30.0f)
              damage_fighter(&bs.f[e], p->dmg, p->owner);
          }
          for (int b = 0; b < bs.n_boxes; b++) {
            if (bs.boxes[b].active) {
              float bx = (bs.boxes[b].tx + 0.5f) * TILE_PX, by = (bs.boxes[b].ty + 0.5f) * TILE_PX;
              if (dist2(bx, by, p->x, p->y) < 30.0f * 30.0f) damage_box(b, p->dmg);
            }
          }
          damage_safe_at(p->team, p->x, p->y, 32.0f, p->dmg);
        }
      }
      continue;
    }

    int tx = (int)(nx / TILE_PX), ty = (int)(ny / TILE_PX);
    int bi = box_at(tx, ty);
    if (bi >= 0) {
      damage_box(bi, p->dmg);
      if (p->style != 3 && p->style != 7 && p->style != 8) { p->active = false; continue; }
    }
    uint8_t tile = tile_at(tx, ty);
    if (tile == TILE_DECO) tile_set(tx, ty, TILE_OPEN); /* any shot breaks decorations */
    if (tile_blocks_proj(tile)) {
      if (p->break_walls && tile_destructible(tile)) {
        break_walls_radius(nx, ny, 12.0f, p->owner);
      } else if (tile == TILE_BONES) {
        tile_set(tx, ty, TILE_OPEN);
        p->active = false; continue;
      } else if (p->bounces > 0) {
        p->bounces--;
        p->max_dist += 22.0f;
        int otx = (int)(p->x / TILE_PX);
        if (otx != tx) p->vx = -p->vx; else p->vy = -p->vy;
        continue;
      } else {
        if (p->style == 5) {
          for (int s = 0; s < 6; s++)
            spawn_proj_at(&bs.f[p->owner], p->x, p->y, (float)s * 1.0472f, 3200.0f, 14, 480, 0, false, false);
        } else if (p->style == 1) {
          spawn_area(p->owner, p->team, AREA_BOOM, p->x, p->y, 20.0f, 0.25f, 0);
        }
        p->active = false;
        continue;
      }
    }
    p->x = nx; p->y = ny;

    /* Check Heist Safe hits (bit 15 and wave_id prevent duplicate hits) */
    if (bs.mode == MODE_HEIST && !(p->hit_mask & 0x8000u)) {
      if (p->wave_id && bs.safe_wave_hit[p->owner] == p->wave_id) {
        p->hit_mask |= 0x8000u;
      } else if (damage_safe_at(p->team, p->x, p->y, 18.0f, p->dmg)) {
        p->hit_mask |= 0x8000u;
        if (p->wave_id) bs.safe_wave_hit[p->owner] = p->wave_id;
        if (p->style != 3 && p->style != 7 && p->style != 8) { p->active = false; continue; }
      }
    }

    /* Check Pet hits */
    for (int pt = 0; pt < MAX_PETS; pt++) {
      uint16_t pbit = (pt < 5) ? (uint16_t)(1u << (10 + pt)) : 0u;
      if (pbit && (p->hit_mask & pbit)) continue;
      if (bs.pets[pt].active && bs.pets[pt].team != p->team && dist2(p->x, p->y, bs.pets[pt].x, bs.pets[pt].y) < 12.0f * 12.0f) {
        p->hit_mask |= pbit;
        bs.pets[pt].hp -= p->dmg;
        if (bs.pets[pt].hp <= 0) bs.pets[pt].active = false;
        if (p->style != 3 && p->style != 7) { p->active = false; break; }
      }
    }
    if (!p->active) continue;

    /* Check Fighter hits */
    for (int e = 0; e < bs.n_fighters; e++) {
      Fighter *foe = &bs.f[e];
      if (!foe->active || !foe->alive || foe->team == p->team) continue;
      if (p->hit_mask & (1u << e)) continue;
      if (p->wave_id && foe->last_wave[p->owner] == p->wave_id) {
        p->hit_mask |= (uint16_t)(1u << e);
        continue;
      }
      if (dist2(p->x, p->y, foe->x, foe->y) < 11.5f * 11.5f) {
        if (p->wave_id) foe->last_wave[p->owner] = p->wave_id;
        int dmg = p->dmg;
        if (bs.f[p->owner].brawler == 15 && !p->is_super) {
          float frac = clampf(p->dist / (p->max_dist > 1.0f ? p->max_dist : 1.0f), 0.0f, 1.0f);
          dmg = (int)((float)dmg * (0.35f + 0.65f * frac));
        } else if (p->style == 11) {
          float frac = clampf(p->dist / (p->max_dist > 1.0f ? p->max_dist : 1.0f), 0.0f, 1.0f);
          dmg = (int)((float)dmg * (1.0f - 0.55f * frac));
        }
        g_super_hit = p->is_super;
        damage_fighter(foe, dmg, p->owner);
        g_super_hit = false;
        p->hit_mask |= (uint16_t)(1u << e);
        if (p->style == 4) { foe->poison_t = 4.0f; foe->poison_src = p->owner; }
        if (p->style == 8) foe->stun_t = 2.0f;
        if (p->style == 7) {
          bs.f[p->owner].hp += dmg;
          if (bs.f[p->owner].hp > bs.f[p->owner].max_hp) bs.f[p->owner].hp = bs.f[p->owner].max_hp;
        }
        if (p->style == 5) {
          for (int s = 0; s < 6; s++)
            spawn_proj_at(&bs.f[p->owner], p->x, p->y, (float)s * 1.0472f, 3200.0f, 14, 480, 0, false, false);
        } else if (p->style == 10) {
          /* Penny coin splash behind target */
          float a = atan2f(p->vy, p->vx);
          for (int s = -1; s <= 1; s++)
            spawn_proj_at(&bs.f[p->owner], p->x, p->y, a + (float)s * 0.25f, 2600.0f, 12, 840, 3, false, false);
        } else if (p->style == 9 && p->bounces < 2) {
          /* Jessie shock bounce to another enemy */
          for (int e2 = 0; e2 < bs.n_fighters; e2++) {
            if (e2 != e && bs.f[e2].alive && bs.f[e2].team != p->team &&
                dist2(foe->x, foe->y, bs.f[e2].x, bs.f[e2].y) < 96.0f * 96.0f) {
              float a = atan2f(bs.f[e2].y - p->y, bs.f[e2].x - p->x);
              float sp = sqrtf(p->vx * p->vx + p->vy * p->vy);
              p->vx = cosf(a) * sp; p->vy = sinf(a) * sp;
              p->bounces++; p->dist = 0.0f;
              goto keep_proj;
            }
          }
        }
        if (p->style != 3 && p->style != 7 && p->style != 8) { p->active = false; break; }
      keep_proj:;
      }
    }
    if (p->active && p->dist >= p->max_dist) {
      if (p->style == 5) {
        for (int s = 0; s < 6; s++)
          spawn_proj_at(&bs.f[p->owner], p->x, p->y, (float)s * 1.0472f, 3200.0f, 14, 480, 0, false, false);
      }
      p->active = false;
    }
  }

  /* 4. Update Area Effects (Puddles, Spike Slow, Bo Mines, Tara Vortex) */
  for (int i = 0; i < MAX_AREAS; i++) {
    AreaFx *a = &bs.areas[i];
    if (!a->active) continue;
    a->ttl -= dt;
    a->tick -= dt;
    if (a->kind == AREA_PUDDLE || a->kind == AREA_SLOW) {
      if (a->tick <= 0.0f) {
        a->tick = 0.9f;
        for (int e = 0; e < bs.n_fighters; e++) {
          if (bs.f[e].alive && bs.f[e].team != a->team && dist2(bs.f[e].x, bs.f[e].y, a->x, a->y) < a->r * a->r) {
            damage_fighter(&bs.f[e], a->dmg, a->owner);
            if (a->kind == AREA_SLOW) bs.f[e].slow_t = 1.1f;
          }
        }
        damage_safe_at(a->team, a->x, a->y, a->r + 10.0f, a->dmg);
      }
    } else if (a->kind == AREA_MINE) {
      for (int e = 0; e < bs.n_fighters; e++) {
        if (bs.f[e].alive && bs.f[e].team != a->team && dist2(bs.f[e].x, bs.f[e].y, a->x, a->y) < a->r * a->r) {
          damage_fighter(&bs.f[e], a->dmg, a->owner);
          break_walls_radius(a->x, a->y, 18.0f, a->owner);
          a->kind = AREA_BOOM; a->ttl = 0.25f;
          break;
        }
      }
    } else if (a->kind == AREA_VORTEX) {
      for (int e = 0; e < bs.n_fighters; e++) {
        if (bs.f[e].alive && bs.f[e].team != a->team && dist2(bs.f[e].x, bs.f[e].y, a->x, a->y) < a->r * a->r) {
          float ang = atan2f(a->y - bs.f[e].y, a->x - bs.f[e].x);
          bs.f[e].x += cosf(ang) * 95.0f * dt;
          bs.f[e].y += sinf(ang) * 95.0f * dt;
        }
      }
      if (a->ttl <= 0.0f) {
        break_walls_radius(a->x, a->y, 26.0f, a->owner);
        for (int e = 0; e < bs.n_fighters; e++) {
          if (bs.f[e].alive && bs.f[e].team != a->team && dist2(bs.f[e].x, bs.f[e].y, a->x, a->y) < a->r * a->r)
            damage_fighter(&bs.f[e], a->dmg, a->owner);
        }
        damage_safe_at(a->team, a->x, a->y, a->r + 10.0f, a->dmg);
      }
    }
    if (a->ttl <= 0.0f) a->active = false;
  }

  /* 5. Update Pickups */
  for (int i = 0; i < MAX_PICKUPS; i++) {
    Pickup *pk = &bs.pickups[i];
    if (!pk->active) continue;
    pk->bob += dt * 4.5f;
    for (int f = 0; f < bs.n_fighters; f++) {
      if (!bs.f[f].alive) continue;
      if (dist2(bs.f[f].x, bs.f[f].y, pk->x, pk->y) < 13.0f * 13.0f) {
        if (pk->kind == PICK_GEM) bs.f[f].gems++;
        else if (pk->kind == PICK_CUBE) {
          bs.f[f].cubes++;
          bs.f[f].max_hp = calc_max_hp(&bs.f[f]);
          bs.f[f].hp += 400;
          if (bs.f[f].hp > bs.f[f].max_hp) bs.f[f].hp = bs.f[f].max_hp;
        } else if (pk->kind == PICK_BLUESTAR) {
          if (bs.f[f].team == 0) bs.blue_score++; else bs.red_score++;
          if (bs.f[f].bounty < 7) bs.f[f].bounty++;
        }
        pk->active = false;
        break;
      }
    }
  }

  /* 6. Mode-Specific Rules */
  if (bs.mode == MODE_GEMGRAB) {
    bs.gem_spawn_t -= dt;
    if (bs.gem_spawn_t <= 0.0f) {
      bs.gem_spawn_t = 7.0f;
      float ang = (float)(rng_next() & 63) * 0.1f;
      spawn_pickup(PICK_GEM, bs.gem_x + cosf(ang) * 14.0f, bs.gem_y + sinf(ang) * 14.0f);
    }
    int bg = 0, rg = 0;
    for (int i = 0; i < bs.n_fighters; i++) {
      if (bs.f[i].alive) { if (bs.f[i].team == 0) bg += bs.f[i].gems; else rg += bs.f[i].gems; }
    }
    bs.blue_score = bg; bs.red_score = rg;
    int lead = (bg >= 10 && bg > rg) ? 0 : ((rg >= 10 && rg > bg) ? 1 : -1);
    if (lead != bs.countdown_team) {
      bs.countdown_team = lead;
      bs.countdown_t = 15.0f;
      if (lead == 0) set_banner("BLUE COUNTDOWN!", 1.4f);
      else if (lead == 1) set_banner("RED COUNTDOWN!", 1.4f);
    }
    if (bs.countdown_team >= 0) {
      bs.countdown_t -= dt;
      if (bs.countdown_t <= 0.0f) finish_match(bs.countdown_team == 0, 1);
    }
  } else if (bs.mode == MODE_SHOWDOWN) {
    /* poison clouds close in from 20 s until they cover everything, about three minutes in */
    if (bs.match_t > 20.0f && bs.gas_margin < bs.map_w * 0.5f) bs.gas_margin += 0.18f * dt;
  } else if (bs.mode == MODE_BRAWLBALL && bs.ball.active) {
    if (bs.ball.carrier >= 0) {
      Fighter *c = &bs.f[bs.ball.carrier];
      if (!c->alive) bs.ball.carrier = -1;
      else { bs.ball.x = c->x + cosf(c->aim_a) * 9.0f; bs.ball.y = c->y + sinf(c->aim_a) * 9.0f; }
    } else {
      float nx = bs.ball.x + bs.ball.vx * dt;
      float ny = bs.ball.y + bs.ball.vy * dt;
      int tx = (int)(nx / TILE_PX), ty = (int)(ny / TILE_PX);
      uint8_t tile = tile_at(tx, ty);
      bool in_goal = tx >= bs.goal_x0 && tx <= bs.goal_x1;
      if (in_goal && ny < 16.0f) {
        bs.blue_score++;
        set_banner("BLUE GOAL!", 1.5f);
        if (bs.blue_score >= 2) finish_match(true, 1);
        else {
          /* Reset ball and all players to spawns on goal */
          bs.ball.x = bs.map_w * 0.5f * TILE_PX; bs.ball.y = bs.map_h * 0.5f * TILE_PX;
          bs.ball.vx = bs.ball.vy = 0; bs.ball.carrier = -1;
          for (int fi = 0; fi < bs.n_fighters; fi++) {
            Fighter *rf = &bs.f[fi];
            rf->x = rf->spawn_x; rf->y = rf->spawn_y;
            rf->alive = true; rf->respawn_t = 0.0f; rf->hp = rf->max_hp;
            rf->ammo = 3.0f; rf->has_ball = false; rf->stun_t = 0.0f; rf->dash_t = 0.0f;
          }
          memset(bs.projs, 0, sizeof bs.projs);
        }
      } else if (in_goal && ny > (bs.map_h - 1) * TILE_PX) {
        bs.red_score++;
        set_banner("RED GOAL!", 1.5f);
        if (bs.red_score >= 2) finish_match(false, 2);
        else {
          bs.ball.x = bs.map_w * 0.5f * TILE_PX; bs.ball.y = bs.map_h * 0.5f * TILE_PX;
          bs.ball.vx = bs.ball.vy = 0; bs.ball.carrier = -1;
          for (int fi = 0; fi < bs.n_fighters; fi++) {
            Fighter *rf = &bs.f[fi];
            rf->x = rf->spawn_x; rf->y = rf->spawn_y;
            rf->alive = true; rf->respawn_t = 0.0f; rf->hp = rf->max_hp;
            rf->ammo = 3.0f; rf->has_ball = false; rf->stun_t = 0.0f; rf->dash_t = 0.0f;
          }
          memset(bs.projs, 0, sizeof bs.projs);
        }
      } else {
        if (tile_blocks_proj(tile) || ny < 12.0f || ny > bs.map_h * TILE_PX - 12) {
          if ((int)(bs.ball.x / TILE_PX) != tx) bs.ball.vx = -bs.ball.vx * 0.7f;
          else bs.ball.vy = -bs.ball.vy * 0.7f;
        } else {
          bs.ball.x = clampf(nx, 12.0f, (float)(bs.map_w * TILE_PX - 12));
          bs.ball.y = clampf(ny, 12.0f, (float)(bs.map_h * TILE_PX - 12));
        }
        bs.ball.vx *= 0.94f; bs.ball.vy *= 0.94f;
        for (int f = 0; f < bs.n_fighters; f++) {
          if (bs.f[f].alive && dist2(bs.f[f].x, bs.f[f].y, bs.ball.x, bs.ball.y) < 12.0f * 12.0f) {
            bs.ball.carrier = f; bs.f[f].has_ball = true; break;
          }
        }
      }
    }
    if (bs.match_t >= MATCH_BALL_S) {
      bs.draw = bs.blue_score == bs.red_score;
      finish_match(bs.blue_score > bs.red_score, 1);
    }
  } else if (bs.mode == MODE_BOUNTY) {
    if (bs.match_t >= MATCH_BOUNTY_S) {
      bs.draw = bs.blue_score == bs.red_score;
      finish_match(bs.blue_score > bs.red_score, 1);
    }
  } else if (bs.mode == MODE_HEIST) {
    if (bs.match_t >= MATCH_HEIST_S) {
      bs.draw = bs.safe_blue_hp == bs.safe_red_hp;
      finish_match(bs.safe_blue_hp > bs.safe_red_hp, 1);
    }
  }

  /* 7. Smooth camera follow player, own brawler a little below the centre */
  float tgt_cx = clampf(bs.f[0].x - 160.0f, -8.0f, (float)(bs.map_w * TILE_PX - 312));
  float tgt_cy = clampf(bs.f[0].y - CAM_DY, -22.0f, (float)(bs.map_h * TILE_PX - 214));
  bs.cam_x += (tgt_cx - bs.cam_x) * 0.18f;
  bs.cam_y += (tgt_cy - bs.cam_y) * 0.18f;
}

/* Power points (milestones.txt type 7) and coins for Power 2..9. */
static const uint16_t UP_PP[8] = { 20, 30, 50, 80, 130, 210, 340, 550 };
static const uint16_t UP_COINS[8] = { 20, 35, 75, 140, 290, 480, 800, 1250 };

int game_upgrade_cost(const BSProfile *p, int idx, int *pp_need) {
  if (!p || idx < 0 || idx >= BRAWLER_COUNT || p->power[idx] >= 9) return -1;
  int lv = p->power[idx] < 1 ? 1 : p->power[idx];
  if (pp_need) *pp_need = UP_PP[lv - 1];
  return UP_COINS[lv - 1];
}

bool game_upgrade_brawler(BSProfile *p, int idx) {
  int need = 0;
  int cost = game_upgrade_cost(p, idx, &need);
  if (cost < 0 || !(p->unlocked_mask & (1u << idx))) return false;
  if (p->pp[idx] < need || p->coins < (uint32_t)cost) return false;
  p->coins -= (uint32_t)cost;
  p->pp[idx] = (uint16_t)(p->pp[idx] - need);
  p->power[idx]++;
  return true;
}

static uint32_t box_rng(BSProfile *p) {
  uint32_t x = 0x9E3779B9u * (p->boxes_opened + 1) ^ (p->coins * 2654435761u) ^ (p->total_wins << 7) ^ p->total_kos;
  x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  return x;
}

bool game_open_box(BSProfile *p, BoxLoot *out) {
  BoxLoot l = { 0, 0, -1, -1 };
  if (!p || p->tokens < BOX_TOKENS) { if (out) *out = l; return false; }
  p->tokens -= BOX_TOKENS;
  uint32_t r = box_rng(p);
  p->boxes_opened++;
  int locked[BRAWLER_COUNT], nl = 0;
  for (int i = 0; i < BRAWLER_COUNT; i++)
    if (!(p->unlocked_mask & (1u << i))) locked[nl++] = i;
  /* about one box in six has a new Brawler, rarer ones less often */
  if (nl > 0 && (r % 6u) == 0) {
    int tries = 0, pick;
    do { pick = locked[(r >> 8) % (uint32_t)nl]; r = r * 1103515245u + 12345u; }
    while (BS_BRAWLERS[pick].rarity > (r >> 28) % 5u && ++tries < 8);
    p->unlocked_mask |= 1u << pick;
    l.brawler = pick;
  }
  l.coins = 12 + (int)((r >> 4) % 29u);
  p->coins += (uint32_t)l.coins;
  int own[BRAWLER_COUNT], no = 0;
  for (int i = 0; i < BRAWLER_COUNT; i++)
    if ((p->unlocked_mask & (1u << i)) && p->power[i] < 9 && i != l.brawler) own[no++] = i;
  if (no > 0) {
    l.pp_brawler = own[(r >> 12) % (uint32_t)no];
    l.pp = 8 + (int)((r >> 18) % 23u);
    p->pp[l.pp_brawler] = (uint16_t)(p->pp[l.pp_brawler] + l.pp);
  } else {
    l.coins += 40;
    p->coins += 40;
  }
  if (out) *out = l;
  return true;
}

#ifdef BS_HOST_TEST
void bs_test_damage(int target, int dmg, int src) { damage_fighter(&bs.f[target], dmg, src); }
#endif
