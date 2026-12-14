#include "game.h"
#include "plat.h"
#include <string.h>

#define Q8(v) ((int32_t)((v) * 256))
#define ABS(v) ((v) < 0 ? -(v) : (v))

/* Official slither.io skin stripe patterns (verbatim rbcs from game.js) */
const SkinPattern SLTH_SKINS[SLTH_SKIN_COUNT] = {
  { "ORANGE",    1,  { 5 } },
  { "LIME",      1,  { 3 } },
  { "LAVENDER",  1,  { 0 } },
  { "MINT",      1,  { 2 } },
  { "GOLD",      1,  { 4 } },
  { "RED",       1,  { 7 } },
  { "MAGENTA",   1,  { 8 } },
  { "PEARL",     1,  { 9 } },
  { "RAINBOW",   9,  { 0, 1, 2, 3, 4, 5, 6, 7, 8 } },
  { "USA",       20, { 7, 9, 7, 9, 7, 9, 7, 9, 7, 9, 7, 10, 10, 10, 10, 10, 10, 10, 10, 10 } },
  { "FIRE",      15, { 11, 11, 11, 11, 11, 7, 7, 7, 7, 7, 12, 12, 12, 12, 12 } },
  { "ITALY",     15, { 7, 7, 7, 7, 7, 9, 9, 9, 9, 9, 13, 13, 13, 13, 13 } },
  { "SWEDEN",    14, { 15, 15, 15, 15, 15, 15, 15, 4, 4, 4, 4, 4, 4, 4 } },
  { "JELLY",     10, { 3, 3, 3, 3, 3, 0, 0, 0, 0, 0 } },
  { "BUMBLEBEE", 10, { 11, 11, 4, 11, 11, 11, 11, 4, 11, 11 } },
  { "CANDY",     14, { 7, 7, 7, 7, 7, 7, 7, 9, 9, 9, 9, 9, 9, 9 } },
};

const char *SLTH_COS_NAMES[SLTH_COS_COUNT] = {
  "NONE", "CROWN", "SHADES", "PHONES", "UNICORN", "ANTLERS", "ANGEL", "DRAGON"
};

static const char *BOT_NAMES[15] = {
  "SLITHER", "NOODLE", "PYTHON", "NEON", "WORM", "COIL", "GLOW",
  "DRIFT", "SWIRL", "PULSE", "VENOM", "BOOP", "SNEK", "WYRM", "ORBIT"
};

static const int16_t SIN_Q[65] = {
    0,   6,  13,  19,  25,  31,  38,  44,  50,  56,  62,  68,  74,  80,  86,  92,
   98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177,
  181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234,
  237, 239, 241, 243, 245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256, 256
};

int sin256(uint8_t a) {
  if (a < 64)  return SIN_Q[a];
  if (a < 128) return SIN_Q[128 - a];
  if (a < 192) return -SIN_Q[a - 128];
  return -SIN_Q[256 - a];
}

int cos256(uint8_t a) { return sin256((uint8_t)(a + 64)); }

uint8_t skin_seg_color(uint8_t skin, int seg_idx) {
  const SkinPattern *sp = &SLTH_SKINS[skin % SLTH_SKIN_COUNT];
  return sp->cols[seg_idx % sp->len];
}

static uint32_t rng_next(Game *g) {
  uint32_t x = g->rng ? g->rng : 0x5174E710u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  g->rng = x;
  return x;
}

static uint8_t atan2_256(int dx, int dy) {
  if (dx == 0 && dy == 0) return 0;
  int ax = ABS(dx), ay = ABS(dy);
  uint8_t ang;
  if (ax >= ay) {
    int r = (ay * 32) / (ax ? ax : 1);
    if (r > 32) r = 32;
    ang = (uint8_t)r;
  } else {
    int r = (ax * 32) / (ay ? ay : 1);
    if (r > 32) r = 32;
    ang = (uint8_t)(64 - r);
  }
  if (dx < 0 && dy >= 0) ang = (uint8_t)(128 - ang);
  else if (dx < 0 && dy < 0) ang = (uint8_t)(128 + ang);
  else if (dx >= 0 && dy < 0) ang = (uint8_t)(256 - ang);
  return ang;
}

static void spawn_food_at(Game *g, int16_t x, int16_t y, bool big, uint8_t col, uint8_t val) {
  for (int i = 0; i < SLTH_MAX_FOOD; i++) {
    if (!g->food[i].active) {
      FoodOrb *f = &g->food[i];
      f->active = true;
      f->big = big;
      f->col = col % 9;
      f->val = val;
      f->phase = (uint8_t)(rng_next(g) & 255);
      f->x = x;
      f->y = y;
      return;
    }
  }
}

static void spawn_random_food(Game *g) {
  uint32_t r = rng_next(g);
  uint8_t a = (uint8_t)(r & 255);
  int rad = 20 + (int)((r >> 8) % (SLTH_ARENA_R - 55));
  int16_t x = (int16_t)((rad * cos256(a)) >> 8);
  int16_t y = (int16_t)((rad * sin256(a)) >> 8);
  uint8_t col = (uint8_t)((r >> 16) % 9);
  bool big = ((r >> 22) & 15) == 0;
  spawn_food_at(g, x, y, big, col, big ? 5 : 2);
}

static uint16_t len_to_segs(uint32_t len) {
  uint32_t s = 10 + len / 14;
  if (len > 400) s = 38 + (len - 400) / 24;
  if (len > 1800) s = 96 + (len - 1800) / 50;
  if (s > 165) s = 165;
  return (uint16_t)s;
}

static bool spawn_spot_safe(const Game *g, int idx, int bx, int by) {
  if (g->snakes[0].alive && idx != 0) {
    int px = g->snakes[0].x >> 8, py = g->snakes[0].y >> 8;
    int dx = bx - px, dy = by - py;
    if ((int32_t)dx * dx + (int32_t)dy * dy < 270 * 270) return false;
    int fx = px + ((cos256(g->snakes[0].angle) * 210) >> 8);
    int fy = py + ((sin256(g->snakes[0].angle) * 210) >> 8);
    int fdx = bx - fx, fdy = by - fy;
    if ((int32_t)fdx * fdx + (int32_t)fdy * fdy < 190 * 190) return false;
  }
  for (int o = 0; o < SLTH_MAX_SNAKES; o++) {
    if (o == idx || !g->snakes[o].alive) continue;
    int ox = g->snakes[o].x >> 8, oy = g->snakes[o].y >> 8;
    int dx = bx - ox, dy = by - oy;
    if ((int32_t)dx * dx + (int32_t)dy * dy < 110 * 110) return false;
  }
  return true;
}

static void spawn_slither(Game *g, int idx, bool is_player, bool giant) {
  Slither *s = &g->snakes[idx];
  memset(s, 0, sizeof(*s));
  s->alive = true;
  s->is_player = is_player;
  s->invuln_t = is_player ? 160 : 40;

  if (is_player) {
    s->skin = g->skin_cur % SLTH_SKIN_COUNT;
    s->cosmetic = g->cos_cur % SLTH_COS_COUNT;
    s->x = 0;
    s->y = 0;
    s->angle = 0;
    s->target_ang = 0;
    s->length = 10;
    strncpy(s->name, "YOU", sizeof(s->name) - 1);
  } else {
    uint32_t r = rng_next(g);
    int best_x = 0, best_y = 0;
    uint8_t best_a = 0;
    int32_t best_d2 = -1;
    int px = g->snakes[0].alive ? (g->snakes[0].x >> 8) : 0;
    int py = g->snakes[0].alive ? (g->snakes[0].y >> 8) : 0;
    for (int tries = 0; tries < 20; tries++) {
      uint32_t tr = rng_next(g);
      uint8_t a = (uint8_t)((tries == 0 ? idx * 17 : (int)(tr & 255)) + ((tr >> 2) & 15));
      int rad = 290 + (int)((tr >> 8) % (SLTH_ARENA_R - 350));
      int cx = (rad * cos256(a)) >> 8;
      int cy = (rad * sin256(a)) >> 8;
      int dx = cx - px, dy = cy - py;
      int32_t d2 = (int32_t)dx * dx + (int32_t)dy * dy;
      if (d2 > best_d2) { best_d2 = d2; best_x = cx; best_y = cy; best_a = a; }
      if (spawn_spot_safe(g, idx, cx, cy)) { best_x = cx; best_y = cy; best_a = a; break; }
    }
    s->x = Q8(best_x);
    s->y = Q8(best_y);
    s->angle = (uint8_t)(best_a + ((idx & 1) ? 64 : 192));
    s->target_ang = s->angle;
    s->skin = giant ? (uint8_t)(8 + (idx % 8)) : (uint8_t)((r >> 20) % SLTH_SKIN_COUNT);
    s->cosmetic = ((r >> 25) & 3) == 0 ? (uint8_t)(1 + ((r >> 12) % (SLTH_COS_COUNT - 1))) : 0;
    if (giant) {
      static const uint32_t GIANT_LEN[3] = { 240u, 460u, 780u };
      s->length = GIANT_LEN[(idx - 1) % 3] + (uint32_t)((r >> 4) % 90);
    } else {
      s->length = 14u + (uint32_t)((r >> 4) % 130);
    }
    strncpy(s->name, BOT_NAMES[(idx - 1) % 15], sizeof(s->name) - 1);
  }

  s->seg_count = len_to_segs(s->length);
  int dx = cos256(s->angle), dy = sin256(s->angle);
  for (int t = 0; t < SLTH_TRAIL_LEN; t++) {
    s->trail[t].x = (int16_t)((s->x >> 8) - ((t * dx) >> 7));
    s->trail[t].y = (int16_t)((s->y >> 8) - ((t * dy) >> 7));
  }
  s->trail_head = 0;
}

static void update_rankings(Game *g) {
  int idxs[SLTH_MAX_SNAKES], n = 0;
  for (int i = 0; i < SLTH_MAX_SNAKES; i++) {
    if (g->snakes[i].alive) idxs[n++] = i;
  }
  for (int i = 1; i < n; i++) {
    int k = idxs[i], j = i - 1;
    while (j >= 0 && g->snakes[idxs[j]].length < g->snakes[k].length) {
      idxs[j + 1] = idxs[j];
      j--;
    }
    idxs[j + 1] = k;
  }
  g->alive_count = (uint8_t)n;
  g->leader_count = (uint8_t)(n < 5 ? n : 5);
  for (int i = 0; i < g->leader_count; i++) g->leader_order[i] = (uint8_t)idxs[i];
  g->top_idx = n > 0 ? (int8_t)idxs[0] : -1;
  g->player_rank = (uint8_t)n;
  for (int i = 0; i < n; i++) {
    if (idxs[i] == 0) { g->player_rank = (uint8_t)(i + 1); break; }
  }
}

void game_init(Game *g) {
  memset(g, 0, sizeof(*g));
  g->rng = 0x5174E026u;
  save_load(&g->save);
  g->skin_cur = g->save.skin_id < SLTH_SKIN_COUNT ? g->save.skin_id : 0;
  g->cos_cur  = g->save.cos_id < SLTH_COS_COUNT ? g->save.cos_id : 0;
  g->screen = SCR_TITLE;
  for (int i = 1; i < 10; i++) spawn_slither(g, i, false, i <= 2);
  for (int i = 0; i < 120; i++) spawn_random_food(g);
}

void game_start(Game *g) {
  memset(g->snakes, 0, sizeof(g->snakes));
  memset(g->food, 0, sizeof(g->food));
  g->killed_by[0] = 0;
  g->play_ticks = 0;

  spawn_slither(g, 0, true, false);
  for (int i = 1; i < SLTH_MAX_SNAKES; i++) {
    spawn_slither(g, i, false, i <= 3); /* 3 giant coil snakes right from the start! */
  }
  for (int i = 0; i < 200; i++) spawn_random_food(g);

  g->cam_x = -SCR_W / 2;
  g->cam_y = -SCR_H / 2;
  update_rankings(g);

  g->save.games_played++;
  g->save.skin_id = g->skin_cur;
  g->save.cos_id  = g->cos_cur;
  save_store(&g->save);
  g->screen = SCR_PLAY;
}

static void kill_slither(Game *g, int victim_idx, int killer_idx) {
  Slither *v = &g->snakes[victim_idx];
  if (!v->alive) return;

  /* Compute player's true rank BEFORE marking them dead! */
  uint8_t rank_before = g->player_rank;
  if (v->is_player) {
    update_rankings(g);
    rank_before = g->player_rank;
  }

  v->alive = false;

  /* Burst into lush glowing trail of pulsing death orbs in the victim's own skin colors! */
  int drops = v->seg_count;
  if (drops > 44) drops = 44;
  uint8_t val = (v->length >= 320) ? 16 : ((v->length >= 140) ? 12 : 9);
  for (int s = 0; s < drops; s++) {
    int ti = (v->trail_head + SLTH_TRAIL_LEN - s * 3) % SLTH_TRAIL_LEN;
    uint8_t col = skin_seg_color(v->skin, s) % 9;
    int16_t ox = (int16_t)(v->trail[ti].x + (int)((rng_next(g) % 11) - 5));
    int16_t oy = (int16_t)(v->trail[ti].y + (int)((rng_next(g) % 11) - 5));
    spawn_food_at(g, ox, oy, true, col, val);
  }

  if (killer_idx >= 0 && killer_idx < SLTH_MAX_SNAKES && g->snakes[killer_idx].alive) {
    g->snakes[killer_idx].kills++;
    if (g->snakes[killer_idx].is_player) g->save.total_kills++;
  }

  if (v->is_player) {
    g->final_len = v->length;
    g->final_rank = rank_before;
    g->final_kills = v->kills;
    if (killer_idx >= 0 && killer_idx < SLTH_MAX_SNAKES) {
      strncpy(g->killed_by, g->snakes[killer_idx].name, sizeof(g->killed_by) - 1);
    } else {
      strncpy(g->killed_by, "RED WALL", sizeof(g->killed_by) - 1);
    }
    if (v->length > g->save.best_length) g->save.best_length = v->length;
    if (g->final_rank > 0 && g->final_rank < g->save.best_rank) g->save.best_rank = g->final_rank;
    save_store(&g->save);
    g->screen = SCR_GAMEOVER;
  }
}

static void step_ai(Game *g, int idx) {
  Slither *s = &g->snakes[idx];
  int sx = s->x >> 8, sy = s->y >> 8;

  /* 1. Red arena wall avoidance */
  int32_t d2 = (int32_t)sx * sx + (int32_t)sy * sy;
  if (d2 > (int32_t)(SLTH_ARENA_R - 95) * (SLTH_ARENA_R - 95)) {
    s->target_ang = atan2_256(-sx, -sy);
    s->boosting = false;
    return;
  }

  /* 2. Obstacle avoidance: keep away from player forward lane during opening 4.5s, and look ahead safely */
  if (g->play_ticks < 270 && g->snakes[0].alive) {
    int px = (g->snakes[0].x >> 8) + ((cos256(g->snakes[0].angle) * 80) >> 8);
    int py = (g->snakes[0].y >> 8) + ((sin256(g->snakes[0].angle) * 80) >> 8);
    int pdx = sx - px, pdy = sy - py;
    if ((int32_t)pdx * pdx + (int32_t)pdy * pdy < 165 * 165) {
      s->target_ang = atan2_256(pdx, pdy);
      s->boosting = false;
      return;
    }
  }
  int lx = sx + ((cos256(s->angle) * 40) >> 8);
  int ly = sy + ((sin256(s->angle) * 40) >> 8);
  for (int o = 0; o < SLTH_MAX_SNAKES; o++) {
    if (o == idx || !g->snakes[o].alive) continue;
    Slither *os = &g->snakes[o];
    for (int k = 0; k < os->seg_count; k += 2) {
      int ti = (int)(((uint32_t)os->trail_head - (uint32_t)(k * 3)) & SLTH_TRAIL_MASK);
      int dx = lx - os->trail[ti].x;
      int dy = ly - os->trail[ti].y;
      if (dx * dx + dy * dy < 34 * 34) {
        s->target_ang = (uint8_t)(s->angle + ((idx & 1) ? 74 : 182));
        s->boosting = (s->length > 35 && (rng_next(g) & 7) == 0);
        return;
      }
    }
  }

  if (s->ai_timer > 0) { s->ai_timer--; return; }
  s->ai_timer = 15 + (uint8_t)(rng_next(g) & 15);

  /* 3. Seek nearest big glowing death-orb feast or dense food */
  int best_i = -1;
  int32_t best_d = 190 * 190;
  for (int i = 0; i < SLTH_MAX_FOOD; i++) {
    if (!g->food[i].active) continue;
    int dx = g->food[i].x - sx, dy = g->food[i].y - sy;
    int32_t fd = (int32_t)dx * dx + (int32_t)dy * dy;
    if (g->food[i].big) fd /= 4;
    if (fd < best_d) { best_d = fd; best_i = i; }
  }
  if (best_i >= 0) {
    s->target_ang = atan2_256(g->food[best_i].x - sx, g->food[best_i].y - sy);
    s->boosting = (g->food[best_i].big && s->length > 40 && best_d > 30 * 30);
  } else {
    s->target_ang = (uint8_t)(s->angle + (int)((rng_next(g) % 55) - 27));
    s->boosting = false;
  }
}

static void step_world(Game *g, uint32_t keys, bool playable) {
  /* Respawn defeated AI snakes */
  for (int i = 1; i < SLTH_MAX_SNAKES; i++) {
    if (!g->snakes[i].alive && (rng_next(g) & 63) == 0) {
      spawn_slither(g, i, false, i <= 3);
    }
  }

  /* Maintain food density */
  int fc = 0;
  for (int i = 0; i < SLTH_MAX_FOOD; i++) if (g->food[i].active) fc++;
  if (fc < 185) spawn_random_food(g);

  /* Player smooth 360-degree steering + boost */
  if (playable && g->snakes[0].alive) {
    Slither *p = &g->snakes[0];
    int dx = 0, dy = 0;
    if (keys & KEY_RIGHT) dx += 1;
    if (keys & KEY_LEFT)  dx -= 1;
    if (keys & KEY_DOWN)  dy += 1;
    if (keys & KEY_UP)    dy -= 1;
    if (dx != 0 || dy != 0) p->target_ang = atan2_256(dx, dy);
    p->boosting = ((keys & (KEY_OK | KEY_BOOST)) != 0) && (p->length > 12);
  }

  /* Step all alive snakes */
  for (int i = 0; i < SLTH_MAX_SNAKES; i++) {
    Slither *s = &g->snakes[i];
    if (!s->alive) continue;
    if (s->invuln_t > 0) s->invuln_t--;
    if (!s->is_player) step_ai(g, i);

    /* Authentic Slither.io: giant thick snakes turn slightly wider than nimble small snakes! */
    int8_t diff = (int8_t)(s->target_ang - s->angle);
    int max_turn = (s->length >= 180) ? 5 : 7;
    if (diff > max_turn) diff = (int8_t)max_turn;
    else if (diff < -max_turn) diff = (int8_t)-max_turn;
    s->angle = (uint8_t)(s->angle + diff);

    int32_t old_x = s->x, old_y = s->y;
    /* Authentic slither.io game.js speed ratio: boost = 2.5x cruise! */
    int spd = s->boosting ? 1150 : 460;
    s->x += (cos256(s->angle) * spd) >> 8;
    s->y += (sin256(s->angle) * spd) >> 8;

    /* Push interpolated points when boosting so spheres stay tight at 2.5x speed! */
    if (s->boosting) {
      s->trail_head = (uint16_t)((s->trail_head + 1) % SLTH_TRAIL_LEN);
      s->trail[s->trail_head].x = (int16_t)((old_x + (s->x - old_x) / 3) >> 8);
      s->trail[s->trail_head].y = (int16_t)((old_y + (s->y - old_y) / 3) >> 8);
      s->trail_head = (uint16_t)((s->trail_head + 1) % SLTH_TRAIL_LEN);
      s->trail[s->trail_head].x = (int16_t)((old_x + ((s->x - old_x) * 2) / 3) >> 8);
      s->trail[s->trail_head].y = (int16_t)((old_y + ((s->y - old_y) * 2) / 3) >> 8);
    }
    s->trail_head = (uint16_t)((s->trail_head + 1) % SLTH_TRAIL_LEN);
    s->trail[s->trail_head].x = (int16_t)(s->x >> 8);
    s->trail[s->trail_head].y = (int16_t)(s->y >> 8);

    /* Boost sheds glowing tail food orb every ~12 frames */
    if (s->boosting && s->length > 12) {
      s->boost_drop++;
      if (s->boost_drop >= 12) {
        s->boost_drop = 0;
        s->length -= 1;
        s->seg_count = len_to_segs(s->length);
        int ti = (s->trail_head + SLTH_TRAIL_LEN - s->seg_count * 3) % SLTH_TRAIL_LEN;
        spawn_food_at(g, s->trail[ti].x, s->trail[ti].y, false, skin_seg_color(s->skin, 0) % 9, 2);
      }
    }

    int hx = s->x >> 8, hy = s->y >> 8;

    /* Red boundary wall check */
    if ((int32_t)hx * hx + (int32_t)hy * hy >= (int32_t)(SLTH_ARENA_R - 8) * (SLTH_ARENA_R - 8)) {
      if (playable) kill_slither(g, i, -1);
      else s->target_ang = atan2_256(-hx, -hy);
      continue;
    }

    /* Mouth suck-in & eating luminous food orbs */
    bool thick = (s->length >= 180);
    int eat_r2  = thick ? (16 * 16) : (13 * 13);
    int pull_r2 = thick ? (32 * 32) : (26 * 26);
    for (int j = 0; j < SLTH_MAX_FOOD; j++) {
      FoodOrb *f = &g->food[j];
      if (!f->active) continue;
      int dx = f->x - hx, dy = f->y - hy;
      int32_t fd = (int32_t)dx * dx + (int32_t)dy * dy;
      if (fd <= eat_r2) {
        f->active = false;
        s->length += f->val;
        s->seg_count = len_to_segs(s->length);
      } else if (fd <= pull_r2) {
        /* Signature Slither.io smooth orb suck-in toward mouth! */
        f->x -= (int16_t)(dx / 4);
        f->y -= (int16_t)(dy / 4);
      }
    }
  }

  /* Head-to-body collisions (self-overlap is always safe!) */
  if (playable) {
    for (int i = 0; i < SLTH_MAX_SNAKES; i++) {
      Slither *a = &g->snakes[i];
      if (!a->alive || a->invuln_t > 0) continue;
      int hx = a->x >> 8, hy = a->y >> 8;
      for (int o = 0; o < SLTH_MAX_SNAKES; o++) {
        if (o == i || !g->snakes[o].alive) continue;
        Slither *b = &g->snakes[o];
        int hr = (b->length >= 600) ? 18 : ((b->length >= 300) ? 15 : ((b->length >= 120) ? 13 : 11));
        int hr2 = hr * hr;
        for (int k = 0; k < b->seg_count; k++) {
          int ti = (int)(((uint32_t)b->trail_head - (uint32_t)(k * 3)) & SLTH_TRAIL_MASK);
          int dx = hx - b->trail[ti].x;
          int dy = hy - b->trail[ti].y;
          if (dx * dx + dy * dy <= hr2) {
            kill_slither(g, i, o);
            break;
          }
        }
        if (!a->alive) break;
      }
    }
  }

  /* Smooth camera */
  if (playable && g->snakes[0].alive) {
    int tx = (g->snakes[0].x >> 8) - SCR_W / 2;
    int ty = (g->snakes[0].y >> 8) - SCR_H / 2;
    g->cam_x += (tx - g->cam_x) / 4;
    g->cam_y += (ty - g->cam_y) / 4;
  } else {
    g->cam_x = (cos256((uint8_t)(g->tick >> 2)) * 110) >> 8;
    g->cam_y = (sin256((uint8_t)(g->tick >> 2)) * 110) >> 8;
  }
  if ((g->tick & 7) == 0) update_rankings(g);
}

void game_step(Game *g, uint32_t keys) {
  uint32_t pressed = keys & ~g->prev_keys;
  g->prev_keys = keys;
  g->tick++;

  if (pressed & KEY_HOME) {
    if (g->screen == SCR_PLAY || g->screen == SCR_PAUSE || g->screen == SCR_CONFIRM_QUIT) {
      if (g->snakes[0].alive && g->snakes[0].length > g->save.best_length)
        g->save.best_length = g->snakes[0].length;
      if (g->snakes[0].alive && g->player_rank > 0 && g->player_rank < g->save.best_rank)
        g->save.best_rank = g->player_rank;
    }
    g->save.skin_id = g->skin_cur;
    g->save.cos_id  = g->cos_cur;
    save_store(&g->save);
    g->want_exit = true;
    return;
  }

  switch (g->screen) {
    case SCR_TITLE:
      step_world(g, 0, false);
      /* Spatial title navigation: 0=PLAY (top), 1=Skin (left), 3=HowTo (mid), 4=Credits (bot), 2=Hat (right) */
      if (pressed & KEY_DOWN) {
        if (g->menu_cur == 0) g->menu_cur = 3;
        else if (g->menu_cur == 3) g->menu_cur = 4;
        else if (g->menu_cur == 4) g->menu_cur = 0;
        else g->menu_cur = 4;
      } else if (pressed & KEY_UP) {
        if (g->menu_cur == 0) g->menu_cur = 4;
        else if (g->menu_cur == 4) g->menu_cur = 3;
        else g->menu_cur = 0;
      } else if (pressed & KEY_LEFT) {
        if (g->menu_cur == 2) g->menu_cur = 3;
        else if (g->menu_cur != 1) g->menu_cur = 1;
      } else if (pressed & KEY_RIGHT) {
        if (g->menu_cur == 1) g->menu_cur = 3;
        else if (g->menu_cur != 2) g->menu_cur = 2;
      }
      if (pressed & KEY_OK) {
        if (g->menu_cur == 0) game_start(g);
        else if (g->menu_cur == 1) { g->skin_tab = 0; g->screen = SCR_SKINS; }
        else if (g->menu_cur == 2) { g->skin_tab = 1; g->screen = SCR_SKINS; }
        else if (g->menu_cur == 3) { g->ret_screen = SCR_TITLE; g->screen = SCR_HOWTO; }
        else { g->ret_screen = SCR_TITLE; g->screen = SCR_CREDITS; }
      }
      break;

    case SCR_SKINS:
      if (pressed & (KEY_UP | KEY_DOWN)) g->skin_tab ^= 1;
      if (pressed & KEY_LEFT) {
        if (g->skin_tab == 0) g->skin_cur = (g->skin_cur + SLTH_SKIN_COUNT - 1) % SLTH_SKIN_COUNT;
        else g->cos_cur = (g->cos_cur + SLTH_COS_COUNT - 1) % SLTH_COS_COUNT;
      }
      if (pressed & KEY_RIGHT) {
        if (g->skin_tab == 0) g->skin_cur = (g->skin_cur + 1) % SLTH_SKIN_COUNT;
        else g->cos_cur = (g->cos_cur + 1) % SLTH_COS_COUNT;
      }
      if (pressed & (KEY_OK | KEY_BACK)) {
        g->save.skin_id = g->skin_cur;
        g->save.cos_id  = g->cos_cur;
        save_store(&g->save);
        g->screen = SCR_TITLE;
      }
      break;

    case SCR_HOWTO:
    case SCR_CREDITS:
      if (pressed & (KEY_OK | KEY_BACK)) g->screen = g->ret_screen;
      break;

    case SCR_PAUSE:
      if (pressed & KEY_UP)   g->pause_cur = (g->pause_cur + 3) % 4;
      if (pressed & KEY_DOWN) g->pause_cur = (g->pause_cur + 1) % 4;
      if (pressed & KEY_BACK) g->screen = SCR_PLAY;
      if (pressed & KEY_OK) {
        if (g->pause_cur == 0) g->screen = SCR_PLAY;
        else if (g->pause_cur == 1) { g->ret_screen = SCR_PAUSE; g->screen = SCR_HOWTO; }
        else if (g->pause_cur == 2) { g->ret_screen = SCR_PAUSE; g->screen = SCR_CREDITS; }
        else { g->confirm_cur = 0; g->screen = SCR_CONFIRM_QUIT; }
      }
      break;

    case SCR_CONFIRM_QUIT:
      if (pressed & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN)) g->confirm_cur ^= 1;
      if (pressed & KEY_BACK) g->screen = SCR_PAUSE;
      if (pressed & KEY_OK) {
        if (g->confirm_cur == 0) {
          g->screen = SCR_PAUSE;
        } else {
          if (g->snakes[0].alive && g->snakes[0].length > g->save.best_length)
            g->save.best_length = g->snakes[0].length;
          save_store(&g->save);
          g->snakes[0].alive = false;
          g->snakes[0].boosting = false;
          g->screen = SCR_TITLE;
        }
      }
      break;

    case SCR_GAMEOVER:
      if (pressed & KEY_OK) game_start(g);
      else if (pressed & KEY_BACK) {
        g->snakes[0].alive = false;
        g->snakes[0].boosting = false;
        g->screen = SCR_TITLE;
      }
      break;

    case SCR_PLAY:
      if (pressed & KEY_BACK) {
        g->pause_cur = 0;
        g->screen = SCR_PAUSE;
        return;
      }
      g->play_ticks++;
      step_world(g, keys, true);
      break;
  }
}
