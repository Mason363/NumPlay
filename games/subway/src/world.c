/* The world ahead (game.h): the game's own route (route.c) - its chunks of track, picked a section at a time the
 * way the game's scheduler picks them, further into the run the harder ones - with their trains, ramps, barriers,
 * station platforms, coins and the places for power-ups and keys. The city beside the tracks follows what the
 * chunks ask for (the elevated line, a station, a tunnel). */
#include <string.h>
#include "game.h"
#include "route.h"

Obstacle obs[MAXOBS];
int nobs;
Item items[MAXITEMS];
int nitems;

static uint32_t rng;
uint32_t world_seed;     /* the scenery of this run */
static Obstacle *add(int type, int lane, float z0, float z1);
static float train_len(int cars);
static float gen_z;      /* the route is made up to here (where a stretch of the city starts) */
static float next_power, next_key, last_pick;
static float last_at[64];   /* where each section last came (units into the run) */
static int sky_lane;
static float runner_z;   /* where the runner was last */
uint32_t world_hash(uint32_t a) {
  a ^= a >> 16;
  a *= 0x7FEB352Du;
  a ^= a >> 15;
  a *= 0x846CA68Bu;
  a ^= a >> 16;
  return a;
}
static uint32_t rnd(void) {
  rng ^= rng << 13;
  rng ^= rng >> 17;
  rng ^= rng << 5;
  return rng;
}
static int rn(int n) { return (int)(rnd() % (uint32_t)n); }
/* ---------------------------------------------------------------- the city's plan */
/* what the stretches near the runner ask for beside the tracks (RK_*, as the chunks laid there want) */
#define PLAN 64
static uint8_t plan_kind[PLAN];
static int32_t plan_seg[PLAN];
static int plan(int seg) { return plan_seg[seg & (PLAN - 1)] == seg ? plan_kind[seg & (PLAN - 1)] : RK_NONE; }
static void plan_set(int seg, int k) { plan_seg[seg & (PLAN - 1)] = seg, plan_kind[seg & (PLAN - 1)] = (uint8_t)k; }

void world_reset(uint32_t seed) {
  rng = seed ? seed : 0x9E3779B9u;
  world_seed = world_hash(rng) & 0xFFFFF;
  nobs = nitems = 0;
  runner_z = 0;
  gen_z = SEG;   /* (the game's first chunk, the start, is bare) */
  for (int i = 0; i < PLAN; i++) plan_seg[i] = -1000;
  for (int i = 0; i < 64; i++) last_at[i] = -1e9f;
  next_power = 140 + (float)rn(80);
  next_key = 900 + (float)rn(600);
  last_pick = -100;
}

/* the title screen's yard: a train standing on each side of the runner */
void world_title(void) {
  Obstacle *o = add(O_TRAIN, 0, 3.0f, 3.0f + train_len(2));
  if (o) o->cars = 2, o->look = TR_SUB;
  o = add(O_TRAIN, 2, 4.5f, 4.5f + train_len(2));
  if (o) o->cars = 2, o->look = TR_CARGO;
}

/* the city stretch by stretch: streets (a look for each side, kept for two or three stretches), and where the
 * chunks want them the elevated line, a station or a tunnel, a stretch before them for their start and one after
 * for their end */
Stretch world_stretch(int seg) {
  Stretch s = {SC_STREET, 0, 0};
  uint32_t hl = world_hash((uint32_t)(seg < 0 ? 0 : seg / 3) * 131u + world_seed);
  s.part = (uint8_t)(hl % 8), s.right = (uint8_t)((hl >> 8) % 8);
  int k = plan(seg), part = 1;
  if (!k) {
    int p = plan(seg - 1), n = plan(seg + 1);
    /* (between two of a kind: more of it; but a station is only where its platforms are) */
    if (n && n == p && n != RK_STATION) k = n;
    else if (p) k = p, part = 2;
    else if (n) k = n, part = 0;
  }
  if (k) s.kind = (uint8_t)k, s.part = (uint8_t)part;   /* (RK_* are SC_*) */
  return s;
}

static Stretch stretch_at(float z) { return world_stretch((int)(z / SEG) - (z < 0)); }

bool world_tunnel(float z) {
  Stretch s = stretch_at(z);
  return s.kind == SC_TUBE && !(s.part == 0 && z - (float)(int)(z / SEG) * SEG < 6 * U);
}

/* the lowest thing over the tracks in each part (the models' own: the elevated line's front beam and deck, the
 * station's beams, the tunnel's mouth and roof), very high in the open */
float world_roof(float z) {
  static const float roof[3][3] = {{7.68f, 10.0f, 10.0f}, {8.13f, 10.0f, 10.06f}, {8.42f, 9.39f, 1000}};
  Stretch s = stretch_at(z);
  return s.kind == SC_STREET ? 1000 : roof[s.kind - 1][s.part];
}

bool world_covered(float z) {
  Stretch s = stretch_at(z);
  return s.kind == SC_PILLARS || s.kind == SC_STATION;
}

/* ---------------------------------------------------------------- placing things */
static float train_len(int cars) { return (float)cars * CAR_LEN - CAR_GAP; }

static Obstacle *add(int type, int lane, float z0, float z1) {
  if (nobs >= MAXOBS) return NULL;
  Obstacle *o = &obs[nobs++];
  memset(o, 0, sizeof *o);
  o->type = (uint8_t)type, o->lane = (uint8_t)lane, o->z0 = z0, o->z1 = z1;
  o->look = (uint8_t)(rn(5) < 2 ? TR_SUB : rn(2) ? TR_STANDARD : TR_CARGO);
  return o;
}
/* a train coming the other way at v times the runner's speed, met by the runner at z (the game's: its chunks put
 * a train coming where the runner meets it) */
static void moving(int lane, float z, int cars, float v) {
  float front = z + v * (z - runner_z);
  Obstacle *o = add(O_MOVING, lane, front, front + train_len(cars));
  if (o) o->cars = (uint8_t)cars, o->v = v, o->meet = z;
}
/* a train coming waits behind whatever stands on its track past where it meets the runner, and behind the trains
 * coming after it, not through them (it still meets the runner there; only what is far off moves it back, unseen) */
static float front_at(const Obstacle *o, float r) {   /* (where its front is when the runner is at r) */
  float f = o->type == O_MOVING ? o->meet + o->v * (o->meet - r) : o->z0;
  return f < o->z0 ? f : o->z0;
}
static void make_way(void) {
  uint8_t order[MAXOBS];
  int n = 0;
  for (int i = 0; i < nobs; i++) {
    if (obs[i].type != O_MOVING) continue;
    int k = n++;
    for (; k > 0 && obs[order[k - 1]].meet < obs[i].meet; k--) order[k] = order[k - 1];
    order[k] = (uint8_t)i;
  }
  for (int k = 0; k < n; k++) {   /* (the farthest meeting first) */
    Obstacle *m = &obs[order[k]];
    float len = m->z1 - m->z0, front;
    for (;;) {
      Obstacle *in_way = NULL;
      front = m->z0;
      for (int j = 0; j < nobs; j++) {
        Obstacle *o = &obs[j];
        if (o == m || o->lane != m->lane || o->z1 < -1e8f || (o->type == O_MOVING ? o->meet <= m->meet : o->z0 <= m->meet))
          continue;
        for (float r = runner_z; r < m->meet; r += 1) {
          float wait = front_at(o, r) - len - 0.5f;
          if (m->meet + m->v * (m->meet - r) > wait && wait < front) front = wait, in_way = o;
          if (o->type != O_MOVING) break;
        }
      }
      if (front >= m->meet || !in_way) break;
      /* (no room for both before it meets the runner: the other goes, far off and unseen) */
      in_way->z0 = in_way->z1 = -1e9f;
    }
    m->z0 = front, m->z1 = front + len;
  }
}

static void item(int kind, float x, float y, float z) {
  if (nitems >= MAXITEMS) return;
  Item *it = &items[nitems++];
  it->x = x, it->y = y, it->z = z, it->kind = (uint8_t)kind, it->flying = 0;
}

/* what something put at (x, z) stands on: a train's roof, a ramp, a platform (not a train coming: it goes) */
static float rest(float x, float z) {
  float g = 0;
  for (int i = 0; i < nobs; i++) {
    const Obstacle *o = &obs[i];
    if (z < o->z0 || z > o->z1 || o->type == O_MOVING || x < LANE_X(o->lane) - 1 || x > LANE_X(o->lane) + 1) continue;
    float h = o->type == O_TRAIN ? TRAIN_H : o->type == O_RAMP ? TRAIN_H * (z - o->z0) / RAMP_LEN : o->type == O_PLATFORM ? PLAT_H : 0;
    if (h > TRAIN_H) h = TRAIN_H;
    if (h > g) g = h;
  }
  return g;
}

/* ---------------------------------------------------------------- the game's chunks */
#define RU (U * 0.25f)   /* route.c's positions: quarter units */
#define COIN_Y (6 * U)
typedef struct {
  float x, z;
  uint8_t group;
} Spot;
static Spot spots[16];   /* the places for pick-ups in the chunk being laid */
static int nspots;

static int lane_of(float x) {
  int l = (int)(x / LANE + 1.5f + 8) - 8;
  return l < 0 ? 0 : l > 2 ? 2 : l;
}

static void node(int i, float px, float py, float pz, float sx, float speed);
static void children(int i, float x, float y, float z, float sx, float speed) {
  for (int c = i + 1; c < route_nodes[i].next; c = route_nodes[c].next) node(c, x, y, z, sx, speed);
}

/* an object of a chunk, at (px, py, pz) its parent's place, left and right swapped if sx is -1 */
static void node(int i, float px, float py, float pz, float sx, float speed) {
  const RNode *n = &route_nodes[i];
  float x = px + sx * (float)n->x * RU, y = py + (float)n->y * RU, z = pz + (float)n->z * RU;
  int lane = lane_of(x);
  switch (n->op) {
    case R_RANDOM: {
      if (rn(255) >= n->a) return;
      int k = 0;
      for (int c = i + 1; c < n->next; c = route_nodes[c].next) k++;
      if (!k) return;
      k = rn(k);
      int c = i + 1;
      while (k--) c = route_nodes[c].next;
      node(c, x, y, z, sx, speed);
      return;
    }
    case R_MIRROR:
      if (!n->b && rn(255) < n->a) sx = -sx;
      break;
    case R_LANE: {
      int l[3], k = 0;
      for (int b = 0; b < 3; b++)
        if (n->a >> b & 1) l[k++] = b;
      if (k) x = px + sx * (float)(l[rn(k)] - 1) * LANE;
      break;
    }
    case R_TRAIN: {
      Obstacle *o = add(O_TRAIN, lane, z + 3 * U, z + 3 * U + train_len(n->a));
      if (o) o->cars = n->a;
      break;
    }
    case R_MOVING: moving(lane, z + 1.5f * U, n->a, (float)n->b * 0.1f); break;
    case R_RAMP: add(O_RAMP, lane, z - 36.3f * U, z + 31 * U); break;
    case R_BLOCK: {
      float bz = z - 4.3f * U - 0.2f;
      add(n->a == 0 ? O_HURDLE : n->a == 1 ? O_HIGHBAR : O_STANDARD, lane, bz, bz + 0.4f);
      break;
    }
    case R_PLATFORM:
      add(O_PLATFORM, 0, z, z + SEG);
      add(O_PLATFORM, 2, z, z + SEG);
      break;
    case R_LINE:
      for (int k = 0; k < n->a; k++) item(I_COIN, x, y, z + (float)(k * n->b * 5) * U / (float)(n->a > 1 ? n->a - 1 : 1));
      break;
    case R_CURVE: {
      /* (the game's jump curve: 98.4 units long at the starting speed, longer as the jump is when faster) */
      float len = 98.4f * U * speed / SPEED_MIN;
      for (int k = 0; k < 7; k++) {
        float t = (float)k / 6;
        item(I_COIN, x, y + 19.9f * U * 4 * t * (1 - t), z + (t - (float)n->a * 0.1f) * len);
      }
      break;
    }
    case R_COIN: item(I_COIN, x, y, z); break;
    case R_PICKUP:
      if (nspots < 16) spots[nspots].x = x, spots[nspots].z = z, spots[nspots].group = n->a, nspots++;
      break;
  }
  children(i, x, y, z, sx, speed);
}

/* the power-ups and keys: at the chunk's places for them, every so often, never two near each other */
static void pickups(void) {
  for (int i = 1; i < nspots; i++)
    for (int j = i; j > 0 && spots[j].z < spots[j - 1].z; j--) {
      Spot t = spots[j];
      spots[j] = spots[j - 1], spots[j - 1] = t;
    }
  for (int i = 0; i < nspots; i++) {
    const Spot *p = &spots[i];
    if (p->z - last_pick < 15) continue;
    float y = rest(p->x, p->z) + 0.9f;
    if (p->z >= next_power) {
      int k = rn(100);
      item(k < 30 ? I_MAGNET : k < 48 ? I_JETPACK : k < 70 ? I_SNEAKERS : k < 92 ? I_DOUBLE : I_MYSTERY, p->x, y, p->z);
      next_power = p->z + 220 + (float)rn(200);
    } else if (p->z >= next_key && p->group == 3) {
      item(I_KEY, p->x, y, p->z);
      next_key = p->z + 1200 + (float)rn(1200);
    } else continue;
    last_pick = p->z;
  }
}

static void chunk(int ci, bool tube, float speed) {
  const RChunk *c = &route_chunks[ci];
  int seg0 = (int)(gen_z / SEG + 0.5f);
  for (int k = 0; k < c->segs; k++) {
    int want = (int)(c->city >> (2 * k) & 3);
    plan_set(seg0 + k, want ? want : tube ? RK_TUBE : RK_NONE);
  }
  nspots = 0;
  int first = nitems;
  for (int i = c->node; i < c->end; i = route_nodes[i].next) node(i, 0, 0, gen_z, 1, speed);
  /* (coins on what stands there: on a roof, a platform, never inside them) */
  for (int i = first; i < nitems; i++) {
    float g = rest(items[i].x, items[i].z);
    if (items[i].y < g + COIN_Y * 0.8f) items[i].y = g + COIN_Y;
  }
  pickups();
  make_way();
  gen_z += (float)c->segs * SEG;
}

static void section(int si, float speed) {
  const RSection *s = &route_sections[si];
  bool tube = s->tube && rn(5) == 0;   /* (one of the sides the section may have: a tunnel) */
  last_at[si] = gen_z / U;
  for (int k = 0; k < s->n; k++) {
    const RSlot *sl = &route_slots[s->slot + k];
    chunk(route_alts[sl->first + rn(sl->n)], tube, speed);
  }
}

/* the game's scheduler: a section that may come this far into the run (and has not come in the last stretch), by
 * its weight */
static int schedule(void) {
  float z = gen_z / U;
  int total = 0;
  for (int pass = 0; pass < 2; pass++) {
    int pick = pass ? rn(total) : 0;
    for (int i = 0; i < route_nentries; i++) {
      const REntry *e = &route_entries[i];
      if (!e->weight || z < e->zmin || (e->zmax && z >= e->zmax) || z - last_at[e->section] < route_repeat) continue;
      if (!pass) total += e->weight;
      else if ((pick -= e->weight) < 0) return e->section;
    }
    if (!total) break;
  }
  return route_special[3];
}

void world_update(float pz, float speed) {
  /* the trains coming this way: to meet the runner where they should (from where they wait) */
  runner_z = pz;
  for (int i = 0; i < nobs; i++) {
    Obstacle *o = &obs[i];
    float front = o->meet + o->v * (o->meet - pz);
    if (o->type == O_MOVING && front < o->z0) o->z1 += front - o->z0, o->z0 = front;
  }
  /* forget what is behind */
  int k = 0;
  for (int i = 0; i < nobs; i++)
    if (obs[i].z1 > pz - 12) obs[k++] = obs[i];
  nobs = k;
  k = 0;
  for (int i = 0; i < nitems; i++)
    if (items[i].z > pz - 8) items[k++] = items[i];
  nitems = k;
  /* make more ahead, a section at a time (the game's start first) */
  if (gen_z < pz + 40) gen_z = (float)(int)((pz + 40) / SEG + 1) * SEG;
  while (gen_z < pz + 190 && nobs < MAXOBS - 48 && nitems < MAXITEMS - 160)
    section(gen_z < 2 * SEG ? 0 : schedule(), speed);
}

float world_ground(float x, float z, float y) {
  float g = 0;
  for (int i = 0; i < nobs; i++) {
    const Obstacle *o = &obs[i];
    if (z < o->z0 || z > o->z1) continue;
    float lx = LANE_X(o->lane), h = -1, hw = o->type == O_PLATFORM ? PLAT_W : TRAIN_W;
    if (x < lx - hw - 0.2f || x > lx + hw + 0.2f) continue;
    if (o->type == O_TRAIN || o->type == O_MOVING) h = TRAIN_H;
    else if (o->type == O_RAMP) h = z - o->z0 < RAMP_LEN ? TRAIN_H * (z - o->z0) / RAMP_LEN : TRAIN_H;
    else if (o->type == O_PLATFORM) h = PLAT_H;
    if (h > g && h <= y + 0.9f) g = h;
  }
  return g;
}

void world_clear(float z0, float z1) {
  int k = 0;
  for (int i = 0; i < nobs; i++)
    if (obs[i].z1 < z0 || obs[i].z0 > z1 || obs[i].type == O_PLATFORM) obs[k++] = obs[i];
  nobs = k;
  k = 0;
  for (int i = 0; i < nitems; i++)
    if (items[i].z < z0 || items[i].z > z1 || items[i].y < 2.5f || items[i].y > 5.5f) items[k++] = items[i];
  nitems = k;
  if (gen_z < z1) gen_z = (float)(int)(z1 / SEG + 1) * SEG;
}

/* the jetpack's coins, in the air where it flies: the game's, 30 units apart, now and then over another track;
 * from z0 up to z1 (where the flight ends), the place of the next one back */
float world_sky_coins(float z0, float z1, float y) {
  static float last;
  float z = z0;
  if (z0 > last + 1 || z0 < last - 1) sky_lane = rn(3);   /* (a new flight) */
  for (; z < z1 && nitems < MAXITEMS - 2; z += 30 * U) {
    item(I_COIN, LANE_X(sky_lane), y, z);
    if (rn(14) == 0) sky_lane = sky_lane == 1 ? rn(2) * 2 : 1;
  }
  return last = z;
}
