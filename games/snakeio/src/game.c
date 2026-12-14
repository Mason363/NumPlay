#include "game.h"
#include "plat.h"
#include <string.h>

#define Q8(v) ((int32_t)((v) * 256))
#define ABS(v) ((v) < 0 ? -(v) : (v))

static uint16_t rgb(int r, int g, int b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

const char *SIO_SKIN_NAMES[SIO_SKIN_COUNT] = {
  "YELLOW", "BLUE", "TEAL", "RED", "ORANGE", "PURPLE", "GREEN", "PINK",
  "WHITE", "BLACK", "FIRE", "ICE", "DINO", "ROBOT", "CAT", "DEMON"
};

static const char *BOT_NAMES[11] = {
  "VIPER", "COBRA", "MAMBA", "HYDRA", "NOVA", "BLAZE",
  "FROST", "REX", "APEX", "FANG", "ZAP"
};

/* Quarter-wave sine LUT (0..64 -> 0..256) */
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

int cos256(uint8_t a) {
  return sin256((uint8_t)(a + 64));
}

static uint32_t rng_next(Game *g) {
  uint32_t x = g->rng ? g->rng : 0xA511E9B3u;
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
    int ratio = (ay * 32) / (ax ? ax : 1);
    if (ratio > 32) ratio = 32;
    ang = (uint8_t)ratio;
  } else {
    int ratio = (ax * 32) / (ay ? ay : 1);
    if (ratio > 32) ratio = 32;
    ang = (uint8_t)(64 - ratio);
  }
  if (dx < 0 && dy >= 0) ang = (uint8_t)(128 - ang);
  else if (dx < 0 && dy < 0) ang = (uint8_t)(128 + ang);
  else if (dx >= 0 && dy < 0) ang = (uint8_t)(256 - ang);
  return ang;
}

static void set_banner(Game *g, const char *txt, uint16_t col, uint8_t frames) {
  strncpy(g->banner_txt, txt, sizeof(g->banner_txt) - 1);
  g->banner_txt[sizeof(g->banner_txt) - 1] = 0;
  g->banner_col = col;
  g->banner_t = frames;
}

static void spawn_pellet_at(Game *g, int16_t x, int16_t y, uint8_t kind, uint8_t col, uint8_t val) {
  for (int i = 0; i < SIO_MAX_PELLETS; i++) {
    if (!g->pellets[i].active) {
      Pellet *p = &g->pellets[i];
      p->active = true;
      p->kind = kind;
      p->col = col % 7;
      p->val = val;
      p->x = x;
      p->y = y;
      if (kind == PEL_ROAM) {
        uint8_t a = (uint8_t)(rng_next(g) & 255);
        p->vx = (int8_t)((cos256(a) * 2) >> 8);
        p->vy = (int8_t)((sin256(a) * 2) >> 8);
        if (p->vx == 0 && p->vy == 0) p->vx = 2;
      } else {
        p->vx = p->vy = 0;
      }
      return;
    }
  }
}

static void spawn_random_pellet(Game *g, uint8_t kind) {
  uint32_t r = rng_next(g);
  uint8_t a = (uint8_t)(r & 255);
  int rad = 30 + (int)((r >> 8) % (SIO_ARENA_R - 70));
  int16_t x = (int16_t)((rad * cos256(a)) >> 8);
  int16_t y = (int16_t)((rad * sin256(a)) >> 8);
  uint8_t col = (uint8_t)((r >> 16) % 7);
  uint8_t val = (kind == PEL_ROAM) ? 50 : ((kind == PEL_NORMAL) ? (3 + ((r >> 20) & 3)) : 12);
  spawn_pellet_at(g, x, y, kind, col, val);
}

static uint16_t score_to_segs(uint32_t sc, bool boss) {
  uint32_t s = 10 + sc / 14;
  if (sc > 500) s = 45 + (sc - 500) / 28;
  if (sc > 2000) s = 98 + (sc - 2000) / 55;
  if (boss) s += 28;
  if (s > 165) s = 165;
  return (uint16_t)s;
}

static bool spawn_spot_safe(const Game *g, int idx, int bx, int by) {
  /* Keep bots well away from the player and their forward lane */
  if (g->snakes[0].alive && idx != 0) {
    int px = g->snakes[0].x >> 8, py = g->snakes[0].y >> 8;
    int dx = bx - px, dy = by - py;
    if ((int32_t)dx * dx + (int32_t)dy * dy < 260 * 260) return false;
    int fx = px + ((cos256(g->snakes[0].angle) * 200) >> 8);
    int fy = py + ((sin256(g->snakes[0].angle) * 200) >> 8);
    int fdx = bx - fx, fdy = by - fy;
    if ((int32_t)fdx * fdx + (int32_t)fdy * fdy < 180 * 180) return false;
  }
  for (int o = 0; o < SIO_MAX_SNAKES; o++) {
    if (o == idx || !g->snakes[o].alive) continue;
    int ox = g->snakes[o].x >> 8, oy = g->snakes[o].y >> 8;
    int dx = bx - ox, dy = by - oy;
    if ((int32_t)dx * dx + (int32_t)dy * dy < 110 * 110) return false;
  }
  return true;
}

static void place_charge_zone(Game *g) {
  uint32_t r = rng_next(g);
  uint8_t a = (uint8_t)(r & 255);
  int rad = 120 + (int)((r >> 8) % (SIO_ARENA_R - 220));
  g->charge_x = (int16_t)((rad * cos256(a)) >> 8);
  g->charge_y = (int16_t)((rad * sin256(a)) >> 8);
  g->charge_pct = 0;
}

static void spawn_snake(Game *g, int idx, bool player, bool boss) {
  Snake *s = &g->snakes[idx];
  memset(s, 0, sizeof(*s));
  s->alive = true;
  s->is_player = player;
  s->is_boss = boss;
  s->invuln_t = player ? 155 : 40;

  if (player) {
    s->skin = g->skin_cur % SIO_SKIN_COUNT;
    s->x = 0;
    s->y = 0;
    s->angle = 0;
    s->target_ang = 0;
    s->score = 25;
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
      uint8_t a = (uint8_t)((tries == 0 ? idx * 23 : (int)(tr & 255)) + ((tr >> 2) & 15));
      int rad = boss ? (300 + (int)((tr >> 8) % 180)) : (290 + (int)((tr >> 8) % (SIO_ARENA_R - 350)));
      int cx = (rad * cos256(a)) >> 8;
      int cy = (rad * sin256(a)) >> 8;
      int dx = cx - px, dy = cy - py;
      int32_t d2 = (int32_t)dx * dx + (int32_t)dy * dy;
      if (d2 > best_d2) { best_d2 = d2; best_x = cx; best_y = cy; best_a = a; }
      if (spawn_spot_safe(g, idx, cx, cy)) { best_x = cx; best_y = cy; best_a = a; break; }
    }
    s->x = Q8(best_x);
    s->y = Q8(best_y);
    /* Face tangentially around the arena so newly spawned bots never cut into the center */
    s->angle = (uint8_t)(best_a + ((idx & 1) ? 64 : 192));
    s->target_ang = s->angle;
    if (boss) {
      s->skin = (r & 1) ? 15 : 10;
      s->score = 650 + (uint32_t)((r >> 12) % 240);
      g->boss_hp = 3;
      place_charge_zone(g);
      strncpy(s->name, "REAPER", sizeof(s->name) - 1);
    } else {
      s->skin = (uint8_t)((r >> 20) % SIO_SKIN_COUNT);
      s->score = 20 + (uint32_t)((r >> 4) % 160);
      strncpy(s->name, BOT_NAMES[(idx - 1) % 11], sizeof(s->name) - 1);
    }
  }

  s->seg_count = score_to_segs(s->score, boss);
  int dx = cos256(s->angle), dy = sin256(s->angle);
  for (int t = 0; t < SIO_TRAIL_LEN; t++) {
    s->trail[t].x = (int16_t)((s->x >> 8) - ((t * dx) >> 7));
    s->trail[t].y = (int16_t)((s->y >> 8) - ((t * dy) >> 7));
  }
  s->trail_head = 0;
  s->trail_used = SIO_TRAIL_LEN;
}

static void update_leaderboard(Game *g) {
  int idxs[SIO_MAX_SNAKES];
  int n = 0;
  for (int i = 0; i < SIO_MAX_SNAKES; i++) {
    if (g->snakes[i].alive) idxs[n++] = i;
  }
  /* Simple insertion sort descending by score */
  for (int i = 1; i < n; i++) {
    int key = idxs[i], j = i - 1;
    while (j >= 0 && g->snakes[idxs[j]].score < g->snakes[key].score) {
      idxs[j + 1] = idxs[j];
      j--;
    }
    idxs[j + 1] = key;
  }
  g->leader_count = (uint8_t)(n < 5 ? n : 5);
  for (int i = 0; i < g->leader_count; i++) g->leader_order[i] = (uint8_t)idxs[i];
  g->crown_idx = n > 0 ? (int8_t)idxs[0] : -1;
}

void game_init(Game *g) {
  memset(g, 0, sizeof(*g));
  g->rng = 0x51A4E301u;
  save_load(&g->save);
  g->skin_cur = g->save.skin_id < SIO_SKIN_COUNT ? g->save.skin_id : 0;
  g->mode = MODE_CLASSIC;
  g->screen = SCR_TITLE;
  /* Populate live background demo snakes for the title screen */
  for (int i = 1; i < 8; i++) spawn_snake(g, i, false, false);
  for (int i = 0; i < 90; i++) spawn_random_pellet(g, PEL_NORMAL);
}

void game_start(Game *g, uint8_t mode) {
  (void)mode;
  g->mode = MODE_CLASSIC;
  memset(g->snakes, 0, sizeof(g->snakes));
  memset(g->pellets, 0, sizeof(g->pellets));
  g->boss_cd = 26 * 60;
  g->boss_hp = 0;
  g->charge_pct = 0;
  g->bolt_t = 0;
  g->killed_by[0] = 0;
  g->play_ticks = 0;

  spawn_snake(g, 0, true, false);
  for (int i = 1; i < SIO_MAX_SNAKES - 1; i++) spawn_snake(g, i, false, false);
  for (int i = 0; i < 165; i++) spawn_random_pellet(g, PEL_NORMAL);
  for (int i = 0; i < 4; i++) spawn_random_pellet(g, PEL_ROAM);

  g->cam_x = -SCR_W / 2;
  g->cam_y = -SCR_H / 2;
  update_leaderboard(g);
  g->banner_t = 0;

  g->save.games_played++;
  g->save.skin_id = g->skin_cur;
  g->save.mode = g->mode;
  save_store(&g->save);
  g->screen = SCR_PLAY;
}

static void kill_snake(Game *g, int victim_idx, int killer_idx) {
  Snake *v = &g->snakes[victim_idx];
  if (!v->alive) return;
  v->alive = false;

  /* Burst victim body into high-value glowing feast pellets! */
  int drop_segs = v->seg_count;
  if (drop_segs > 42) drop_segs = 42;
  uint8_t pel_col = (uint8_t)(v->skin % 7);
  for (int s = 0; s < drop_segs; s++) {
    int ti = (v->trail_head + SIO_TRAIL_LEN - s * 3) % SIO_TRAIL_LEN;
    int16_t px = (int16_t)(v->trail[ti].x + (int)((rng_next(g) % 9) - 4));
    int16_t py = (int16_t)(v->trail[ti].y + (int)((rng_next(g) % 9) - 4));
    spawn_pellet_at(g, px, py, v->is_boss ? PEL_ROAM : PEL_FEAST, pel_col, v->is_boss ? 50 : 16);
  }

  if (killer_idx >= 0 && killer_idx < SIO_MAX_SNAKES && g->snakes[killer_idx].alive) {
    Snake *k = &g->snakes[killer_idx];
    k->kills++;
    uint32_t bonus = v->is_boss ? 250u : 25u;
    k->score += bonus;
    k->seg_count = score_to_segs(k->score, k->is_boss);

    if (k->is_player) {
      g->save.total_kills++;
      if (v->is_boss) {
        g->save.bosses_slain++;
        set_banner(g, "REAPER DEFEATED!", rgb(255, 210, 40), 75);
      } else {
        set_banner(g, "ELIMINATION!", rgb(90, 255, 130), 40);
      }
    }
  }

  if (v->is_player) {
    uint8_t rank = 1;
    for (int i = 1; i < SIO_MAX_SNAKES; i++) {
      if (g->snakes[i].alive && g->snakes[i].score > v->score) rank++;
    }
    g->final_rank = rank;
    g->final_score = v->score;
    g->final_kills = v->kills;
    if (killer_idx >= 0 && killer_idx < SIO_MAX_SNAKES) {
      strncpy(g->killed_by, g->snakes[killer_idx].name, sizeof(g->killed_by) - 1);
    } else {
      strncpy(g->killed_by, "ARENA WALL", sizeof(g->killed_by) - 1);
    }
    if (v->score > g->save.best_score) g->save.best_score = v->score;
    if (v->kills > g->save.best_kills) g->save.best_kills = v->kills;
    save_store(&g->save);
    g->screen = SCR_GAMEOVER;
  } else if (v->is_boss) {
    g->boss_hp = 0;
    g->boss_cd = 35 * 60;
  }
}

static void step_snake_ai(Game *g, int idx) {
  Snake *s = &g->snakes[idx];
  int sx = s->x >> 8, sy = s->y >> 8;

  /* 1. Arena wall avoidance */
  int32_t d2 = (int32_t)sx * sx + (int32_t)sy * sy;
  if (d2 > (int32_t)(SIO_ARENA_R - 75) * (SIO_ARENA_R - 75)) {
    s->target_ang = atan2_256(-sx, -sy);
    s->boosting = false;
    return;
  }

  /* 2. Obstacle avoidance: look ahead far enough so bots don't constantly suicide */
  int look_x = sx + ((cos256(s->angle) * 42) >> 8);
  int look_y = sy + ((sin256(s->angle) * 42) >> 8);
  /* During opening 4.5s, bots also steer clear of player's forward lane */
  if (g->play_ticks < 270 && g->snakes[0].alive) {
    int px = (g->snakes[0].x >> 8) + ((cos256(g->snakes[0].angle) * 80) >> 8);
    int py = (g->snakes[0].y >> 8) + ((sin256(g->snakes[0].angle) * 80) >> 8);
    int pdx = sx - px, pdy = sy - py;
    if ((int32_t)pdx * pdx + (int32_t)pdy * pdy < 160 * 160) {
      s->target_ang = atan2_256(pdx, pdy);
      s->boosting = false;
      return;
    }
  }
  for (int o = 0; o < SIO_MAX_SNAKES; o++) {
    if (o == idx || !g->snakes[o].alive) continue;
    Snake *os = &g->snakes[o];
    int segs = os->seg_count;
    for (int k = 0; k < segs; k += 2) {
      int ti = (int)(((uint32_t)os->trail_head - (uint32_t)(k * 3)) & SIO_TRAIL_MASK);
      int dx = look_x - os->trail[ti].x;
      int dy = look_y - os->trail[ti].y;
      if (dx * dx + dy * dy < 34 * 34) {
        s->target_ang = (uint8_t)(s->angle + ((idx & 1) ? 74 : 182));
        s->boosting = false;
        return;
      }
    }
  }

  if (s->ai_timer > 0) {
    s->ai_timer--;
    return;
  }
  s->ai_timer = 14 + (uint8_t)(rng_next(g) & 15);

  /* 3. Occasional intercept on nearby smaller rival (never during opening grace period) */
  if (g->play_ticks >= 270 && (rng_next(g) & 3) == 0 && s->score > 60) {
    for (int o = 0; o < SIO_MAX_SNAKES; o++) {
      if (o == idx || !g->snakes[o].alive || g->snakes[o].is_boss) continue;
      if (o == 0 && g->snakes[0].invuln_t > 0) continue;
      int ox = (g->snakes[o].x >> 8) + ((cos256(g->snakes[o].angle) * 32) >> 8);
      int oy = (g->snakes[o].y >> 8) + ((sin256(g->snakes[o].angle) * 32) >> 8);
      int dx = ox - sx, dy = oy - sy;
      if (dx * dx + dy * dy < 85 * 85) {
        s->target_ang = atan2_256(dx, dy);
        s->boosting = ((rng_next(g) & 3) == 0);
        return;
      }
    }
  }

  /* 4. Seek nearest high-value pellet (feast/roam) */
  int best_i = -1;
  int32_t best_d = 190 * 190;
  for (int i = 0; i < SIO_MAX_PELLETS; i++) {
    if (!g->pellets[i].active) continue;
    int dx = g->pellets[i].x - sx;
    int dy = g->pellets[i].y - sy;
    int32_t pd = (int32_t)dx * dx + (int32_t)dy * dy;
    if (g->pellets[i].kind != PEL_NORMAL) pd /= 4;
    if (pd < best_d) {
      best_d = pd;
      best_i = i;
    }
  }
  if (best_i >= 0) {
    s->target_ang = atan2_256(g->pellets[best_i].x - sx, g->pellets[best_i].y - sy);
    s->boosting = (g->pellets[best_i].kind == PEL_FEAST && s->score > 45);
  } else {
    s->target_ang = (uint8_t)(s->angle + (int)((rng_next(g) % 61) - 30));
    s->boosting = false;
  }
}

static void step_world(Game *g, uint32_t keys, bool playable) {
  /* Respawn dead AI bots to keep arena lively */
  for (int i = 1; i < SIO_MAX_SNAKES - 1; i++) {
    if (!g->snakes[i].alive && (rng_next(g) & 63) == 0) {
      spawn_snake(g, i, false, false);
    }
  }

  /* Boss Reaper event timer + authentic charging-zone lightning bolt damage! */
  Snake *boss = &g->snakes[SIO_MAX_SNAKES - 1];
  if (playable && !boss->alive) {
    if (g->boss_cd > 0) g->boss_cd--;
    else {
      spawn_snake(g, SIO_MAX_SNAKES - 1, false, true);
      set_banner(g, "BOSS REAPER ALERT!", rgb(255, 80, 60), 90);
    }
  } else if (playable && boss->alive && g->snakes[0].alive) {
    int px = g->snakes[0].x >> 8, py = g->snakes[0].y >> 8;
    int cdx = px - g->charge_x, cdy = py - g->charge_y;
    if (cdx * cdx + cdy * cdy <= 36 * 36) {
      if (g->charge_pct < 100) g->charge_pct += 2;
      if (g->charge_pct >= 100) {
        g->bolt_t = 18;
        if (g->boss_hp > 1) {
          g->boss_hp--;
          set_banner(g, "LIGHTNING HIT!", rgb(100, 235, 255), 55);
          place_charge_zone(g);
        } else {
          kill_snake(g, SIO_MAX_SNAKES - 1, 0);
        }
      }
    } else if (g->charge_pct > 0) {
      g->charge_pct--;
    }
  }
  if (g->bolt_t > 0) g->bolt_t--;

  /* Maintain pellets & roaming stars */
  int active_pels = 0, active_roam = 0;
  for (int i = 0; i < SIO_MAX_PELLETS; i++) {
    Pellet *p = &g->pellets[i];
    if (!p->active) continue;
    active_pels++;
    if (p->kind == PEL_ROAM) {
      active_roam++;
      if ((g->tick & 1) == 0) {
        p->x += p->vx;
        p->y += p->vy;
        if ((int32_t)p->x * p->x + (int32_t)p->y * p->y > (int32_t)(SIO_ARENA_R - 45) * (SIO_ARENA_R - 45)) {
          p->vx = (int8_t)-p->vx;
          p->vy = (int8_t)-p->vy;
        }
      }
    }
  }
  if (active_pels < 155) spawn_random_pellet(g, PEL_NORMAL);
  if (playable && active_roam < 4 && (g->tick & 63) == 0) {
    spawn_random_pellet(g, PEL_ROAM);
  }
  if (g->banner_t > 0) g->banner_t--;

  /* Player input -> smooth 8-way steering + Boost */
  if (playable && g->snakes[0].alive) {
    Snake *p = &g->snakes[0];
    int dx = 0, dy = 0;
    if (keys & KEY_RIGHT) dx += 1;
    if (keys & KEY_LEFT)  dx -= 1;
    if (keys & KEY_DOWN)  dy += 1;
    if (keys & KEY_UP)    dy -= 1;
    if (dx != 0 || dy != 0) {
      p->target_ang = atan2_256(dx, dy);
    }
    bool want_boost = (keys & (KEY_OK | KEY_BOOST)) != 0;
    p->boosting = want_boost && (p->score > 25);
  }

  /* Step all alive snakes */
  for (int i = 0; i < SIO_MAX_SNAKES; i++) {
    Snake *s = &g->snakes[i];
    if (!s->alive) continue;
    if (s->invuln_t > 0) s->invuln_t--;
    if (!s->is_player) step_snake_ai(g, i);

    int8_t diff = (int8_t)(s->target_ang - s->angle);
    int max_turn = s->is_boss ? 4 : 7;
    if (diff > max_turn) diff = (int8_t)max_turn;
    else if (diff < -max_turn) diff = (int8_t)-max_turn;
    s->angle = (uint8_t)(s->angle + diff);

    int32_t old_x = s->x, old_y = s->y;
    int spd = s->boosting ? 940 : (s->is_boss ? 560 : 520);
    s->x += (cos256(s->angle) * spd) >> 8;
    s->y += (sin256(s->angle) * spd) >> 8;

    if (s->boosting) {
      s->trail_head = (uint16_t)((s->trail_head + 1) % SIO_TRAIL_LEN);
      s->trail[s->trail_head].x = (int16_t)((old_x + s->x) >> 9);
      s->trail[s->trail_head].y = (int16_t)((old_y + s->y) >> 9);
    }
    s->trail_head = (uint16_t)((s->trail_head + 1) % SIO_TRAIL_LEN);
    s->trail[s->trail_head].x = (int16_t)(s->x >> 8);
    s->trail[s->trail_head].y = (int16_t)(s->y >> 8);

    if (s->boosting) {
      s->boost_drop++;
      if (s->boost_drop >= 11 && s->score > 25) {
        s->boost_drop = 0;
        s->score -= 2;
        s->seg_count = score_to_segs(s->score, s->is_boss);
        int tail_i = (s->trail_head + SIO_TRAIL_LEN - s->seg_count * 3) % SIO_TRAIL_LEN;
        spawn_pellet_at(g, s->trail[tail_i].x, s->trail[tail_i].y, PEL_NORMAL, (uint8_t)(s->skin % 7), 4);
      }
    }

    int hx = s->x >> 8, hy = s->y >> 8;

    /* Arena boundary check */
    if ((int32_t)hx * hx + (int32_t)hy * hy >= (int32_t)(SIO_ARENA_R - 8) * (SIO_ARENA_R - 8)) {
      if (playable && !s->is_boss) kill_snake(g, i, -1);
      else s->target_ang = atan2_256(-hx, -hy);
      continue;
    }

    /* Eat pellets */
    int eat_r2 = s->is_boss ? 24 * 24 : (s->score >= 250 ? 18 * 18 : 15 * 15);
    for (int j = 0; j < SIO_MAX_PELLETS; j++) {
      Pellet *p = &g->pellets[j];
      if (!p->active) continue;
      int dx = p->x - hx, dy = p->y - hy;
      int32_t d2 = (int32_t)dx * dx + (int32_t)dy * dy;
      if (d2 <= eat_r2) {
        p->active = false;
        s->score += p->val;
        s->seg_count = score_to_segs(s->score, s->is_boss);
        if (s->is_player && p->kind == PEL_ROAM) {
          set_banner(g, "STAR BONUS +50!", rgb(255, 230, 60), 40);
        }
      }
    }
  }

  /* Head-to-body collisions (Reaper can only be hurt by charging-zone bolts!) */
  if (playable) {
    for (int i = 0; i < SIO_MAX_SNAKES; i++) {
      Snake *a = &g->snakes[i];
      if (!a->alive || a->invuln_t > 0 || a->is_boss) continue;
      int hx = a->x >> 8, hy = a->y >> 8;
      for (int o = 0; o < SIO_MAX_SNAKES; o++) {
        if (o == i || !g->snakes[o].alive) continue;
        Snake *b = &g->snakes[o];
        int b_scale = b->is_boss ? 420 : (256 + (int)((b->score > 20 ? ((b->score - 20) * 140u / 3000u > 140u ? 140u : (b->score - 20) * 140u / 3000u) : 0u)));
        int hr = (11 * b_scale + 128) >> 8;
        int hit_r2 = hr * hr;
        for (int k = 0; k < b->seg_count; k++) {
          int ti = (b->trail_head + SIO_TRAIL_LEN - k * 3) % SIO_TRAIL_LEN;
          int dx = hx - b->trail[ti].x;
          int dy = hy - b->trail[ti].y;
          if (dx * dx + dy * dy <= hit_r2) {
            kill_snake(g, i, o);
            break;
          }
        }
        if (!a->alive) break;
      }
    }
  }

  /* Update camera & leaderboard */
  if (playable && g->snakes[0].alive) {
    int tx = (g->snakes[0].x >> 8) - SCR_W / 2;
    int ty = (g->snakes[0].y >> 8) - SCR_H / 2;
    g->cam_x += (tx - g->cam_x) / 4;
    g->cam_y += (ty - g->cam_y) / 4;
  } else {
    g->cam_x = (cos256((uint8_t)(g->tick >> 2)) * 90) >> 8;
    g->cam_y = (sin256((uint8_t)(g->tick >> 2)) * 90) >> 8;
  }
  if ((g->tick & 7) == 0) update_leaderboard(g);
}

void game_step(Game *g, uint32_t keys) {
  uint32_t pressed = keys & ~g->prev_keys;
  g->prev_keys = keys;
  g->tick++;

  if (pressed & KEY_HOME) {
    if (g->screen == SCR_PLAY || g->screen == SCR_PAUSE || g->screen == SCR_CONFIRM_QUIT) {
      if (g->snakes[0].alive && g->snakes[0].score > g->save.best_score)
        g->save.best_score = g->snakes[0].score;
      if (g->snakes[0].alive && g->snakes[0].kills > g->save.best_kills)
        g->save.best_kills = g->snakes[0].kills;
    }
    g->save.skin_id = g->skin_cur;
    g->save.mode = g->mode;
    save_store(&g->save);
    g->want_exit = true;
    return;
  }

  switch (g->screen) {
    case SCR_TITLE:
      step_world(g, 0, false);
      if (pressed & KEY_UP) g->menu_cur = (g->menu_cur + 3) % 4;
      if (pressed & KEY_DOWN) g->menu_cur = (g->menu_cur + 1) % 4;
      if (pressed & KEY_OK) {
        if (g->menu_cur == 0) game_start(g, MODE_CLASSIC);
        else if (g->menu_cur == 1) g->screen = SCR_SKINS;
        else if (g->menu_cur == 2) { g->ret_screen = SCR_TITLE; g->screen = SCR_HOWTO; }
        else { g->ret_screen = SCR_TITLE; g->screen = SCR_CREDITS; }
      }
      break;

    case SCR_SKINS:
      if (pressed & KEY_LEFT)  g->skin_cur = (g->skin_cur + SIO_SKIN_COUNT - 1) % SIO_SKIN_COUNT;
      if (pressed & KEY_RIGHT) g->skin_cur = (g->skin_cur + 1) % SIO_SKIN_COUNT;
      if (pressed & KEY_UP)    g->skin_cur = (g->skin_cur + SIO_SKIN_COUNT - 4) % SIO_SKIN_COUNT;
      if (pressed & KEY_DOWN)  g->skin_cur = (g->skin_cur + 4) % SIO_SKIN_COUNT;
      if (pressed & (KEY_OK | KEY_BACK)) {
        g->save.skin_id = g->skin_cur;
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
          if (g->snakes[0].alive && g->snakes[0].score > g->save.best_score)
            g->save.best_score = g->snakes[0].score;
          save_store(&g->save);
          g->snakes[0].alive = false;
          g->snakes[0].boosting = false;
          g->screen = SCR_TITLE;
        }
      }
      break;

    case SCR_GAMEOVER:
      if (pressed & KEY_OK) game_start(g, g->mode);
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
