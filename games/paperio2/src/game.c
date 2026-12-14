#include "game.h"
#include "plat.h"
#include <string.h>

#define Q8(v) ((int32_t)((v) * 256))
#define ABS(v) ((v) < 0 ? -(v) : (v))

static uint16_t rgb(int r, int g, int b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

/* Exact color schemes from Paper.io 2 app-new-gm.js (#6abe30, #fe4a49, #64a1f4, #ffe066, #f77f00, #ff3377, #843b62, #68b0ab) */
const SkinPalette PIO_SKINS[PIO_SKIN_COUNT] = {
  /* 0 GREEN  #6abe30 */ { "GREEN",  0x6DE6, 0x43A3, 0xB7B3, 0xFFFF },
  /* 1 RED    #fe4a49 */ { "RED",    0xFA49, 0x9965, 0xFDB5, 0xFFFF },
  /* 2 BLUE   #64a1f4 */ { "BLUE",   0x651E, 0x3B12, 0xB69F, 0xFFFF },
  /* 3 YELLOW #ffe066 */ { "YELLOW", 0xFF0C, 0xA587, 0xFF96, 0x2104 },
  /* 4 ORANGE #f77f00 */ { "ORANGE", 0xF3E0, 0x9A60, 0xFDE9, 0x2104 },
  /* 5 PINK   #ff3377 */ { "PINK",   0xF9AE, 0x98E9, 0xFCDA, 0xFFFF },
  /* 6 PURPLE #843b62 */ { "PURPLE", 0x81CC, 0x5107, 0xC4F6, 0xFFFF },
  /* 7 TEAL   #68b0ab */ { "TEAL",   0x6D95, 0x436D, 0xB6FB, 0x2104 },
};

static const char *BOT_NAMES[7] = {
  "ALEX", "MIA", "KAI", "LUNA", "MAX", "ZOE", "LEO"
};

static const int16_t SIN_Q[65] = {
    0,   6,  13,  19,  25,  31,  38,  44,  50,  56,  62,  68,  74,  80,  86,  92,
   98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177,
  181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234,
  237, 239, 241, 243, 245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256, 256
};

static int sin256(uint8_t a) {
  if (a < 64)  return SIN_Q[a];
  if (a < 128) return SIN_Q[128 - a];
  if (a < 192) return -SIN_Q[a - 128];
  return -SIN_Q[256 - a];
}
static int cos256(uint8_t a) { return sin256((uint8_t)(a + 64)); }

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

static uint32_t rng_next(Game *g) {
  uint32_t x = g->rng ? g->rng : 0x9E3779B9u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  g->rng = x;
  return x;
}

static void set_banner(Game *g, const char *txt, uint16_t col, uint8_t frames) {
  strncpy(g->banner_txt, txt, sizeof(g->banner_txt) - 1);
  g->banner_txt[sizeof(g->banner_txt) - 1] = 0;
  g->banner_col = col;
  g->banner_t = frames;
}

static void add_confetti(Game *g, int32_t wx, int32_t wy, uint16_t col, int count) {
  for (int i = 0; i < count; i++) {
    for (int j = 0; j < PIO_MAX_CONF; j++) {
      if (g->conf[j].life == 0) {
        uint32_t r = rng_next(g);
        g->conf[j].x = wx;
        g->conf[j].y = wy;
        g->conf[j].vx = (int32_t)((int)(r & 255) - 128) * 3;
        g->conf[j].vy = (int32_t)((int)((r >> 8) & 255) - 128) * 3;
        g->conf[j].col = col;
        g->conf[j].life = 18 + ((r >> 16) & 15);
        break;
      }
    }
  }
}

/* Static BFS scratch buffers (2 KB bitset + 16 KB queue = 18 KB RAM) */
static uint8_t  s_vis[PIO_GRID_CELLS / 8];
static uint16_t s_q[8192];

static inline bool vis_get(int idx) { return (s_vis[idx >> 3] & (1u << (idx & 7))) != 0; }
static inline void vis_set(int idx) { s_vis[idx >> 3] |= (uint8_t)(1u << (idx & 7)); }

static void recount_territories(Game *g) {
  uint32_t cnt[PIO_MAX_PLAYERS];
  memset(cnt, 0, sizeof(cnt));
  for (int i = 0; i < PIO_GRID_CELLS; i++) {
    uint8_t o = g->owner[i];
    if (o >= 1 && o <= PIO_MAX_PLAYERS) cnt[o - 1]++;
  }
  for (int p = 0; p < PIO_MAX_PLAYERS; p++) {
    g->pl[p].cells = (uint16_t)cnt[p];
    g->pl[p].pct10 = g->total_cells ? (uint16_t)((cnt[p] * 1000u) / g->total_cells) : 0;
  }

  /* Update Top-5 leaderboard */
  int idxs[PIO_MAX_PLAYERS], n = 0;
  for (int p = 0; p < PIO_MAX_PLAYERS; p++) {
    if (g->pl[p].alive) idxs[n++] = p;
  }
  for (int i = 1; i < n; i++) {
    int k = idxs[i], j = i - 1;
    while (j >= 0 && g->pl[idxs[j]].cells < g->pl[k].cells) {
      idxs[j + 1] = idxs[j];
      j--;
    }
    idxs[j + 1] = k;
  }
  g->leader_count = (uint8_t)(n < 5 ? n : 5);
  for (int i = 0; i < g->leader_count; i++) g->leader_order[i] = (uint8_t)idxs[i];
  g->crown_idx = n > 0 ? (int8_t)idxs[0] : -1;
}

static void clear_runner_cells(Game *g, int pidx) {
  uint8_t pid = (uint8_t)(pidx + 1);
  for (int i = 0; i < PIO_GRID_CELLS; i++) {
    if (g->owner[i] == pid) g->owner[i] = 0;
    if (g->trail[i] == pid) g->trail[i] = 0;
  }
}

static void eliminate_runner(Game *g, int victim_idx, int killer_idx, const char *reason) {
  Runner *v = &g->pl[victim_idx];
  if (!v->alive) return;
  uint16_t pct_before = v->pct10;
  uint16_t kills_before = v->kills;
  v->alive = false;
  add_confetti(g, v->x, v->y, PIO_SKINS[v->skin].top, 14);
  clear_runner_cells(g, victim_idx);

  if (killer_idx >= 0 && killer_idx < PIO_MAX_PLAYERS && killer_idx != victim_idx && g->pl[killer_idx].alive) {
    Runner *k = &g->pl[killer_idx];
    k->kills++;
    if (k->is_player) {
      g->save.total_kills++;
      set_banner(g, "KILL!", rgb(60, 210, 90), 40);
    }
  }

  recount_territories(g);

  if (v->is_player) {
    g->final_pct10 = pct_before;
    g->final_kills = kills_before;
    g->final_secs = (g->play_ticks * 16u) / 1000u;
    if (killer_idx >= 0 && killer_idx != victim_idx) {
      strncpy(g->killed_by, g->pl[killer_idx].name, sizeof(g->killed_by) - 1);
    } else {
      strncpy(g->killed_by, reason ? reason : "OWN TRAIL", sizeof(g->killed_by) - 1);
    }
    if (pct_before > g->save.best_pct10) g->save.best_pct10 = pct_before;
    if (kills_before > g->save.best_kills) g->save.best_kills = kills_before;
    save_store(&g->save);
    g->screen = SCR_GAMEOVER;
  }
}

/* Exact exterior BFS flood-fill territory capture (Paper.io 2 core algorithm!) */
void capture_territory(Game *g, int pidx) {
  Runner *r = &g->pl[pidx];
  uint8_t pid = (uint8_t)(pidx + 1);
  int gained = 0;

  /* 1. Convert player's trail into owned territory */
  for (int i = 0; i < PIO_GRID_CELLS; i++) {
    if (g->trail[i] == pid) {
      g->trail[i] = 0;
      if (g->owner[i] != 255) {
        if (g->owner[i] != pid) gained++;
        g->owner[i] = pid;
      }
    }
  }

  /* 2. Exterior BFS from arena perimeter */
  memset(s_vis, 0, sizeof(s_vis));
  uint32_t qh = 0, qt = 0;
  const uint32_t qmask = 8191u;

  for (int i = 0; i < PIO_GRID_N; i++) {
    int borders[4] = { i, (PIO_GRID_N - 1) * PIO_GRID_N + i, i * PIO_GRID_N, i * PIO_GRID_N + (PIO_GRID_N - 1) };
    for (int b = 0; b < 4; b++) {
      int idx = borders[b];
      if (!vis_get(idx) && g->owner[idx] != pid) {
        vis_set(idx);
        s_q[qt++ & qmask] = (uint16_t)idx;
      }
    }
  }

  while (qh != qt) {
    int cur = s_q[qh++ & qmask];
    int cx = cur & (PIO_GRID_N - 1);
    int cy = cur >> 7;
    if (cx > 0) {
      int n = cur - 1;
      if (!vis_get(n) && g->owner[n] != pid) { vis_set(n); s_q[qt++ & qmask] = (uint16_t)n; }
    }
    if (cx < PIO_GRID_N - 1) {
      int n = cur + 1;
      if (!vis_get(n) && g->owner[n] != pid) { vis_set(n); s_q[qt++ & qmask] = (uint16_t)n; }
    }
    if (cy > 0) {
      int n = cur - PIO_GRID_N;
      if (!vis_get(n) && g->owner[n] != pid) { vis_set(n); s_q[qt++ & qmask] = (uint16_t)n; }
    }
    if (cy < PIO_GRID_N - 1) {
      int n = cur + PIO_GRID_N;
      if (!vis_get(n) && g->owner[n] != pid) { vis_set(n); s_q[qt++ & qmask] = (uint16_t)n; }
    }
  }

  /* 3. Flip every enclosed playable cell to pid! */
  for (int i = 0; i < PIO_GRID_CELLS; i++) {
    if (!vis_get(i) && g->owner[i] != 255) {
      if (g->owner[i] != pid) gained++;
      g->owner[i] = pid;
    }
  }

  r->outside = false;
  r->trail_len = 0;
  r->home_gx = (uint16_t)((r->x >> 8) / PIO_CELL_PX);
  r->home_gy = (uint16_t)((r->y >> 8) / PIO_CELL_PX);

  if (gained > 4) {
    add_confetti(g, r->x, r->y, PIO_SKINS[r->skin].top, gained > 60 ? 12 : 6);
  }

  recount_territories(g);

  /* Eliminate any rival whose territory dropped to 0! */
  for (int o = 0; o < PIO_MAX_PLAYERS; o++) {
    if (o != pidx && g->pl[o].alive && g->pl[o].cells == 0) {
      eliminate_runner(g, o, pidx, "SWALLOWED");
    }
  }

  /* Check player high score & 100% map victory! */
  if (r->is_player && r->alive) {
    if (r->pct10 > g->save.best_pct10) g->save.best_pct10 = r->pct10;
    if (r->pct10 >= 995) {
      r->pct10 = 1000;
      g->final_pct10 = 1000;
      g->final_kills = r->kills;
      g->final_secs = (g->play_ticks * 16u) / 1000u;
      g->save.best_pct10 = 1000;
      g->save.victories++;
      if (r->kills > g->save.best_kills) g->save.best_kills = r->kills;
      save_store(&g->save);
      g->screen = SCR_VICTORY;
    }
  }
}

static bool base_spot_clear(const Game *g, int gx, int gy) {
  for (int dy = -5; dy <= 5; dy++) {
    for (int dx = -5; dx <= 5; dx++) {
      if (dx * dx + dy * dy > 26) continue;
      int tx = gx + dx, ty = gy + dy;
      if (tx < 2 || tx >= PIO_GRID_N - 2 || ty < 2 || ty >= PIO_GRID_N - 2) return false;
      int ci = ty * PIO_GRID_N + tx;
      /* Only spawn bots on clear neutral cells (never overwrite anyone's land or trail) */
      if (g->owner[ci] != 0 || g->trail[ci] != 0) return false;
    }
  }
  if (g->pl[0].alive) {
    int pgx = (g->pl[0].x >> 8) / PIO_CELL_PX;
    int pgy = (g->pl[0].y >> 8) / PIO_CELL_PX;
    int ddx = gx - pgx, ddy = gy - pgy;
    if (ddx * ddx + ddy * ddy < 16 * 16) return false;
  }
  return true;
}

static bool spawn_runner(Game *g, int idx, bool is_player) {
  /* Pick spawn spot inside arena (player near center, bots in clear neutral space) */
  int gx = PIO_GRID_N / 2, gy = PIO_GRID_N / 2;
  if (!is_player) {
    bool found = false;
    for (int tries = 0; tries < 28; tries++) {
      uint32_t tr = rng_next(g);
      uint8_t ang = (uint8_t)((tries == 0 ? idx * 36 : (int)(tr & 255)) + ((tr >> 4) & 15));
      int max_r = (int)g->arena_r - 12;
      if (max_r < 16) max_r = 16;
      int rad = (tries < 6) ? max_r : (14 + (int)((tr >> 8) % (max_r - 12)));
      int cx = PIO_GRID_N / 2 + ((rad * cos256(ang)) >> 8);
      int cy = PIO_GRID_N / 2 + ((rad * sin256(ang)) >> 8);
      if (base_spot_clear(g, cx, cy)) {
        gx = cx; gy = cy; found = true; break;
      }
    }
    if (!found) return false;
  }

  Runner *r = &g->pl[idx];
  memset(r, 0, sizeof(*r));
  r->alive = true;
  r->is_player = is_player;
  r->invuln_t = 35;

  if (is_player) {
    r->skin = g->skin_cur % PIO_SKIN_COUNT;
    strncpy(r->name, "YOU", sizeof(r->name) - 1);
  } else {
    r->skin = (uint8_t)((g->skin_cur + idx) % PIO_SKIN_COUNT);
    strncpy(r->name, BOT_NAMES[(idx - 1) % 7], sizeof(r->name) - 1);
  }

  /* Paint starting circular home base (radius 4 cells; bots never overwrite player land) */
  uint8_t pid = (uint8_t)(idx + 1);
  for (int dy = -4; dy <= 4; dy++) {
    for (int dx = -4; dx <= 4; dx++) {
      if (dx * dx + dy * dy <= 18) {
        int tx = gx + dx, ty = gy + dy;
        if (tx >= 2 && tx < PIO_GRID_N - 2 && ty >= 2 && ty < PIO_GRID_N - 2) {
          int ci = ty * PIO_GRID_N + tx;
          if (g->owner[ci] == 0 || (is_player && g->owner[ci] != 255)) {
            g->owner[ci] = pid;
            if (g->trail[ci] == pid) g->trail[ci] = 0;
          }
        }
      }
    }
  }

  r->home_gx = (uint16_t)gx;
  r->home_gy = (uint16_t)gy;
  r->x = Q8(gx * PIO_CELL_PX + PIO_CELL_PX / 2);
  r->y = Q8(gy * PIO_CELL_PX + PIO_CELL_PX / 2);
  r->angle = is_player ? 0 : (uint8_t)(rng_next(g) & 255);
  r->target_ang = r->angle;
  uint16_t c0 = (uint16_t)(gy * PIO_GRID_N + gx);
  for (int k = 0; k < PIO_RECENT_N; k++) r->recent[k] = c0;
  return true;
}

static void init_arena(Game *g, uint8_t mode) {
  g->mode = mode;
  g->arena_r = 60;
  g->total_cells = 0;
  memset(g->trail, 0, sizeof(g->trail));
  memset(g->conf, 0, sizeof(g->conf));
  int cx = PIO_GRID_N / 2, cy = PIO_GRID_N / 2;
  int r2 = (int)g->arena_r * (int)g->arena_r;
  for (int y = 0; y < PIO_GRID_N; y++) {
    for (int x = 0; x < PIO_GRID_N; x++) {
      int dx = x - cx, dy = y - cy;
      if (dx * dx + dy * dy <= r2) {
        g->owner[y * PIO_GRID_N + x] = 0;
        g->total_cells++;
      } else {
        g->owner[y * PIO_GRID_N + x] = 255;
      }
    }
  }
}

static void setup_title_demo(Game *g) {
  init_arena(g, MODE_CLASSIC);
  memset(g->pl, 0, sizeof(g->pl));
  for (int i = 1; i < PIO_MAX_PLAYERS; i++) spawn_runner(g, i, false);
  recount_territories(g);
  g->cam_x = PIO_WORLD_PX / 2 - SCR_W / 2;
  g->cam_y = PIO_WORLD_PX / 2 - SCR_H / 2;
  g->banner_t = 0;
}

void game_init(Game *g) {
  memset(g, 0, sizeof(*g));
  g->rng = 0x9A9E2102u;
  save_load(&g->save);
  g->skin_cur = g->save.skin_id < PIO_SKIN_COUNT ? g->save.skin_id : 0;
  g->mode = MODE_CLASSIC;
  g->screen = SCR_TITLE;
  setup_title_demo(g);
}

void game_start(Game *g, uint8_t mode) {
  init_arena(g, mode);
  memset(g->pl, 0, sizeof(g->pl));
  g->kill_streak = 0;
  g->streak_t = 0;
  g->killed_by[0] = 0;
  g->play_ticks = 0;

  spawn_runner(g, 0, true);
  for (int i = 1; i < PIO_MAX_PLAYERS; i++) spawn_runner(g, i, false);
  recount_territories(g);

  g->cam_x = (g->pl[0].x >> 8) - SCR_W / 2;
  g->cam_y = (g->pl[0].y >> 8) - SCR_H / 2;
  g->banner_t = 0;

  g->save.games_played++;
  g->save.skin_id = g->skin_cur;
  g->save.mode = g->mode;
  save_store(&g->save);
  g->screen = SCR_PLAY;
}

static bool is_recent_cell(const Runner *r, uint16_t ci) {
  for (int k = 0; k < PIO_RECENT_N; k++) {
    if (r->recent[k] == ci) return true;
  }
  return false;
}

static void step_ai(Game *g, int idx) {
  Runner *r = &g->pl[idx];
  int gx = (r->x >> 8) / PIO_CELL_PX;
  int gy = (r->y >> 8) / PIO_CELL_PX;
  int cx = PIO_GRID_N / 2, cy = PIO_GRID_N / 2;

  /* 1. Stay safely inside circular arena */
  int dcx = gx - cx, dcy = gy - cy;
  int lim = (int)g->arena_r - 7;
  if (dcx * dcx + dcy * dcy >= lim * lim) {
    r->target_ang = atan2_256(-dcx, -dcy);
    return;
  }

  /* 2. If trail gets long, curve smoothly back toward home base */
  if (r->outside && r->trail_len > (uint16_t)(18 + (idx & 3) * 6)) {
    r->target_ang = atan2_256((int)r->home_gx - gx, (int)r->home_gy - gy);
    return;
  }

  /* 3. Hunt nearby exposed opponent trails (matching app-new-gm.js bot trail attack) */
  if (!r->outside || r->trail_len < 14) {
    uint8_t my_pid = (uint8_t)(idx + 1);
    int best_d2 = 13 * 13;
    int tx = 0, ty = 0;
    bool found = false;
    for (int dy = -12; dy <= 12; dy += 2) {
      int ny = gy + dy;
      if (ny < 2 || ny >= PIO_GRID_N - 2) continue;
      for (int dx = -12; dx <= 12; dx += 2) {
        int nx = gx + dx;
        if (nx < 2 || nx >= PIO_GRID_N - 2) continue;
        uint8_t tr = g->trail[ny * PIO_GRID_N + nx];
        if (tr != 0 && tr != my_pid) {
          int d2 = dx * dx + dy * dy;
          if (d2 < best_d2) {
            best_d2 = d2;
            tx = dx;
            ty = dy;
            found = true;
          }
        }
      }
    }
    if (found) {
      r->target_ang = atan2_256(tx, ty);
      return;
    }
  }

  if (r->ai_timer > 0) {
    r->ai_timer--;
    return;
  }
  r->ai_timer = 18 + (uint8_t)(rng_next(g) & 15);

  if (r->outside) {
    /* Curve gracefully to form a capture loop back home */
    r->target_ang = (uint8_t)(r->angle + ((idx & 1) ? 48 : 208));
  } else {
    /* Venture outward from home */
    r->target_ang = (uint8_t)(r->angle + (int)((rng_next(g) % 90) - 45));
  }
}

static void step_world(Game *g, uint32_t keys, bool playable) {
  if (g->banner_t > 0) g->banner_t--;
  if (g->streak_t > 0) {
    g->streak_t--;
    if (g->streak_t == 0) g->kill_streak = 0;
  }

  /* Update confetti */
  for (int i = 0; i < PIO_MAX_CONF; i++) {
    if (g->conf[i].life > 0) {
      g->conf[i].x += g->conf[i].vx;
      g->conf[i].y += g->conf[i].vy;
      g->conf[i].vx = (g->conf[i].vx * 7) / 8;
      g->conf[i].vy = (g->conf[i].vy * 7) / 8;
      g->conf[i].life--;
    }
  }

  /* Respawn eliminated bots if map is still < 82% player-owned */
  if (!playable || g->pl[0].pct10 < 820) {
    for (int i = 1; i < PIO_MAX_PLAYERS; i++) {
      if (!g->pl[i].alive && (rng_next(g) & 127) == 0) {
        spawn_runner(g, i, false);
        recount_territories(g);
      }
    }
  }

  /* Player smooth 360-degree D-pad steering */
  if (playable && g->pl[0].alive) {
    int dx = 0, dy = 0;
    if (keys & KEY_RIGHT) dx += 1;
    if (keys & KEY_LEFT)  dx -= 1;
    if (keys & KEY_DOWN)  dy += 1;
    if (keys & KEY_UP)    dy -= 1;
    if (dx != 0 || dy != 0) {
      g->pl[0].target_ang = atan2_256(dx, dy);
    }
  }

  /* Move every alive runner */
  for (int i = 0; i < PIO_MAX_PLAYERS; i++) {
    Runner *r = &g->pl[i];
    if (!r->alive) continue;
    if (r->invuln_t > 0) r->invuln_t--;
    if (!r->is_player) step_ai(g, i);

    int8_t diff = (int8_t)(r->target_ang - r->angle);
    int max_turn = 7;
    if (diff > max_turn) diff = (int8_t)max_turn;
    else if (diff < -max_turn) diff = (int8_t)-max_turn;
    r->angle = (uint8_t)(r->angle + diff);

    /* app-new-gm.js unitSpeed 90 / trackWidth 8 = 11.25 trail widths/s;
       at 6 px cells and 62.5 Hz: (11.25 * 6) / 62.5 = 1.08 px/tick = 276 Q8 */
    int spd = 276;
    r->x += (cos256(r->angle) * spd) >> 8;
    r->y += (sin256(r->angle) * spd) >> 8;

    int gx = (r->x >> 8) / PIO_CELL_PX;
    int gy = (r->y >> 8) / PIO_CELL_PX;
    if (gx < 1 || gx >= PIO_GRID_N - 1 || gy < 1 || gy >= PIO_GRID_N - 1 ||
        g->owner[gy * PIO_GRID_N + gx] == 255) {
      if (playable) eliminate_runner(g, i, -1, "ARENA WALL");
      else r->angle = (uint8_t)(r->angle + 128);
      continue;
    }

    uint16_t ci = (uint16_t)(gy * PIO_GRID_N + gx);
    uint8_t pid = (uint8_t)(i + 1);

    /* Check trail collision (cutting rival's trail OR hitting own older trail!) */
    uint8_t tr = g->trail[ci];
    if (tr >= 1 && tr <= PIO_MAX_PLAYERS) {
      int victim = (int)tr - 1;
      if (victim != i) {
        if (playable && g->pl[victim].invuln_t == 0) {
          eliminate_runner(g, victim, i, "CUT OFF");
        }
      } else if (r->outside && !is_recent_cell(r, ci) && r->invuln_t == 0) {
        if (playable) {
          eliminate_runner(g, i, i, "OWN TRAIL");
          continue;
        }
      }
    }

    /* Record recent cell if changed */
    uint16_t prev_ci = r->recent[r->recent_head];
    if (ci != prev_ci) {
      r->recent_head = (uint8_t)((r->recent_head + 1) % PIO_RECENT_N);
      r->recent[r->recent_head] = ci;
      if (r->outside) r->trail_len++;
    }

    /* Territory entry vs outside trail stamping */
    if (g->owner[ci] == pid) {
      if (r->outside) {
        capture_territory(g, i);
        if (g->screen != SCR_PLAY && playable) return;
      }
    } else {
      r->outside = true;
      g->trail[ci] = pid;
      /* Ensure 4-connected trail continuity when moving diagonally between cells */
      int pgx = prev_ci & (PIO_GRID_N - 1);
      int pgy = prev_ci >> 7;
      if (ABS(gx - pgx) == 1 && ABS(gy - pgy) == 1) {
        uint16_t bridge = (uint16_t)(pgy * PIO_GRID_N + gx);
        if (g->owner[bridge] != 255 && g->owner[bridge] != pid) {
          g->trail[bridge] = pid;
          r->recent_head = (uint8_t)((r->recent_head + 1) % PIO_RECENT_N);
          r->recent[r->recent_head] = bridge;
        }
      }
    }
  }

  /* Smooth camera */
  if (playable && g->pl[0].alive) {
    int tx = (g->pl[0].x >> 8) - SCR_W / 2;
    int ty = (g->pl[0].y >> 8) - SCR_H / 2;
    g->cam_x += (tx - g->cam_x) / 4;
    g->cam_y += (ty - g->cam_y) / 4;
  } else {
    g->cam_x = PIO_WORLD_PX / 2 - SCR_W / 2 + ((cos256((uint8_t)(g->tick >> 2)) * 80) >> 8);
    g->cam_y = PIO_WORLD_PX / 2 - SCR_H / 2 + ((sin256((uint8_t)(g->tick >> 2)) * 80) >> 8);
  }
}

void game_step(Game *g, uint32_t keys) {
  uint32_t pressed = keys & ~g->prev_keys;
  g->prev_keys = keys;
  g->tick++;

  if (pressed & KEY_HOME) {
    if (g->screen == SCR_PLAY || g->screen == SCR_PAUSE || g->screen == SCR_CONFIRM_QUIT) {
      if (g->pl[0].alive && g->pl[0].pct10 > g->save.best_pct10) g->save.best_pct10 = g->pl[0].pct10;
      if (g->pl[0].alive && g->pl[0].kills > g->save.best_kills) g->save.best_kills = g->pl[0].kills;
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
      if (pressed & KEY_LEFT)  g->skin_cur = (g->skin_cur + PIO_SKIN_COUNT - 1) % PIO_SKIN_COUNT;
      if (pressed & KEY_RIGHT) g->skin_cur = (g->skin_cur + 1) % PIO_SKIN_COUNT;
      if (pressed & KEY_UP)    g->skin_cur = (g->skin_cur + PIO_SKIN_COUNT - 4) % PIO_SKIN_COUNT;
      if (pressed & KEY_DOWN)  g->skin_cur = (g->skin_cur + 4) % PIO_SKIN_COUNT;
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
          if (g->pl[0].alive && g->pl[0].pct10 > g->save.best_pct10) g->save.best_pct10 = g->pl[0].pct10;
          save_store(&g->save);
          setup_title_demo(g);
          g->screen = SCR_TITLE;
        }
      }
      break;

    case SCR_GAMEOVER:
    case SCR_VICTORY:
      if (pressed & KEY_OK) game_start(g, g->mode);
      else if (pressed & KEY_BACK) {
        setup_title_demo(g);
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
