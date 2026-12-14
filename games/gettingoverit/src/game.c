/* Getting Over It hammer-pivot lever physics, 1-bit terrain collision, and 7-planet space gravity. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "data.h"
#include "game.h"
#include "plat.h"
#include "res.h"

GoiGame goi;

/* Exact 7 space planet centers from Griffpatch's Scratch Player "planet" list converted to tile px: (x*0.25+58, y*0.25+43) */
const SpacePlanet GOI_PLANETS[GOI_PLANET_COUNT] = {
  { 1172.00f, 3241.75f, 34.0f, 0.0085f },
  {  973.50f, 3411.75f, 32.0f, 0.0085f },
  { 1325.25f, 3503.00f, 32.0f, 0.0085f },
  { 1100.75f, 3570.25f, 34.0f, 0.0085f },
  {  875.50f, 3670.00f, 32.0f, 0.0085f },
  {  993.25f, 3752.75f, 32.0f, 0.0085f },
  { 1237.50f, 3729.00f, 36.0f, 0.0090f },
};

static void add_sparks(float x, float y, int n) {
  for (int k = 0; k < n; k++) {
    for (int i = 0; i < 12; i++) {
      if (goi.sparks[i].ttl == 0) {
        goi.rng = goi.rng * 1664525u + 1013904223u;
        float a = (float)(goi.rng & 255u) * 0.02454f;
        float sp = 0.6f + (float)((goi.rng >> 8) & 15u) * 0.12f;
        goi.sparks[i].x = x;
        goi.sparks[i].y = y;
        goi.sparks[i].vx = cosf(a) * sp;
        goi.sparks[i].vy = sinf(a) * sp + 0.5f;
        goi.sparks[i].ttl = 14;
        break;
      }
    }
  }
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static bool solid_at(float wx, float wy) {
  return res_solid((int)floorf(wx), (int)floorf(wy));
}

static bool hammer_hits(float x, float y) {
  return solid_at(x, y) || solid_at(x + 2.0f, y) || solid_at(x - 2.0f, y) ||
         solid_at(x, y + 2.0f) || solid_at(x, y - 2.0f);
}

/* Estimate outward terrain normal at hammer contact point */
static void terrain_normal(float x, float y, float *onx, float *ony) {
  float nx = 0.0f, ny = 0.0f;
  for (int k = 0; k < 8; k++) {
    float a = (float)k * 0.785398f;
    float cx = cosf(a), cy = sinf(a);
    if (solid_at(x + cx * 3.0f, y + cy * 3.0f)) {
      nx -= cx;
      ny -= cy;
    }
  }
  float len = sqrtf(nx * nx + ny * ny);
  if (len < 0.05f) { *onx = 0.0f; *ony = 1.0f; }
  else { *onx = nx / len; *ony = ny / len; }
}

static void find_start_surface(float sx, float *out_y) {
  float y = 76.0f;
  while (y > 10.0f && !solid_at(sx, y - POT_R)) y -= 1.0f;
  *out_y = y + 1.0f;
}

void game_new(GoiSave *sv) {
  (void)sv;
  memset(&goi, 0, sizeof goi);
  goi.rng = 0x90120261u;
  goi.px = 52.0f;
  find_start_surface(goi.px, &goi.py);
  goi.ham_ang = 0.55f;
  goi.ham_len = 22.0f;
  goi.hx = goi.px + cosf(goi.ham_ang) * goi.ham_len;
  goi.hy = goi.py + sinf(goi.ham_ang) * goi.ham_len;
  goi.peak_y = goi.py;
  goi.max_y = goi.py;
  goi.cam_x = goi.px;
  goi.cam_y = goi.py + 12.0f;
}

void game_restore(const GoiSave *sv) {
  game_new((GoiSave *)sv);
  if (!sv || !sv->has_run) return;
  float min_x = (float)GOI_GRID_X0 * (float)GOI_TILE_W + 10.0f;
  float max_x = (float)(GOI_GRID_X0 + GOI_GRID_W) * (float)GOI_TILE_W - 10.0f;
  goi.px = clampf(sv->px, min_x, max_x);
  goi.py = clampf(sv->py, 8.0f, SUMMIT_Y + 120.0f);
  goi.ham_ang = sv->ham_ang;
  goi.ham_len = clampf(sv->ham_len, HAM_MIN_LEN, HAM_MAX_LEN);
  goi.hx = goi.px + cosf(goi.ham_ang) * goi.ham_len;
  goi.hy = goi.py + sinf(goi.ham_ang) * goi.ham_len;
  goi.run_ms = sv->run_ms;
  goi.falls = sv->falls;
  goi.peak_y = goi.py;
  goi.max_y = (float)sv->max_alt > goi.py ? (float)sv->max_alt : goi.py;
  goi.cam_x = goi.px;
  goi.cam_y = goi.py + 12.0f;
}

void game_to_save(GoiSave *sv) {
  if (!sv) return;
  sv->has_run = goi.won ? 0 : 1;
  sv->px = goi.px;
  sv->py = goi.py;
  sv->ham_ang = goi.ham_ang;
  sv->ham_len = goi.ham_len;
  sv->run_ms = goi.run_ms;
  sv->falls = goi.falls;
  if ((uint32_t)goi.max_y > sv->max_alt) sv->max_alt = (uint32_t)goi.max_y;
  if (goi.won) {
    if (sv->wins < 255) sv->wins++;
    if (sv->best_ms == 0 || goi.run_ms < sv->best_ms) sv->best_ms = goi.run_ms;
  }
}

int game_altitude_pct(void) {
  float pct = (goi.py - 20.0f) * 100.0f / (SUMMIT_Y - 20.0f);
  if (pct < 0.0f) return 0;
  if (pct > 100.0f) return 100;
  return (int)pct;
}

void game_step(uint32_t keys, uint32_t prev_keys) {
  goi.tick++;
  if (!goi.won) goi.run_ms += 16;

  /* Update sparks */
  for (int i = 0; i < 12; i++) {
    if (goi.sparks[i].ttl > 0) {
      goi.sparks[i].x += goi.sparks[i].vx;
      goi.sparks[i].y += goi.sparks[i].vy;
      goi.sparks[i].vy -= 0.08f;
      goi.sparks[i].ttl--;
    }
  }

  float swing_spd = (keys & KB_SHIFT) ? 0.048f : 0.095f;
  float d_ang = 0.0f;
  if (keys & KB_LEFT)  d_ang += swing_spd;
  if (keys & KB_RIGHT) d_ang -= swing_spd;
  if (keys & KB_UP)    goi.ham_len = clampf(goi.ham_len + 0.55f, HAM_MIN_LEN, HAM_MAX_LEN);
  if (keys & KB_DOWN)  goi.ham_len = clampf(goi.ham_len - 0.55f, HAM_MIN_LEN, HAM_MAX_LEN);

  /* 4 substeps per 16 ms tick (250 Hz physics) */
  const int SUB = 4;
  bool in_space = (goi.py >= SPACE_START_Y);

  bool was_gripped = goi.gripped;

  for (int s = 0; s < SUB; s++) {
    goi.ham_ang += d_ang / (float)SUB;
    if (goi.ham_ang > 3.1415926f) goi.ham_ang -= 6.2831853f;
    if (goi.ham_ang < -3.1415926f) goi.ham_ang += 6.2831853f;
    goi.facing_left = (cosf(goi.ham_ang) < -0.15f);

    /* Scratch gravity: -1.3 Scratch px/(30 Hz)^2 = -0.00468 tile px/(250 Hz)^2;
       in space, nearest planet pulls by 12/d Scratch px/(30 Hz)^2 = 0.0108/d tile px/(250 Hz)^2 */
    if (in_space) {
      int best = -1;
      float best_d2 = 1e9f;
      for (int p = 0; p < GOI_PLANET_COUNT; p++) {
        float pdx = GOI_PLANETS[p].x - goi.px;
        float pdy = GOI_PLANETS[p].y - goi.py;
        float d2 = pdx * pdx + pdy * pdy;
        if (d2 < best_d2) { best_d2 = d2; best = p; }
      }
      if (best >= 0 && best_d2 > 36.0f) {
        float dist = sqrtf(best_d2);
        float pull = 0.0108f / dist;
        if (pull > 0.00468f) pull = 0.00468f;
        goi.vx += ((GOI_PLANETS[best].x - goi.px) / dist) * pull;
        goi.vy += ((GOI_PLANETS[best].y - goi.py) / dist) * pull;
      }
    } else {
      goi.vy -= 0.00468f;
    }
    if (goi.vy < -1.92f) goi.vy = -1.92f;

    /* Desired hammer tip relative to pot */
    float ca = cosf(goi.ham_ang), sa = sinf(goi.ham_ang);
    float tx = goi.px + ca * goi.ham_len;
    float ty = goi.py + sa * goi.ham_len;

    if (goi.gripped) {
      float ddx = goi.hx - goi.px, ddy = goi.hy - goi.py;
      float cur_d = sqrtf(ddx * ddx + ddy * ddy);
      float snx, sny;
      terrain_normal(goi.hx, goi.hy, &snx, &sny);
      float push_in = (tx - goi.hx) * (-snx) + (ty - goi.hy) * (-sny);
      bool on_ledge = (sny > 0.2f);
      if (!hammer_hits(goi.hx, goi.hy) || cur_d > HAM_MAX_LEN + 4.0f || push_in < -0.55f) {
        goi.gripped = false;
      } else {
        /* Lever reaction: hammer tip anchored on rock pushes pot in the opposite direction */
        float rx = goi.hx - tx;
        float ry = goi.hy - ty;
        float rlen = sqrtf(rx * rx + ry * ry);
        if (rlen > 3.5f) { rx *= 3.5f / rlen; ry *= 3.5f / rlen; }
        float gain = on_ledge ? 0.14f : 0.11f;
        goi.vx += rx * gain;
        goi.vy += ry * gain;
        goi.vx *= on_ledge ? 0.91f : 0.95f;
        goi.vy *= on_ledge ? 0.91f : 0.96f;
      }
    }

    if (!goi.gripped) {
      /* Sweep hammer head from old position toward desired (tx, ty) to catch ledges! */
      float sx = goi.hx, sy = goi.hy;
      float dx = tx - sx, dy = ty - sy;
      float steps_f = ceilf(sqrtf(dx * dx + dy * dy) / 1.5f);
      int nst = (int)steps_f;
      if (nst < 1) nst = 1;
      if (nst > 16) nst = 16;
      bool hit = false;
      for (int k = 1; k <= nst; k++) {
        float u = (float)k / (float)nst;
        float nx = sx + dx * u, ny = sy + dy * u;
        if (hammer_hits(nx, ny)) {
          goi.hx = nx;
          goi.hy = ny;
          goi.gripped = true;
          hit = true;
          if (!was_gripped) add_sparks(nx, ny, 4);
          break;
        }
      }
      if (!hit) {
        goi.hx = tx;
        goi.hy = ty;
        /* Also check shaft ray from pot to tip so hammer never passes through thin ledges */
        for (int k = 3; k <= 8; k++) {
          float u = (float)k / 8.0f;
          float rx = goi.px + ca * (goi.ham_len * u);
          float ry = goi.py + sa * (goi.ham_len * u);
          if (hammer_hits(rx, ry)) {
            goi.hx = rx;
            goi.hy = ry;
            goi.gripped = true;
            if (!was_gripped) add_sparks(rx, ry, 3);
            break;
          }
        }
      }
    }

    /* Clamp max velocity to prevent tunneling */
    float spd = sqrtf(goi.vx * goi.vx + goi.vy * goi.vy);
    if (spd > 2.2f) { goi.vx *= 2.2f / spd; goi.vy *= 2.2f / spd; }

    /* Move pot */
    goi.px += goi.vx;
    goi.py += goi.vy;

    /* World horizontal safety bounds & sea floor under base tiles (prevents walking behind mountain base) */
    float min_x = (float)GOI_GRID_X0 * (float)GOI_TILE_W + 10.0f;
    float max_x = (float)(GOI_GRID_X0 + GOI_GRID_W) * (float)GOI_TILE_W - 10.0f;
    if (goi.px < min_x) { goi.px = min_x; if (goi.vx < 0.0f) goi.vx = 0.0f; }
    if (goi.px > max_x) { goi.px = max_x; if (goi.vx > 0.0f) goi.vx = 0.0f; }
    if (goi.py < 8.0f) {
      /* Falling past bottom outside base tiles returns to the starting ledge */
      if (goi.px > 6.0f * (float)GOI_TILE_W) {
        goi.px = 52.0f;
        find_start_surface(goi.px, &goi.py);
        goi.vx = goi.vy = 0.0f;
        goi.gripped = false;
      } else {
        goi.py = 8.0f;
        if (goi.vy < 0.0f) goi.vy = 0.0f;
      }
    }

    /* Pot circle-vs-terrain collision resolution (12 radial sample points) */
    goi.grounded = false;
    for (int iter = 0; iter < 3; iter++) {
      float nx = 0.0f, ny = 0.0f;
      int hits = 0;
      for (int k = 0; k < 12; k++) {
        float a = (float)k * 0.523599f;
        float cx = cosf(a), cy = sinf(a);
        if (solid_at(goi.px + cx * POT_R, goi.py + cy * POT_R)) {
          nx -= cx;
          ny -= cy;
          hits++;
        }
      }
      if (hits == 0) break;
      float nlen = sqrtf(nx * nx + ny * ny);
      if (nlen < 0.01f) { nx = 0.0f; ny = 1.0f; }
      else { nx /= nlen; ny /= nlen; }
      goi.px += nx * 0.85f;
      goi.py += ny * 0.85f;
      float vn = goi.vx * nx + goi.vy * ny;
      if (vn < 0.0f) {
        goi.vx -= nx * vn * 1.12f;
        goi.vy -= ny * vn * 1.12f;
        /* Pot surface friction */
        goi.vx *= 0.88f;
      }
      if (ny > 0.45f) goi.grounded = true;
    }
  }

  /* Track altitude, falls, and summit victory */
  if (goi.py > goi.max_y) goi.max_y = goi.py;
  if (goi.py > goi.peak_y) goi.peak_y = goi.py;
  if (goi.grounded && goi.peak_y - goi.py > 68.0f) {
    goi.falls++;
    goi.peak_y = goi.py;
  }
  if (!goi.won && goi.py >= SUMMIT_Y) {
    goi.won = true;
  }

  /* Smooth camera follow (clamped above base waterline so no void shows below ground) */
  float tx = goi.px + cosf(goi.ham_ang) * 8.0f;
  float ty = goi.py + 12.0f + sinf(goi.ham_ang) * 5.0f;
  if (ty < 52.0f) ty = 52.0f;
  goi.cam_x += (tx - goi.cam_x) * 0.14f;
  goi.cam_y += (ty - goi.cam_y) * 0.14f;
  if (goi.cam_y < 52.0f) goi.cam_y = 52.0f;
}
