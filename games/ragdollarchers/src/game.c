/* Ragdoll Archers simulation: Box2D articulated ragdolls, 33 arrows, bosses, apples, 3 modes. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "data.h"
#include "game.h"
#include "plat.h"
#include "world.h"

Game g;

#define PI_F 3.14159265f
#define DT   (1.0f / 60.0f)

/* Tag encoding for Box2D bodies */
#define TAG_KIND(t)      ((t) & 0xF000)
#define TAG_GROUND       0x1000
#define TAG_PART_KIND    0x2000
#define TAG_ARROW_KIND   0x3000
#define TAG_APPLE_KIND   0x4000
#define TAG_PROP_KIND    0x5000
#define TAG_HELMET_KIND  0x6000

#define MK_PART(a, p)    (TAG_PART_KIND | (((a) & 0xF) << 4) | ((p) & 0xF))
#define PART_ARCHER(t)   (((t) >> 4) & 0xF)
#define PART_IDX(t)      ((t) & 0xF)
#define MK_ARROW(i)      (TAG_ARROW_KIND | ((i) & 0xFF))
#define ARROW_IDX(t)     ((t) & 0xFF)
#define MK_APPLE(i)      (TAG_APPLE_KIND | ((i) & 0xFF))
#define APPLE_IDX(t)     ((t) & 0xFF)
#define MK_PROP(i)       (TAG_PROP_KIND | ((i) & 0xFF))
#define PROP_IDX(t)      ((t) & 0xFF)

/* Deferred contact events (never mutate Box2D inside BeginContact) */
#define MAX_CEVENTS 48
typedef struct {
  int tag_a, tag_b;
  int body_a, body_b;
  float speed, wx, wy;
} CEvent;
static CEvent cevents[MAX_CEVENTS];
static int n_cevents;

/* PRNG (xorshift32) */
static uint32_t rng_u32(void) {
  uint32_t x = g.rng ? g.rng : 0xA511E9B3u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  g.rng = x;
  return x;
}
static float rng_f(void) { return (float)(rng_u32() & 0xFFFFu) / 65536.0f; }
static float rng_range(float lo, float hi) { return lo + (hi - lo) * rng_f(); }
static int rng_int(int n) { return n > 0 ? (int)(rng_u32() % (uint32_t)n) : 0; }

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float wrap_angle(float a) {
  while (a > PI_F) a -= 2.0f * PI_F;
  while (a < -PI_F) a += 2.0f * PI_F;
  return a;
}

/* The Settings panel's five blood colours (pause.png's dots) */
static uint16_t blood_rgb565(void) {
  static const uint16_t BLOOD[BLOOD_COUNT] = { 0xD9A7 /* #DE3539 */, 0xFDE9 /* #FDBC4C */, 0x8E27 /* #8CC63F */,
                                               0x4C9C /* #4A90E2 */, 0xA514 /* #A0A0A0 */ };
  if (!g.prog) return BLOOD[0];
  if (!setting_on(g.prog, SET_BLOOD)) return 0;
  return BLOOD[g.prog->blood_color < BLOOD_COUNT ? g.prog->blood_color : 0];
}

/* ------------------------------------------------------------------ FX */
static void add_particle(float x, float y, float vx, float vy, float life, uint16_t color, uint8_t size, uint8_t kind) {
  int slot = -1;
  float best = 1e9f;
  for (int i = 0; i < MAX_PARTICLES; i++) {
    if (g.parts[i].life <= 0.0f) { slot = i; break; }
    if (g.parts[i].life < best) { best = g.parts[i].life; slot = i; }
  }
  if (slot < 0) return;
  Particle *p = &g.parts[slot];
  p->x = x; p->y = y; p->vx = vx; p->vy = vy;
  p->life = p->max_life = life;
  p->color = color; p->size = size; p->kind = kind;
}

static void burst_blood(float x, float y, int count) {
  uint16_t col = blood_rgb565();
  if (!col) return;
  for (int i = 0; i < count; i++) {
    float a = rng_range(0.0f, 2.0f * PI_F);
    float sp = rng_range(0.8f, 3.8f);
    add_particle(x, y, cosf(a) * sp, sinf(a) * sp + 0.8f, rng_range(0.28f, 0.65f), col, (uint8_t)(1 + rng_int(2)), 0);
  }
}

static void burst_sparks(float x, float y, uint16_t col, int count, float spd) {
  for (int i = 0; i < count; i++) {
    float a = rng_range(0.0f, 2.0f * PI_F);
    float sp = rng_range(0.5f, spd);
    add_particle(x, y, cosf(a) * sp, sinf(a) * sp, rng_range(0.18f, 0.45f), col, (uint8_t)(1 + rng_int(2)), 0);
  }
}

static void add_popup(float x, float y, uint16_t col, const char *txt) {
  int slot = 0;
  float best = 1e9f;
  for (int i = 0; i < MAX_POPUPS; i++) {
    if (g.popups[i].life <= 0.0f) { slot = i; break; }
    if (g.popups[i].life < best) { best = g.popups[i].life; slot = i; }
  }
  Popup *p = &g.popups[slot];
  p->x = x; p->y = y; p->vy = 1.2f; p->life = 0.95f; p->color = col;
  snprintf(p->text, sizeof p->text, "%s", txt);
}

static void add_beam(float x0, float y0, float x1, float y1, uint16_t col, float life) {
  for (int i = 0; i < MAX_BEAMS; i++) {
    if (g.beams[i].life <= 0.0f) {
      g.beams[i].x0 = x0; g.beams[i].y0 = y0;
      g.beams[i].x1 = x1; g.beams[i].y1 = y1;
      g.beams[i].color = col; g.beams[i].life = life;
      return;
    }
  }
}

static void shake(float mag, float dur) {
  if (g.prog && !setting_on(g.prog, SET_SHAKING)) return;
  if (mag > g.shake_mag || g.shake_t <= 0.0f) { g.shake_mag = mag; g.shake_t = dur; }
}

/* ------------------------------------------------------------------ Upgrades & Unlocks */
int game_get_upgrade_level(const Progress *p, int stat) {
  if (!p) return 0;
  switch (stat) {
    case UP_HEALTH:   return p->up_health;
    case UP_STAMINA:  return p->up_stamina;
    case UP_STAM_REF: return p->up_stam_ref;
    case UP_DAMAGE:   return p->up_damage;
    case UP_PULL:     return p->up_pull;
    case UP_ARMOR:    return p->up_armor;
    case UP_LIVES:    return p->up_lives;
    case UP_SLOTS:    return p->up_slots;
    default: return 0;
  }
}

bool game_buy_upgrade(Progress *p, int stat) {
  if (!p || stat < 0 || stat >= UP_COUNT) return false;
  int cur = game_get_upgrade_level(p, stat);
  int price = up_price(stat, cur + 1);
  if (price < 0 || (int)p->skulls < price) return false;
  p->skulls -= (uint32_t)price;
  switch (stat) {
    case UP_HEALTH:   p->up_health++; break;
    case UP_STAMINA:  p->up_stamina++; break;
    case UP_STAM_REF: p->up_stam_ref++; break;
    case UP_DAMAGE:   p->up_damage++; break;
    case UP_PULL:     p->up_pull++; break;
    case UP_ARMOR:    p->up_armor++; break;
    case UP_LIVES:    p->up_lives++; break;
    case UP_SLOTS:    p->up_slots++; break;
    default: break;
  }
  return true;
}

bool game_arrow_unlocked(const Progress *p, int id) {
  if (id < 0 || id >= ARROW_COUNT) return false;
  if (!p) return id == 0;
  return p->high_score >= ARROW_SPECS[id].threshold;
}

int game_unlocked_arrow_count(const Progress *p) {
  int c = 0;
  for (int i = 0; i < ARROW_COUNT; i++)
    if (game_arrow_unlocked(p, i)) c++;
  return c;
}

/* ------------------------------------------------------------------ Platforms & Props */
static int add_platform_rot(float x, float y, float w, float h, float rot, bool is_tower, bool parapet, bool moving,
                            float amp, float spd, uint8_t style) {
  int slot = -1;
  for (int i = 0; i < MAX_PLATFORMS; i++) {
    if (!g.plats[i].active) { slot = i; break; }
  }
  if (slot < 0) return -1;
  PlatformEnt *pl = &g.plats[slot];
  memset(pl, 0, sizeof *pl);
  pl->active = true;
  pl->moving = moving;
  pl->is_tower = is_tower;
  pl->has_parapet = parapet;
  pl->x = x; pl->y = y; pl->w = w; pl->h = h;
  pl->base_y = y; pl->move_amp = amp; pl->move_spd = spd; pl->phase = rng_range(0.0f, 6.28f);
  pl->style = style;
  pl->rot = rot;
  pl->tile_w = w / 3.0f;
  pl->shade = (uint8_t)(slot & 1);
  pl->body = world_body(moving ? WB_KINEMATIC : WB_STATIC, x, y, rot, TAG_GROUND, false, true, 0.0f, 0.0f, 0.0f);
  if (pl->body < 0) { pl->active = false; return -1; }
  world_add_box(pl->body, w * 0.5f, h * 0.5f, 0.0f, 0.0f, 0.0f, 0.85f, 0.05f, WC_GROUND, 0, false);
  if (parapet) {
    /* Tower/Border: Button.Squad at 0.3 on the corners, a third of a tile wide, 0.19 m above the top */
    float bw = pl->tile_w / 3.0f, bh = 0.234f * pl->tile_w / 0.851f;
    float bx = w * 0.5f - bw * 0.5f;
    float by = h * 0.5f + bh * 0.5f - 0.05f * pl->tile_w / 0.851f;
    world_add_box(pl->body, bw * 0.5f, bh * 0.5f, -bx, by, 0.0f, 0.8f, 0.05f, WC_GROUND, 0, false);
    world_add_box(pl->body, bw * 0.5f, bh * 0.5f,  bx, by, 0.0f, 0.8f, 0.05f, WC_GROUND, 0, false);
  }
  return slot;
}

static int add_platform(float x, float y, float w, float h, bool is_tower, bool parapet, bool moving, float amp, float spd, uint8_t style) {
  return add_platform_rot(x, y, w, h, 0.0f, is_tower, parapet, moving, amp, spd, style);
}

static void destroy_platform(int idx) {
  if (idx < 0 || idx >= MAX_PLATFORMS || !g.plats[idx].active) return;
  if (g.plats[idx].body >= 0) world_destroy_body(g.plats[idx].body);
  g.plats[idx].active = false;
  g.plats[idx].body = -1;
}

static int add_prop(uint8_t kind, float x, float y, float w, float h, int body_type, float density) {
  int slot = -1;
  for (int i = 0; i < MAX_PROPS; i++) {
    if (!g.props[i].active) { slot = i; break; }
  }
  if (slot < 0) return -1;
  PropEnt *pr = &g.props[slot];
  pr->active = true;
  pr->kind = kind;
  pr->w = w; pr->h = h;
  pr->joint = -1;
  pr->body = world_body(body_type, x, y, 0.0f, MK_PROP(slot), false, false, 1.0f, 0.1f, 0.15f);
  if (pr->body < 0) { pr->active = false; return -1; }
  world_add_box(pr->body, w * 0.5f, h * 0.5f, 0.0f, 0.0f, density, 0.6f, 0.1f, WC_PROP, 0, false);
  return slot;
}

/* ------------------------------------------------------------------ Ragdoll Spawning */
static const float PART_DMG[P_COUNT] = {
  3.0f,  /* P_HEAD */
  2.0f,  /* P_TORSO_T */
  2.35f, /* P_TORSO_B */
  1.0f,  /* P_ARM_B1 */
  1.0f,  /* P_ARM_B2 */
  1.0f,  /* P_ARM_D1 */
  1.0f,  /* P_ARM_D2 */
  1.5f,  /* P_LEG_L1 */
  1.0f,  /* P_LEG_L2 */
  1.5f,  /* P_LEG_R1 */
  1.0f,  /* P_LEG_R2 */
};

/* A stickman's pose at spawn (bots): where its hips are and how its legs lie, 0 = straight down, + toward +x.
 * Joints keep the pose they are made in (world.cpp's reference angles), foot joints pin the feet to blocks. */
typedef struct {
  bool on;
  float hip_y;
  float leg[4]; /* LEG_L1, LEG_L2, LEG_R1, LEG_R2 */
  int8_t blk[5]; /* the blocks the feet may rest on */
} Pose;
static Pose pose;

static void destroy_archer(int idx) {
  if (idx < 0 || idx >= MAX_ARCHERS) return;
  Archer *a = &g.archers[idx];
  if (!a->active) return;
  /* Detach any arrows stuck in this archer */
  for (int i = 0; i < MAX_ARROWS; i++) {
    if (g.arrows[i].active && g.arrows[i].stuck_archer == idx) {
      g.arrows[i].weld_joint = -1;
      g.arrows[i].hook_joint = -1;
      g.arrows[i].stuck_archer = -1;
    }
  }
  if (a->foot_joint >= 0) { world_destroy_joint(a->foot_joint); a->foot_joint = -1; }
  if (a->foot_joint2 >= 0) { world_destroy_joint(a->foot_joint2); a->foot_joint2 = -1; }
  if (a->shield_body >= 0) { world_destroy_body(a->shield_body); a->shield_body = -1; }
  for (int j = 0; j < 10; j++) {
    if (a->joints[j] >= 0) world_destroy_joint(a->joints[j]);
    a->joints[j] = -1;
  }
  for (int p = 0; p < P_COUNT; p++) {
    if (a->bodies[p] >= 0) world_destroy_body(a->bodies[p]);
    a->bodies[p] = -1;
  }
  if (a->plat_idx >= 0 && !g.plats[a->plat_idx].is_tower) {
    destroy_platform(a->plat_idx);
  }
  for (int k = 0; k < 5; k++) {
    if (a->blocks[k] >= 0) destroy_platform(a->blocks[k]);
    a->blocks[k] = -1;
  }
  a->active = false;
  a->alive = false;
}

static void drop_feet(Archer *a) {
  if (a->foot_joint >= 0) { world_destroy_joint(a->foot_joint); a->foot_joint = -1; }
  if (a->foot_joint2 >= 0) { world_destroy_joint(a->foot_joint2); a->foot_joint2 = -1; }
}

/* Pins a foot to the block it rests on: the nearest of the bot's blocks, if close enough or if `force` */
static int pin_foot(Archer *a, int leg_body, float fx, float fy, float leg_l, bool force) {
  int best = -1;
  float best_d = 1e9f;
  for (int k = 0; k < 5; k++) {
    int pi = a->blocks[k];
    if (pi < 0 || !g.plats[pi].active || g.plats[pi].style == PL_DECK) continue;
    PlatformEnt *pl = &g.plats[pi];
    float c = cosf(-pl->rot), sn = sinf(-pl->rot);
    float lx = (fx - pl->x) * c - (fy - pl->y) * sn, ly = (fx - pl->x) * sn + (fy - pl->y) * c;
    float dx = fmaxf(fabsf(lx) - pl->w * 0.5f, 0.0f), dy = fmaxf(fabsf(ly) - pl->h * 0.5f, 0.0f);
    float d = sqrtf(dx * dx + dy * dy);
    if (d < best_d) { best_d = d; best = pi; }
  }
  if (best < 0 || (!force && best_d > 0.16f * a->scale)) return -1;
  PlatformEnt *pl = &g.plats[best];
  float c = cosf(-pl->rot), sn = sinf(-pl->rot);
  float lx = (fx - pl->x) * c - (fy - pl->y) * sn, ly = (fx - pl->x) * sn + (fy - pl->y) * c;
  return world_revolute(pl->body, leg_body, lx, ly, 0, -leg_l * 0.48f, true, -0.45f, 0.45f, false, 0, 0);
}

/* s: size against the player (Stickman scale 0.225) */
static int spawn_archer(float x, float foot_y, int8_t facing, uint8_t team, bool is_player, bool is_ai,
                        uint8_t player_idx, uint8_t boss_kind, int plat_idx, float s) {
  int slot = -1;
  for (int i = 0; i < MAX_ARCHERS; i++) {
    if (!g.archers[i].active) { slot = i; break; }
  }
  if (slot < 0) return -1;

  Archer *a = &g.archers[slot];
  memset(a, 0, sizeof *a);
  a->active = true;
  a->alive = true;
  a->is_player = is_player;
  a->is_ai = is_ai;
  a->player_idx = player_idx;
  a->team = team;
  a->boss_kind = boss_kind;
  a->facing = facing;
  a->group = (int8_t)-(slot + 1);
  a->plat_idx = plat_idx;
  a->foot_joint = -1;
  a->foot_joint2 = -1;
  a->shield_body = -1;
  a->home_x = x;
  a->bar_x = a->root_x = x;
  for (int p = 0; p < P_COUNT; p++) a->bodies[p] = -1;
  for (int j = 0; j < 10; j++) a->joints[j] = -1;
  for (int k = 0; k < 5; k++) a->blocks[k] = pose.on ? pose.blk[k] : -1;
  a->scale = s;

  /* Proportions of Scene.unity's Stickman (0.225): hips 0.42 m under its origin, feet 1.05 m, head 0.21 m above */
  float leg_l = 0.315f * s;
  float torso_b_h = 0.18f * s;
  float torso_t_h = 0.20f * s;
  float head_r = 0.16f * s;
  float arm_l = 0.27f * s;

  /* Balance targets: the pose, or the original's A stance (feet about 0.38 m apart) */
  static const float STANCE[4] = { -0.22f, -0.20f, 0.22f, 0.20f };
  const float *legs = pose.on ? pose.leg : STANCE;
  float hip_y = pose.on ? pose.hip_y : foot_y + leg_l * (cosf(STANCE[0]) + cosf(STANCE[1])) + 0.01f * s;
  float mid_y = hip_y + torso_b_h * 0.5f;
  float top_y = hip_y + torso_b_h + torso_t_h * 0.5f;
  float neck_y = hip_y + torso_b_h + torso_t_h;
  float head_y = hip_y + 0.63f * s;
  float sh_y = hip_y + torso_b_h + torso_t_h * 0.8f;
  a->root_y = hip_y + 0.416f * s;
  a->bar_y = a->root_y + 1.0f;
  for (int k = 0; k < 4; k++) a->pose[k] = legs[k];

  float grav = 0.75f;
  float ad = 0.35f;

  /* Scene.unity's bottom-heavy masses (Head 1, Torso 1..4, Legs 4..5) */
  a->bodies[P_TORSO_B] = world_body(WB_DYNAMIC, x, mid_y, 0.0f, MK_PART(slot, P_TORSO_B), false, false, grav, 0.18f, ad);
  world_add_box(a->bodies[P_TORSO_B], 0.09f * s, torso_b_h * 0.5f, 0, 0, 3.5f, 0.5f, 0.05f, WC_RAGDOLL, a->group, false);
  world_set_mass(a->bodies[P_TORSO_B], 0.35f * s * s);

  a->bodies[P_TORSO_T] = world_body(WB_DYNAMIC, x, top_y, 0.0f, MK_PART(slot, P_TORSO_T), false, false, grav, 0.18f, ad);
  world_add_box(a->bodies[P_TORSO_T], 0.11f * s, torso_t_h * 0.5f, 0, 0, 1.5f, 0.5f, 0.05f, WC_RAGDOLL, a->group, false);
  world_set_mass(a->bodies[P_TORSO_T], 0.16f * s * s);

  a->bodies[P_HEAD] = world_body(WB_DYNAMIC, x, head_y, 0.0f, MK_PART(slot, P_HEAD), false, false, grav, 0.18f, ad);
  world_add_circle(a->bodies[P_HEAD], head_r, 0, 0, 1.0f, 0.4f, 0.1f, WC_RAGDOLL, a->group, false);
  world_set_mass(a->bodies[P_HEAD], 0.10f * s * s);

  /* Legs: thighs from the hips, shins from the knees, at the pose's angles */
  float lx = -0.06f * s, rx = 0.06f * s;
  float hx[2] = { x + lx, x + rx };
  int up_part[2] = { P_LEG_L1, P_LEG_R1 }, lo_part[2] = { P_LEG_L2, P_LEG_R2 };
  float foot_x[2], foot_y2[2];
  for (int k = 0; k < 2; k++) {
    float a1 = legs[k * 2], a2 = legs[k * 2 + 1];
    float kx = hx[k] + sinf(a1) * leg_l, ky = hip_y - cosf(a1) * leg_l;
    a->bodies[up_part[k]] = world_body(WB_DYNAMIC, hx[k] + sinf(a1) * leg_l * 0.5f, hip_y - cosf(a1) * leg_l * 0.5f, a1,
                                       MK_PART(slot, up_part[k]), false, false, grav, 0.12f, ad);
    world_add_box(a->bodies[up_part[k]], 0.055f * s, leg_l * 0.5f, 0, 0, 4.0f, 0.8f, 0.02f, WC_RAGDOLL, a->group, false);
    world_set_mass(a->bodies[up_part[k]], 0.40f * s * s);
    a->bodies[lo_part[k]] = world_body(WB_DYNAMIC, kx + sinf(a2) * leg_l * 0.5f, ky - cosf(a2) * leg_l * 0.5f, a2,
                                       MK_PART(slot, lo_part[k]), false, false, grav, 0.12f, ad);
    world_add_box(a->bodies[lo_part[k]], 0.06f * s, leg_l * 0.5f, 0, 0, 5.0f, 1.25f, 0.01f, WC_RAGDOLL, a->group, false);
    world_set_mass(a->bodies[lo_part[k]], 0.50f * s * s);
    foot_x[k] = kx + sinf(a2) * leg_l;
    foot_y2[k] = ky - cosf(a2) * leg_l;
  }

  /* Bow arm (front) & draw arm (back) */
  float fd = (float)facing;
  a->bodies[P_ARM_B1] = world_body(WB_DYNAMIC, x + fd * arm_l * 0.5f, sh_y, 0.0f, MK_PART(slot, P_ARM_B1), false, false, 0.25f, 0.2f, 0.4f);
  world_add_box(a->bodies[P_ARM_B1], arm_l * 0.5f, 0.045f * s, 0, 0, 0.5f, 0.3f, 0.05f, WC_RAGDOLL, a->group, false);
  world_set_mass(a->bodies[P_ARM_B1], 0.05f * s * s);

  a->bodies[P_ARM_B2] = world_body(WB_DYNAMIC, x + fd * arm_l * 1.5f, sh_y, 0.0f, MK_PART(slot, P_ARM_B2), false, false, 0.25f, 0.2f, 0.4f);
  world_add_box(a->bodies[P_ARM_B2], arm_l * 0.5f, 0.045f * s, 0, 0, 0.4f, 0.3f, 0.05f, WC_RAGDOLL, a->group, false);
  world_set_mass(a->bodies[P_ARM_B2], 0.05f * s * s);

  a->bodies[P_ARM_D1] = world_body(WB_DYNAMIC, x - fd * arm_l * 0.3f, sh_y, 0.0f, MK_PART(slot, P_ARM_D1), false, false, 0.25f, 0.2f, 0.4f);
  world_add_box(a->bodies[P_ARM_D1], arm_l * 0.5f, 0.045f * s, 0, 0, 0.3f, 0.3f, 0.05f, WC_RAGDOLL, a->group, false);
  world_set_mass(a->bodies[P_ARM_D1], 0.03f * s * s);

  a->bodies[P_ARM_D2] = world_body(WB_DYNAMIC, x - fd * arm_l * 0.9f, sh_y, 0.0f, MK_PART(slot, P_ARM_D2), false, false, 0.25f, 0.2f, 0.4f);
  world_add_box(a->bodies[P_ARM_D2], arm_l * 0.5f, 0.045f * s, 0, 0, 0.3f, 0.3f, 0.05f, WC_RAGDOLL, a->group, false);
  world_set_mass(a->bodies[P_ARM_D2], 0.03f * s * s);

  /* Connect with 10 revolute joints */
  int j = 0;
  a->joints[j++] = world_revolute(a->bodies[P_TORSO_B], a->bodies[P_TORSO_T], 0, torso_b_h * 0.5f, 0, -torso_t_h * 0.5f, true, -0.35f, 0.35f, false, 0, 0);
  a->joints[j++] = world_revolute(a->bodies[P_TORSO_T], a->bodies[P_HEAD], 0, torso_t_h * 0.5f, 0, neck_y - head_y, true, -0.45f, 0.45f, false, 0, 0);
  a->joints[j++] = world_revolute(a->bodies[P_TORSO_B], a->bodies[P_LEG_L1], lx, -torso_b_h * 0.5f, 0, leg_l * 0.5f, true, -0.55f, 0.55f, false, 0, 0);
  a->joints[j++] = world_revolute(a->bodies[P_LEG_L1], a->bodies[P_LEG_L2], 0, -leg_l * 0.5f, 0, leg_l * 0.5f, true, -0.65f, 0.65f, false, 0, 0);
  a->joints[j++] = world_revolute(a->bodies[P_TORSO_B], a->bodies[P_LEG_R1], rx, -torso_b_h * 0.5f, 0, leg_l * 0.5f, true, -0.55f, 0.55f, false, 0, 0);
  a->joints[j++] = world_revolute(a->bodies[P_LEG_R1], a->bodies[P_LEG_R2], 0, -leg_l * 0.5f, 0, leg_l * 0.5f, true, -0.65f, 0.65f, false, 0, 0);
  a->joints[j++] = world_revolute(a->bodies[P_TORSO_T], a->bodies[P_ARM_B1], fd * 0.06f * s, torso_t_h * 0.35f, -fd * arm_l * 0.45f, 0, true, -1.4f, 1.4f, false, 0, 0);
  a->joints[j++] = world_revolute(a->bodies[P_ARM_B1], a->bodies[P_ARM_B2], fd * arm_l * 0.45f, 0, -fd * arm_l * 0.45f, 0, true, -0.4f, 0.4f, false, 0, 0);
  a->joints[j++] = world_revolute(a->bodies[P_TORSO_T], a->bodies[P_ARM_D1], -fd * 0.06f * s, torso_t_h * 0.35f, fd * arm_l * 0.45f, 0, false, 0, 0, false, 0, 0);
  a->joints[j++] = world_revolute(a->bodies[P_ARM_D1], a->bodies[P_ARM_D2], -fd * arm_l * 0.45f, 0, fd * arm_l * 0.45f, 0, false, 0, 0, false, 0, 0);

  if (pose.on) {
    /* BotStickman FootJoint: the feet that rest on a block are pinned to it until death or a heavy blow */
    a->foot_joint = pin_foot(a, a->bodies[P_LEG_R2], foot_x[1], foot_y2[1], leg_l, false);
    a->foot_joint2 = pin_foot(a, a->bodies[P_LEG_L2], foot_x[0], foot_y2[0], leg_l, false);
    if (a->foot_joint < 0 && a->foot_joint2 < 0) {
      bool r_low = foot_y2[1] < foot_y2[0];
      if (r_low) a->foot_joint = pin_foot(a, a->bodies[P_LEG_R2], foot_x[1], foot_y2[1], leg_l, true);
      else a->foot_joint = pin_foot(a, a->bodies[P_LEG_L2], foot_x[0], foot_y2[0], leg_l, true);
    }
  } else if (!is_player && plat_idx >= 0 && plat_idx < MAX_PLATFORMS && g.plats[plat_idx].active) {
    PlatformEnt *pl = &g.plats[plat_idx];
    a->foot_joint = world_revolute(pl->body, a->bodies[P_LEG_L2], foot_x[0] - pl->x, foot_y2[0] + 0.02f * s - pl->y, 0, -leg_l * 0.48f, true, -0.45f, 0.45f, false, 0, 0);
  }
  /* Boss.5's shield (blocks direct arrows with sparks) */
  if (boss_kind == BOSS_SHIELD) {
    a->shield_body = world_body(WB_KINEMATIC, x + fd * 0.55f * s, mid_y + 0.15f * s, 0.0f, TAG_GROUND, false, true, 0.0f, 0.0f, 0.0f);
    if (a->shield_body >= 0) {
      world_add_box(a->shield_body, 0.08f * s, 0.42f * s, 0, 0, 0.0f, 0.5f, 0.2f, WC_GROUND, 0, false);
    }
  }

  /* Stats setup */
  if (is_player) {
    if (g.mode == MODE_PVP) {
      /* PlayerStats.PvP */
      a->max_hp = a->hp = 250.0f;
      a->max_stamina = a->stamina = a->stamina_cap = 100.0f;
      a->stam_regen = 1.5f;
      a->damage = 25.0f;
      a->pull_speed = 5.0f;
      a->armor_lvl = 2;
      a->lives = 0;
      a->shot_force = 10.0f;
      a->has_helmet = true;
      a->helmet_pic = PIC_HELM_PLAYER;
      a->armor_hits = 1;
      a->arrow_id = (g.prog && player_idx == 0) ? g.prog->equipped[0] : 0;
      if (g.prog && !game_arrow_unlocked(g.prog, a->arrow_id)) a->arrow_id = 0;
    } else {
      /* PlayerStats.Web */
      Progress *pr = g.prog;
      a->max_hp = a->hp = up_value(UP_HEALTH, pr ? pr->up_health : 0);
      a->max_stamina = a->stamina = a->stamina_cap = up_value(UP_STAMINA, pr ? pr->up_stamina : 0);
      a->stam_regen = up_value(UP_STAM_REF, pr ? pr->up_stam_ref : 0);
      a->damage = up_value(UP_DAMAGE, pr ? pr->up_damage : 0);
      a->pull_speed = up_value(UP_PULL, pr ? pr->up_pull : 0);
      a->armor_lvl = (uint8_t)(pr ? pr->up_armor : 0);
      a->lives = (uint8_t)(pr ? pr->up_lives : 0);
      a->shot_force = 10.0f;
      a->has_helmet = a->armor_lvl >= 1;
      a->helmet_pic = PIC_HELM_PLAYER;
      a->armor_hits = a->armor_lvl > 1 ? (uint8_t)(a->armor_lvl - 1) : 0;
      a->arrow_slot = 0;
      a->arrow_id = (pr && game_arrow_unlocked(pr, pr->equipped[0])) ? pr->equipped[0] : 0;
    }
    a->aim_angle = 0.14f;
    a->aim_factor = 2.6f;
  } else {
    bool is_boss = boss_kind != BOSS_NONE;
    if (is_boss) {
      /* BotStats.Boss: Health 200, Damage 30, ShotForce 9, AimFactor 3; boss helmets */
      static const uint8_t BOSS_HELM[] = PIC_HELM_BOSS;
      a->max_hp = a->hp = 200.0f;
      a->damage = 30.0f;
      a->shot_force = 9.0f;
      a->aim_factor = 3.0f;
      a->has_helmet = true;
      a->helmet_pic = boss_kind == BOSS_SNOWMAN ? PIC_HELM_BUCKET : BOSS_HELM[rng_int(HELM_BOSS_COUNT)];
      a->armor_lvl = (boss_kind == BOSS_KNIGHT || boss_kind == BOSS_SHIELD) ? 5 : 2;
      a->armor_hits = (boss_kind == BOSS_KNIGHT) ? 4 : 2;
    } else {
      /* BotStats (Weak for the first kills): 60% wear one of Helmet.2..16 */
      static const uint8_t HELM[] = PIC_HELM_REGULAR;
      bool weak = g.kills < 4;
      a->max_hp = a->hp = 100.0f;
      a->damage = 20.0f;
      a->shot_force = 9.0f;
      a->aim_factor = weak ? 4.0f : 3.0f;
      a->has_helmet = rng_f() < 0.60f;
      a->helmet_pic = HELM[rng_int(HELM_REGULAR_COUNT)];
    }
    a->max_stamina = a->stamina = a->stamina_cap = 100.0f;
    a->stam_regen = 2.0f;
    a->pull_speed = 5.0f;
    a->aim_angle = 0.35f;
    /* Bots shoot the default arrow; special ones ramp up with kills */
    static const uint8_t BOT_ARROWS[] = { 1, 2, 3, 4, 5, 7, 9, 10, 11, 12, 16, 22, 24, 25, 27 };
    if (boss_kind == BOSS_SNOWMAN) {
      a->arrow_id = 1;
    } else if (is_boss) {
      a->arrow_id = BOT_ARROWS[rng_int((int)(sizeof BOT_ARROWS))];
    } else if (g.kills >= 5 && rng_f() < clampf(0.15f + 0.01f * (float)g.kills, 0.15f, 0.55f)) {
      a->arrow_id = BOT_ARROWS[rng_int((int)(sizeof BOT_ARROWS))];
    } else {
      a->arrow_id = 0;
    }
    /* (the weak first bots give a new player time to aim) */
    a->ai_timer = a->aim_factor >= 3.8f ? rng_range(2.5f, 3.5f) : rng_range(0.7f, 1.5f);
  }
  return slot;
}

void game_archer_bow_pos(const Archer *a, float *bx, float *by, float *ang) {
  float tx, ty, ta;
  world_pos(a->bodies[P_TORSO_T], &tx, &ty, &ta);
  float world_ang = a->facing > 0 ? a->aim_angle : (PI_F - a->aim_angle);
  float dist = 0.56f * a->scale; /* Hand.2's bow, 2.7 units down the arm */
  if (bx) *bx = tx + cosf(world_ang) * dist;
  if (by) *by = ty + 0.07f * a->scale + sinf(world_ang) * dist;
  if (ang) *ang = world_ang;
}

/* ------------------------------------------------------------------ Arrows & Firing */
static int spawn_arrow_raw(int owner_idx, uint8_t arrow_id, float x, float y, float vx, float vy,
                           float dmg, bool is_bullet, bool is_bomb, bool is_saw, uint8_t sub_count) {
  int slot = -1;
  float oldest = -1.0f;
  for (int i = 0; i < MAX_ARROWS; i++) {
    if (!g.arrows[i].active) { slot = i; break; }
    if (g.arrows[i].stuck && g.arrows[i].age > oldest) { oldest = g.arrows[i].age; slot = i; }
  }
  if (slot < 0) {
    /* Recycle oldest active arrow */
    oldest = -1.0f;
    for (int i = 0; i < MAX_ARROWS; i++) {
      if (g.arrows[i].age > oldest) { oldest = g.arrows[i].age; slot = i; }
    }
  }
  if (slot < 0) return -1;
  if (g.arrows[slot].active) {
    if (g.arrows[slot].weld_joint >= 0) world_destroy_joint(g.arrows[slot].weld_joint);
    if (g.arrows[slot].hook_joint >= 0) world_destroy_joint(g.arrows[slot].hook_joint);
    if (g.arrows[slot].body >= 0) world_destroy_body(g.arrows[slot].body);
  }

  ArrowEnt *ar = &g.arrows[slot];
  memset(ar, 0, sizeof *ar);
  ar->active = true;
  ar->arrow_id = arrow_id;
  ar->owner_idx = (uint8_t)owner_idx;
  ar->owner_team = (owner_idx >= 0 && owner_idx < MAX_ARCHERS) ? g.archers[owner_idx].team : TEAM_ENEMY;
  ar->weld_joint = -1;
  ar->hook_joint = -1;
  ar->stuck_archer = -1;
  ar->damage = dmg;
  ar->life = 7.0f; /* Exact AutoDestroyTime = 7 */
  ar->is_bullet = is_bullet;
  ar->is_bomb = is_bomb;
  ar->is_saw = is_saw;
  ar->sub_count = sub_count;
  ar->pic = is_saw ? PIC_CIRCULAR : (arrow_id < ARROW_COUNT ? ARROW_SPECS[arrow_id].pic : PIC_ARR_0);

  const ArrowSpec *sp = &ARROW_SPECS[arrow_id < ARROW_COUNT ? arrow_id : 0];
  ar->on_fire = (sp->special == SP_FIRE || sp->special == SP_SPARKLER);
  float ang = atan2f(vy, vx);
  float grav = is_bullet ? 0.08f : (is_bomb ? 0.85f : sp->grav_scale);
  float mass = is_bullet ? 0.12f : sp->mass;
  /* Exact prefab m_LinearDrag = 0 so arrows match the dotted ballistic preview! */
  ar->body = world_body(WB_DYNAMIC, x, y, ang, MK_ARROW(slot), true, false, grav, 0.0f, 0.05f);
  if (ar->body < 0) { ar->active = false; return -1; }

  int16_t grp = 0;
  if (is_bomb || is_saw) {
    world_add_circle(ar->body, is_saw ? 0.14f : 0.11f, 0, 0, 1.5f, 0.4f, 0.35f, WC_ARROW, grp, false);
  } else {
    float hx = is_bullet ? 0.09f : 0.24f;
    float hy = is_bullet ? 0.04f : 0.045f;
    world_add_box(ar->body, hx, hy, 0, 0, 1.2f, 0.4f, 0.1f, WC_ARROW, grp, false);
  }
  world_set_mass(ar->body, mass * 0.15f);
  world_set_vel(ar->body, vx, vy);
  if (is_saw) world_set_angvel(ar->body, vx >= 0 ? -24.0f : 24.0f);
  return slot;
}

static void destroy_arrow(int idx) {
  if (idx < 0 || idx >= MAX_ARROWS || !g.arrows[idx].active) return;
  ArrowEnt *ar = &g.arrows[idx];
  if (ar->weld_joint >= 0) world_destroy_joint(ar->weld_joint);
  if (ar->hook_joint >= 0) world_destroy_joint(ar->hook_joint);
  if (ar->body >= 0) world_destroy_body(ar->body);
  ar->active = false;
  ar->body = -1;
  ar->weld_joint = -1;
  ar->hook_joint = -1;
}

static void damage_archer(int idx, int part, float dmg, float imp_x, float imp_y, int attacker_idx, uint8_t special, bool pierce_helm);

static void explode_at(float x, float y, float radius, float max_dmg, float impulse, int owner_idx, uint16_t col) {
  shake(0.18f, 0.22f);
  add_particle(x, y, 0, 0, 0.28f, col, (uint8_t)clampf(radius * 18.0f, 10.0f, 34.0f), 1);
  burst_sparks(x, y, 0xFD20, 14, 5.5f);
  burst_sparks(x, y, 0xFFE0, 8, 3.8f);
  for (int i = 0; i < MAX_ARCHERS; i++) {
    Archer *a = &g.archers[i];
    if (!a->active || !a->alive) continue;
    float ax, ay;
    world_pos(a->bodies[P_TORSO_T], &ax, &ay, NULL);
    float dx = ax - x, dy = ay - y;
    float d = sqrtf(dx * dx + dy * dy);
    if (d < radius) {
      float falloff = 1.0f - (d / radius) * 0.65f;
      float nx = d > 0.05f ? dx / d : 0.0f;
      float ny = d > 0.05f ? dy / d : 1.0f;
      damage_archer(i, P_TORSO_T, max_dmg * falloff, nx * impulse * 0.14f * falloff, (ny + 0.5f) * impulse * 0.14f * falloff, owner_idx, SP_FIRE, true);
    }
  }
  /* Push physics props */
  for (int i = 0; i < MAX_PROPS; i++) {
    if (!g.props[i].active || g.props[i].body < 0) continue;
    float px, py;
    world_pos(g.props[i].body, &px, &py, NULL);
    float dx = px - x, dy = py - y;
    float d = sqrtf(dx * dx + dy * dy);
    if (d < radius && d > 0.05f) {
      world_apply_impulse(g.props[i].body, (dx / d) * impulse * 0.8f, (dy / d) * impulse * 0.8f);
    }
  }
}

static void fire_archer_bow(int idx, float power) {
  Archer *a = &g.archers[idx];
  if (!a->active || !a->alive) return;
  power = clampf(power, 0.25f, 1.0f);
  const ArrowSpec *sp = &ARROW_SPECS[a->arrow_id < ARROW_COUNT ? a->arrow_id : 0];

  float bx, by, ang;
  game_archer_bow_pos(a, &bx, &by, &ang);
  float spd = a->shot_force * (0.45f + 0.75f * power);
  /* Heavy arrows fly slightly slower; Sai / Sliding / Laser fly faster */
  if (sp->mass >= 1.5f) spd *= 0.82f;
  else if (sp->special == SP_SAI || sp->special == SP_SLIDING) spd *= 1.25f;

  float base_dmg = a->damage * sp->dmg_factor * (0.55f + 0.45f * power);

  /* Instant Laser beam! */
  if (sp->special == SP_LASER) {
    float dx = cosf(ang), dy = sinf(ang);
    float x1 = bx + dx * 16.0f, y1 = by + dy * 16.0f;
    RayHit rh = world_raycast(bx, by, x1, y1, (uint16_t)((1u << WC_GROUND) | (1u << WC_RAGDOLL) | (1u << WC_PROP) | (1u << WC_APPLE)), a->group);
    if (rh.hit) {
      x1 = rh.x; y1 = rh.y;
      if (TAG_KIND(rh.tag) == TAG_PART_KIND) {
        damage_archer(PART_ARCHER(rh.tag), PART_IDX(rh.tag), base_dmg * 1.4f, dx * 2.5f, dy * 2.5f, idx, SP_LASER, true);
      }
      burst_sparks(x1, y1, 0xF810, 10, 4.0f);
    }
    add_beam(bx, by, x1, y1, 0xF800, 0.24f);
    shake(0.08f, 0.12f);
    return;
  }

  /* Gun arrows: Colt (1 bullet), Shotgun (4 spread), Lewis (3 rapid burst) */
  if (sp->special == SP_COLT || sp->special == SP_SHOTGUN || sp->special == SP_LEWIS) {
    int n = sp->special == SP_SHOTGUN ? 4 : (sp->special == SP_LEWIS ? 3 : 1);
    float spread = sp->special == SP_SHOTGUN ? 0.16f : 0.06f;
    for (int k = 0; k < n; k++) {
      float da = n > 1 ? ((float)k / (float)(n - 1) - 0.5f) * spread + rng_range(-0.02f, 0.02f) : 0.0f;
      float a2 = ang + da;
      float bspd = spd * 1.55f;
      spawn_arrow_raw(idx, a->arrow_id, bx + cosf(a2) * 0.18f, by + sinf(a2) * 0.18f,
                      cosf(a2) * bspd, sinf(a2) * bspd, base_dmg, true, false, false, 0);
    }
    burst_sparks(bx + cosf(ang) * 0.2f, by + sinf(ang) * 0.2f, 0xFFE0, 6, 3.0f);
    return;
  }

  /* Standard + Special Arrows */
  float sx = bx + cosf(ang) * 0.22f;
  float sy = by + sinf(ang) * 0.22f;
  bool is_saw = (sp->special == SP_CIRCULAR);
  spawn_arrow_raw(idx, a->arrow_id, sx, sy, cosf(ang) * spd, sinf(ang) * spd, base_dmg, false, false, is_saw, 0);

  /* Immediate subtle recoil on bow arm + TirednessRefreshFactor (0.98) for player */
  world_apply_impulse(a->bodies[P_TORSO_T], -cosf(ang) * 0.04f, -sinf(ang) * 0.02f);
  if (a->is_player && g.mode != MODE_PVP) {
    a->stamina_cap = fmaxf(a->max_stamina * 0.40f, a->stamina_cap * 0.98f);
    if (a->stamina > a->stamina_cap) a->stamina = a->stamina_cap;
  }
}

void game_sync_upgrades(void) {
  if (!g.prog || g.mode == MODE_PVP) return;
  for (int i = 0; i < MAX_ARCHERS; i++) {
    Archer *a = &g.archers[i];
    if (!a->active || !a->is_player || !a->alive) continue;
    float old_max = a->max_hp;
    a->max_hp = up_value(UP_HEALTH, g.prog->up_health);
    if (a->max_hp > old_max) a->hp += (a->max_hp - old_max);
    float old_s = a->max_stamina;
    a->max_stamina = up_value(UP_STAMINA, g.prog->up_stamina);
    if (a->max_stamina > old_s) {
      a->stamina += (a->max_stamina - old_s);
      a->stamina_cap += (a->max_stamina - old_s);
    }
    a->stam_regen = up_value(UP_STAM_REF, g.prog->up_stam_ref);
    a->damage = up_value(UP_DAMAGE, g.prog->up_damage);
    a->pull_speed = up_value(UP_PULL, g.prog->up_pull);
    uint8_t new_arm = g.prog->up_armor;
    if (new_arm > a->armor_lvl) {
      if (new_arm >= 1) a->has_helmet = true;
      a->armor_hits += (uint8_t)(new_arm - a->armor_lvl);
      a->armor_lvl = new_arm;
    }
  }
}

void game_spawn_test_arrow(int archer_idx, int arrow_id, float angle, float power) {
  if (archer_idx < 0 || archer_idx >= MAX_ARCHERS || !g.archers[archer_idx].active) return;
  g.archers[archer_idx].arrow_id = (uint8_t)(arrow_id % ARROW_COUNT);
  g.archers[archer_idx].aim_angle = angle;
  fire_archer_bow(archer_idx, power);
}

/* ------------------------------------------------------------------ Damage, Helmets, Death */
static void pop_helmet(Archer *a, float vx, float vy) {
  if (!a->has_helmet) return;
  a->has_helmet = false;
  float hx, hy, ha;
  world_pos(a->bodies[P_HEAD], &hx, &hy, &ha);
  burst_sparks(hx, hy + 0.08f, 0xFFE0, 8, 3.5f);
  int slot = -1;
  for (int i = 0; i < MAX_HELMETS; i++) {
    if (!g.helmets[i].active) { slot = i; break; }
  }
  if (slot < 0) slot = 0;
  if (g.helmets[slot].active && g.helmets[slot].body >= 0) world_destroy_body(g.helmets[slot].body);
  HelmetEnt *he = &g.helmets[slot];
  he->active = true;
  he->pic = a->helmet_pic;
  he->life = 4.0f;
  he->body = world_body(WB_DYNAMIC, hx, hy + 0.12f, ha, TAG_HELMET_KIND | slot, false, false, 0.9f, 0.1f, 0.1f);
  if (he->body >= 0) {
    world_add_circle(he->body, 0.14f, 0, 0, 0.8f, 0.4f, 0.35f, WC_HELMET, 0, false);
    world_set_vel(he->body, vx * 0.35f + rng_range(-1.2f, 1.2f), 2.8f + rng_range(0.5f, 1.8f));
    world_set_angvel(he->body, rng_range(-12.0f, 12.0f));
  }
}

static void kill_archer(int idx, int killer_idx, bool headshot) {
  Archer *a = &g.archers[idx];
  if (!a->alive) return;

  /* Extra lives check (PlayerStats.Web Lives upgrade or Angel Apple!) */
  if (a->is_player && a->lives > 0 && g.mode != MODE_PVP) {
    float hx, hy;
    world_pos(a->bodies[P_TORSO_T], &hx, &hy, NULL);
    if (hy > -4.8f) {
      a->lives--;
      a->hp = a->max_hp;
      a->stamina = a->max_stamina;
      a->poison_t = a->fire_t = a->shock_t = a->frost_t = 0.0f;
      burst_sparks(hx, hy, 0xFFE0, 14, 4.0f);
      add_popup(hx, hy + 0.45f, 0xFDE9, "-1 LIFE");
      return;
    }
  }

  a->alive = false;
  a->hp = 0.0f;
  a->drawing = false;
  a->pull = 0.0f;
  a->dead_t = 0.0f;

  /* BotStickman.DestroyFootJoint, and the joints go limp */
  drop_feet(a);
  if (a->shield_body >= 0) { world_destroy_body(a->shield_body); a->shield_body = -1; }
  for (int j = 0; j < 10; j++) {
    if (a->joints[j] >= 0) world_revolute_limit(a->joints[j], false);
  }

  float hx, hy;
  world_pos(a->bodies[P_HEAD], &hx, &hy, NULL);
  burst_blood(hx, hy, 12);

  if (!a->is_player && a->team == TEAM_ENEMY && (g.mode == MODE_SOLO || g.mode == MODE_COOP)) {
    g.kills++;
    bool is_boss = a->boss_kind != BOSS_NONE;
    int skull_gain = is_boss ? 30 : (headshot ? 2 : 1);
    g.skulls_run += skull_gain;
    if (g.prog) {
      g.prog->skulls += (uint32_t)skull_gain;
      g.prog->total_kills++;
      if (g.kills > g.prog->high_score) {
        int prev_best = g.prog->high_score;
        g.prog->high_score = (uint16_t)g.kills;
        for (int aid = 0; aid < ARROW_COUNT; aid++) {
          if (ARROW_SPECS[aid].threshold > prev_best && ARROW_SPECS[aid].threshold <= g.kills) {
            g.newly_unlocked_arrow = aid;
          }
        }
      }
    }
    /* Spray skulls! */
    int sp_n = is_boss ? 14 : (headshot ? 4 : 2);
    for (int k = 0; k < sp_n; k++) {
      add_particle(hx, hy, rng_range(-2.6f, 2.6f), rng_range(1.6f, 4.8f), rng_range(0.65f, 1.15f), 0xFFFF, 1, 2);
    }
    if (is_boss) {
      g.bosses_killed++;
      if (g.max_bots < 4) g.max_bots++;
      shake(0.22f, 0.30f);
    }
    /* CameraFit: UnitsSize 6.4 grows by UnitDelta 0.025 a kill, up to 20 kills */
    int z = g.kills < 20 ? g.kills : 20;
    g.cam_target_ortho = g.cam_base_ortho * (6.4f + 0.025f * (float)z) / 6.4f;
  } else if (g.mode == MODE_PVP && a->is_player && !g.round_over) {
    g.round_over = true;
    g.round_winner = a->player_idx == 0 ? 1 : 0;
    g.pvp_score[g.round_winner]++;
    g.round_timer = 2.0f;
    if (g.pvp_score[g.round_winner] >= 5) {
      g.over = true;
      g.won = (g.round_winner == 0);
      if (g.prog) {
        if (g.round_winner == 0) g.prog->pvp_wins1++;
        else g.prog->pvp_wins2++;
      }
    }
    add_popup(0.0f, 1.4f, 0xFFE0, g.round_winner == 0 ? "P1 WINS!" : "P2 WINS!");
  } else if (a->is_player && (g.mode == MODE_SOLO || g.mode == MODE_COOP)) {
    /* Check if any player is still alive */
    bool any_alive = false;
    for (int i = 0; i < MAX_ARCHERS; i++) {
      if (g.archers[i].active && g.archers[i].is_player && g.archers[i].alive) any_alive = true;
    }
    if (!any_alive) {
      g.over = true;
      if (g.prog) save_write(g.prog);
    }
  }
  (void)killer_idx;
}

static void damage_archer(int idx, int part, float dmg, float imp_x, float imp_y, int attacker_idx, uint8_t special, bool pierce_helm) {
  if (idx < 0 || idx >= MAX_ARCHERS) return;
  Archer *a = &g.archers[idx];
  if (!a->active) return;

  bool headshot = (part == P_HEAD);
  /* Helmet blocks headshots unless pierced (Sai/Laser/Explosion)! */
  if (headshot && a->has_helmet && !pierce_helm) {
    pop_helmet(a, imp_x, imp_y);
    world_apply_impulse(a->bodies[P_HEAD], imp_x * 0.25f, imp_y * 0.25f);
    return;
  }

  /* Body/limb armor reduces damage */
  float mult = PART_DMG[part < P_COUNT ? part : P_TORSO_T];
  if (!headshot && a->armor_hits > 0 && !pierce_helm && (part == P_TORSO_T || part == P_TORSO_B)) {
    a->armor_hits--;
    dmg *= 0.45f;
    float px, py;
    world_pos(a->bodies[part], &px, &py, NULL);
    burst_sparks(px, py, 0xCE79, 6, 3.0f);
  }

  float total = dmg * mult;
  if (a->alive) {
    a->hp -= total;
    a->hit_flash = 0.6f;
    a->hit_part = (int8_t)part;
    if (special == SP_POISON) a->poison_t = 4.5f;
    if (special == SP_FIRE || special == SP_SPARKLER) a->fire_t = 3.5f;
    if (special == SP_ELECTRO) a->shock_t = 1.6f;
    if (special == SP_BALLOON) {
      a->balloon_t = 4.0f;
      drop_feet(a);
    }
    if (special == SP_VAMPIRE && attacker_idx >= 0 && attacker_idx < MAX_ARCHERS && g.archers[attacker_idx].alive) {
      Archer *att = &g.archers[attacker_idx];
      att->hp = clampf(att->hp + total * 0.45f, 0.0f, att->max_hp);
      float ax, ay;
      world_pos(att->bodies[P_HEAD], &ax, &ay, NULL);
      add_popup(ax, ay + 0.35f, 0xFACA, "+HP");
    }
  }

  float px, py;
  world_pos(a->bodies[part < P_COUNT ? part : P_TORSO_T], &px, &py, NULL);
  world_apply_impulse(a->bodies[part < P_COUNT ? part : P_TORSO_T], imp_x, imp_y);
  burst_blood(px, py, headshot ? 10 : 5);
  if (headshot) shake(0.10f, 0.14f);

  if (a->alive && a->hp <= 0.0f) {
    /* BodyPart.Detach: fatal unarmored headshot or heavy blade detaches joint! */
    bool cruelty = !g.prog || setting_on(g.prog, SET_CRUELTY);
    if (cruelty && headshot && a->joints[1] >= 0 && (special == SP_AXE || special == SP_SWORD || total >= 65.0f)) {
      world_destroy_joint(a->joints[1]);
      a->joints[1] = -1;
      world_apply_impulse(a->bodies[P_HEAD], imp_x * 0.6f, fabsf(imp_y) * 0.5f + 0.18f);
    }
    kill_archer(idx, attacker_idx, headshot);
  }
}

/* ------------------------------------------------------------------ Apples (Thrower) */
static void spawn_apple(void) {
  int slot = -1;
  for (int i = 0; i < MAX_APPLES; i++) {
    if (!g.apples[i].active) { slot = i; break; }
  }
  if (slot < 0) return;

  AppleEnt *ap = &g.apples[slot];
  ap->active = true;
  ap->used = false;
  ap->life = 8.5f;
  ap->phase = rng_range(0.0f, 6.28f);

  /* Angel apple rare chance, else uniform Red/Green/Yellow (exact Apple.RandomType) */
  if (g.mode == MODE_SOLO && rng_f() < g.angel_prob) {
    ap->kind = APPLE_ANGEL;
  } else {
    ap->kind = (uint8_t)rng_int(3);
  }

  /* Thrower at (2, -5) throws from one of its points, 1.2 m apart from -1.6 to 6.8 (those on screen) */
  float x = rng_range(-1.4f, 1.8f);
  if (g.mode != MODE_PVP) {
    float right = g.cam_x + g.cam_ortho * (4.0f / 3.0f) - 0.4f;
    int n = 0;
    while (n < 8 && -1.6f + 1.2f * (float)n <= right) n++;
    x = -1.6f + 1.2f * (float)rng_int(n > 0 ? n : 1);
  }
  float y = g.cam_y - g.cam_ortho - 0.35f;
  ap->body = world_body(WB_DYNAMIC, x, y, 0.0f, MK_APPLE(slot), false, false, 0.42f, 0.12f, 0.15f);
  if (ap->body < 0) { ap->active = false; return; }
  world_add_circle(ap->body, 0.17f, 0, 0, 0.6f, 0.3f, 0.3f, WC_APPLE, 0, false); /* Apple.prefab at 0.4 */
  world_set_mass(ap->body, 0.5f); /* Exact AppleMass = 0.5 */
  world_set_vel(ap->body, rng_range(-0.7f, 0.7f), rng_range(5.6f, 7.2f));
  world_set_angvel(ap->body, rng_range(-4.0f, 4.0f));
}

static void trigger_apple(int apple_idx, int shooter_idx) {
  AppleEnt *ap = &g.apples[apple_idx];
  if (!ap->active || ap->used) return;
  ap->used = true;
  float ax, ay;
  world_pos(ap->body, &ax, &ay, NULL);

  if (shooter_idx >= 0 && shooter_idx < MAX_ARCHERS && g.archers[shooter_idx].alive) {
    Archer *a = &g.archers[shooter_idx];
    if (ap->kind == APPLE_RED) {
      a->hp = clampf(a->hp + 30.0f, 0.0f, a->max_hp);
      add_popup(ax, ay + 0.2f, 0xFACA, "+30 HEALTH");
      burst_sparks(ax, ay, 0xF800, 10, 3.0f);
    } else if (ap->kind == APPLE_GREEN) {
      a->stamina_cap = a->max_stamina;
      a->stamina = clampf(a->stamina + 30.0f, 0.0f, a->max_stamina);
      a->tired = false;
      add_popup(ax, ay + 0.2f, 0x653F, "+30 STAMINA");
      burst_sparks(ax, ay, 0x47E0, 10, 3.0f);
    } else if (ap->kind == APPLE_YELLOW) {
      a->stamina_cap = a->max_stamina;
      a->hp = clampf(a->hp + 30.0f, 0.0f, a->max_hp);
      a->stamina = clampf(a->stamina + 30.0f, 0.0f, a->max_stamina);
      a->tired = false;
      add_popup(ax, ay + 0.2f, 0xFE45, "+30 +30");
      burst_sparks(ax, ay, 0xFFE0, 12, 3.4f);
    } else {
      /* Exact Angel Apple: +90 HP, +90 Stamina, +1 Life, halves probability */
      a->stamina_cap = a->max_stamina;
      a->hp = clampf(a->hp + 90.0f, 0.0f, a->max_hp);
      a->stamina = clampf(a->stamina + 90.0f, 0.0f, a->max_stamina);
      a->tired = false;
      if (a->lives < 3) a->lives++;
      g.angel_prob *= 0.5f;
      add_popup(ax, ay + 0.2f, 0xFDE9, "+1 LIFE");
      burst_sparks(ax, ay, 0xFFE0, 18, 4.2f);
    }
  }
  world_destroy_body(ap->body);
  ap->body = -1;
  ap->active = false;
}

/* ------------------------------------------------------------------ Bot Spawner */
/* BlockBot prefabs: the stickman's origin and scale in the prefab, its legs (Leg.1 / Leg.2 root angles and knee
 * turns in degrees, before the bot's mirroring), and the Square.Rounded.1 blocks it stands on (1.75 units a side). */
typedef struct {
  float x, y, w, h, rot;
} Blk;
typedef struct {
  float sx, sy, st;
  float leg1, knee1, leg2, knee2;
  uint8_t n;
  Blk b[4];
} Layout;

#define B3(y, s) { { -0.52f, y, s, s, 0 }, { 0, y, s, s, 0 }, { 0.52f, y, s, s, 0 } }
static const Layout BOTS[8] = {
  { 0.07f, 0.58f, 0.25f, -112, -15, -85, 0, 3, B3(-0.8f, 0.3f) },
  { 0.0f, 0.679f, 0.25f, -135, 0, -45, 0, 1, { { 0, -0.32f, 0.4f, 0.4f, 45 } } },
  { 0.0f, 0.4f, 0.25f, -178, 0, -2, 0, 2, { { -0.7f, -0.35f, 0.225f, 0.225f, 0 }, { 0.7f, -0.35f, 0.225f, 0.225f, 0 } } },
  { 0.0f, 0.67f, 0.25f, -135, 0, -45, 0, 2, { { -0.69f, -0.45f, 0.24f, 0.24f, 45 }, { 0.69f, -0.45f, 0.24f, 0.24f, 45 } } },
  { 0.0f, 0.7f, 0.25f, -100, -80, -2, -87, 3, B3(-0.4f, 0.3f) },
  { 0.2f, 0.57f, 0.25f, 160, 121, -20, 0, 3, B3(-0.4f, 0.3f) },
  { 0.03f, 0.605f, 0.25f, -110, 0, -10, -70, 2, { { -0.252f, -0.61f, 0.4f, 0.4f, 0 }, { 0.31f, -0.736f, 0.25f, 0.25f, 0 } } },
  { 0.06f, 0.6f, 0.25f, -158, 52, -77, 0, 2, { { 0.23f, -0.645f, 0.35f, 0.35f, 0 }, { -0.29f, -0.73f, 0.25f, 0.25f, 0 } } },
};
/* Bot.Boss.1..5 and the Snowman, in BOSS_* order */
static const Layout BOSSES[6] = {
  { 0.0f, 0.7f, 0.25f, -112, -15, -60, -16, 3, B3(-0.66f, 0.3f) },
  { 0.75f, 0.447f, 0.2f, -112, -15, -60, -16, 4,
    { { -0.52f, -0.69f, 0.3f, 0.3f, 0 }, { 0, -0.69f, 0.3f, 0.3f, 0 }, { 0.52f, -0.69f, 0.3f, 0.3f, 0 }, { 1.04f, -0.69f, 0.3f, 0.3f, 0 } } },
  { 0.0f, 0.7f, 0.25f, -112, -15, -60, -16, 3, B3(-0.66f, 0.3f) },
  { 0.0f, 0.97f, 0.2f, -112, -15, -60, -16, 3,
    { { -0.52f, -1.0f, 0.3f, 0.25f, 0 }, { 0, -1.0f, 0.3f, 0.25f, 0 }, { 0.52f, -1.0f, 0.3f, 0.25f, 0 } } },
  { 0.26f, 0.1f, 0.2f, -112, -15, -60, -16, 3,
    { { -0.52f, -1.0f, 0.3f, 0.25f, 0 }, { 0, -1.0f, 0.3f, 0.25f, 0 }, { 0.52f, -1.0f, 0.3f, 0.25f, 0 } } },
  { 0.05f, 0.53f, 0.25f, -90, 0, -90, 0, 3,
    { { -0.51f, -0.8f, 0.3f, 0.3f, 0 }, { 0, -0.8f, 0.3f, 0.3f, 0 }, { 0.51f, -0.8f, 0.3f, 0.3f, 0 } } },
};

/* Leg angle (0 = down, + toward +x) of a Unity leg pointing at `deg`, on a bot mirrored to face -x */
static float mirrored_leg(float deg) {
  float t = deg * (PI_F / 180.0f);
  return atan2f(-cosf(t), -sinf(t));
}

/* Places a BlockBot prefab (root scale k) with its blocks at (rx, ry) */
static int place_bot(const Layout *L, float k, float rx, float ry, uint8_t boss_kind) {
  int8_t blk[5] = { -1, -1, -1, -1, -1 };
  for (int i = 0; i < L->n; i++) {
    const Blk *b = &L->b[i];
    float w = 1.75f * b->w * k, h = 1.75f * b->h * k;
    blk[i] = (int8_t)add_platform_rot(rx + b->x * k, ry + b->y * k, w, h, b->rot * (PI_F / 180.0f), false, false, false,
                                       0, 0, PL_BLOCK);
    if (blk[i] >= 0) g.plats[blk[i]].shade = (uint8_t)(i & 1);
  }
  if (boss_kind == BOSS_TOWER) {
    /* Boss.4's turret: its floor carries the boss, decks hide the legs */
    blk[3] = (int8_t)add_platform(rx, ry, 1.2f * k / 1.5f, 0.25f, false, false, false, 0, 0, PL_DECK);
  }
  float st = L->st * k;
  float s = st / 0.225f;
  float ox = rx + L->sx * k, oy = ry + L->sy * k;
  pose.on = true;
  pose.hip_y = oy - 1.85f * st;
  /* Leg.1 is the bot's right leg once mirrored, Leg.2 its left */
  pose.leg[2] = mirrored_leg(L->leg1);
  pose.leg[3] = mirrored_leg(L->leg1 + L->knee1);
  pose.leg[0] = mirrored_leg(L->leg2);
  pose.leg[1] = mirrored_leg(L->leg2 + L->knee2);
  memcpy(pose.blk, blk, sizeof blk);
  int ai = spawn_archer(ox, 0.0f, -1, TEAM_ENEMY, false, true, 0, boss_kind, -1, s);
  pose.on = false;
  if (ai < 0) {
    for (int i = 0; i < 5; i++) destroy_platform(blk[i]);
    return -1;
  }
  Archer *a = &g.archers[ai];
  a->root_x = rx;
  a->root_y = ry;
  a->bar_x = rx;
  a->bar_y = ry + 1.39f * k; /* the red bar over Bot.3 hangs 1.25 m over its origin */
  if (boss_kind == BOSS_TOWER) a->bar_y += 0.97f * k; /* Boss.4 stands 0.97 up its scaffold */
  return ai;
}

static void spawn_wave_bot(void) {
  /* Count live enemies */
  int enemies = 0;
  bool boss_alive = false;
  for (int i = 0; i < MAX_ARCHERS; i++) {
    if (g.archers[i].active && g.archers[i].team == TEAM_ENEMY && g.archers[i].alive) {
      enemies++;
      if (g.archers[i].boss_kind != BOSS_NONE) boss_alive = true;
    }
  }
  if (boss_alive || enemies >= g.max_bots) return;

  /* A boss every 20 kills (20, 40, 60, ...) */
  bool spawn_boss = (g.kills / 20) > g.bosses_killed;
  if (spawn_boss && enemies > 0) return; /* wait until the arena is clear */

  /* Spawner at (2.5, -0.75) with xBounds -1.3..1.4 and yBounds -1.1..1.1; the first bot at (2.5, 0.7).
   * The calculator's 4:3 screen is narrower: bots stay where they can be seen. */
  float max_x = g.cam_x + g.cam_ortho * (4.0f / 3.0f) - 0.8f;
  float x = 2.5f, y = 0.7f;
  int layout = 2; /* Bot.3, the first one */
  if (g.kills > 0 || enemies > 0) {
    layout = rng_int(8);
    for (int tries = 0; tries < 10; tries++) {
      x = rng_range(1.2f, fminf(3.9f, max_x));
      y = rng_range(-1.85f, 0.35f);
      bool ok = true;
      for (int i = 0; i < MAX_ARCHERS; i++) {
        Archer *o = &g.archers[i];
        if (!o->active || o->is_player) continue;
        if (fabsf(o->root_x - x) < 1.5f && fabsf(o->root_y - y) < 1.6f) ok = false;
      }
      if (ok) break;
    }
  }
  if (x > max_x) x = max_x;

  if (spawn_boss) {
    static const uint8_t CYCLE[6] = { BOSS_GIANT, BOSS_BALLISTA, BOSS_KNIGHT, BOSS_TOWER, BOSS_SHIELD, BOSS_SNOWMAN };
    uint8_t boss_kind = CYCLE[g.bosses_killed % 6];
    float bx = fminf(2.6f, max_x - 0.6f), by = boss_kind == BOSS_TOWER ? -0.3f : -0.6f;
    if (place_bot(&BOSSES[boss_kind - 1], 1.5f, bx, by, boss_kind) < 0) return;
    static const char *const BNAMES[7] = { "", "GIANT", "BALLISTA", "KNIGHT", "TOWER", "SHIELD", "SNOWMAN" };
    add_popup(bx, by + 2.6f, 0xFDE9, BNAMES[boss_kind]);
    shake(0.14f, 0.25f);
    return;
  }
  place_bot(&BOTS[layout], 0.9f, x, y, BOSS_NONE);
}

/* ------------------------------------------------------------------ PvP Arena Setup */
static void setup_pvp_round(void) {
  world_begin();
  memset(g.archers, 0, sizeof g.archers);
  memset(g.arrows, 0, sizeof g.arrows);
  memset(g.apples, 0, sizeof g.apples);
  memset(g.plats, 0, sizeof g.plats);
  memset(g.props, 0, sizeof g.props);
  memset(g.helmets, 0, sizeof g.helmets);
  memset(g.parts, 0, sizeof g.parts);
  memset(g.beams, 0, sizeof g.beams);
  n_cevents = 0;

  /* Scene.PvP: CameraFit 9 units each side of (0, 0.5), towers at 0.9 on x = +-7, Stickman 0.2 */
  g.cam_x = 0.0f;
  g.cam_y = 0.5f;
  g.cam_ortho = g.cam_target_ortho = g.cam_base_ortho = 9.0f * 240.0f / 320.0f;
  g.round_over = false;

  float top = -1.234f, tw = 3.0f * 0.769f * 0.9f;
  add_platform(-7.0f, top - 2.5f, tw, 5.0f, true, true, false, 0, 0, PL_TOWER);
  add_platform( 7.0f, top - 2.5f, tw, 5.0f, true, true, false, 0, 0, PL_TOWER);

  bool p2_cpu = (g.prog && g.prog->pvp_cpu != 0);
  int p1 = spawn_archer(-7.0f, top, +1, TEAM_PLAYER, true, false, 0, BOSS_NONE, 0, 0.2f / 0.225f);
  int p2 = spawn_archer( 7.0f, top, -1, TEAM_ENEMY,  true, p2_cpu, 1, BOSS_NONE, 1, 0.2f / 0.225f);
  if (p1 >= 0 && g.pvp_score[0] > g.pvp_score[1]) g.archers[p1].has_crown = true;
  if (p2 >= 0 && g.pvp_score[1] > g.pvp_score[0]) g.archers[p2].has_crown = true;

  /* 5 official PvP modes (Mode.1..5) */
  switch (g.pvp_arena) {
    case 1: { /* Mode.2: Rotating Windmill */
      int hub = add_platform(0.0f, 0.2f, 0.35f, 0.35f, false, false, false, 0, 0, 1);
      int b1 = add_prop(1, 0.0f, 0.2f, 3.2f, 0.24f, WB_DYNAMIC, 1.0f);
      if (hub >= 0 && b1 >= 0) {
        world_set_gravity(g.props[b1].body, 0.0f);
        g.props[b1].joint = world_revolute(g.plats[hub].body, g.props[b1].body, 0, 0, 0, 0, false, 0, 0, true, 1.35f, 40.0f);
      }
      break;
    }
    case 2: { /* Mode.3: Tall Bamboo Pillars */
      add_platform(0.0f, -2.1f, 3.2f, 0.45f, false, false, false, 0, 0, 1);
      for (int k = -1; k <= 1; k++) {
        add_prop(2, (float)k * 0.9f, -0.55f, 0.24f, 2.5f, WB_DYNAMIC, 0.7f);
      }
      break;
    }
    case 3: { /* Mode.4: Physics Tower */
      add_platform(0.0f, -2.0f, 2.4f, 0.45f, false, false, false, 0, 0, 1);
      for (int r = 0; r < 4; r++) {
        add_prop(0, -0.45f, -1.45f + (float)r * 0.62f, 0.58f, 0.58f, WB_DYNAMIC, 1.0f);
        add_prop(0,  0.45f, -1.45f + (float)r * 0.62f, 0.58f, 0.58f, WB_DYNAMIC, 1.0f);
      }
      break;
    }
    case 4: { /* Mode.5: Center Boss Interference */
      int pid = add_platform(0.0f, -0.8f, 1.8f, 0.42f, false, true, false, 0, 0, 1);
      if (pid >= 0) {
        spawn_archer(0.0f, -0.59f, rng_int(2) ? 1 : -1, TEAM_BOSS_NEUTRAL, false, true, 0, BOSS_SHIELD, pid, 1.33f);
      }
      break;
    }
    default:
      /* Mode.1: Clean open arena */
      break;
  }
}

/* ------------------------------------------------------------------ Lifecycle */
void game_init(Progress *prog) {
  memset(&g, 0, sizeof g);
  g.prog = prog;
  g.rng = 0x13579BDFu;
  g.newly_unlocked_arrow = -1;
}

void game_stop(void) {
  world_end();
  memset(g.archers, 0, sizeof g.archers);
  memset(g.arrows, 0, sizeof g.arrows);
  memset(g.apples, 0, sizeof g.apples);
  memset(g.plats, 0, sizeof g.plats);
  memset(g.props, 0, sizeof g.props);
  memset(g.helmets, 0, sizeof g.helmets);
}

void game_start(int mode) {
  g.mode = mode;
  g.over = false;
  g.over_t = 0.0f;
  g.won = false;
  g.round_over = false;
  g.kills = 0;
  g.skulls_run = 0;
  g.newly_unlocked_arrow = -1;
  g.bosses_killed = 0;
  g.max_bots = (mode == MODE_COOP) ? 2 : 1;
  g.spawn_timer = 0.4f;
  g.apple_timer = rng_range(2.0f, 12.0f); /* Thrower.InitInterval */
  g.angel_prob = 0.08f;
  g.pvp_score[0] = g.pvp_score[1] = 0;
  g.pvp_round = 1;
  g.pvp_arena = g.prog ? g.prog->pvp_mode : 0;
  g.shake_t = 0.0f;
  g.tick = 0;
  memset(g.popups, 0, sizeof g.popups);

  if (mode == MODE_PVP) {
    setup_pvp_round();
    return;
  }

  world_begin();
  memset(g.archers, 0, sizeof g.archers);
  memset(g.arrows, 0, sizeof g.arrows);
  memset(g.apples, 0, sizeof g.apples);
  memset(g.plats, 0, sizeof g.plats);
  memset(g.props, 0, sizeof g.props);
  memset(g.helmets, 0, sizeof g.helmets);
  memset(g.parts, 0, sizeof g.parts);
  memset(g.beams, 0, sizeof g.beams);
  n_cevents = 0;

  /* Scene.unity: CameraFit 6.4 units each side at 16:9 is 3.479 high; the 4:3 screen keeps that height and
   * looks a little left so the tower and the bots both fit */
  g.cam_base_ortho = g.cam_ortho = g.cam_target_ortho = 3.4786568f;
  g.cam_x = -0.3f;
  g.cam_y = 0.0f;

  if (mode == MODE_COOP) {
    /* Scene.PvE: a two-floor tower at (-4.25, -2.45), a player on each floor */
    g.cam_x = -0.85f;
    g.cam_y = -0.3f;
    float tw = 3.0f * 0.769f;
    add_platform(-4.25f, -2.063f - 2.5f, tw, 5.0f, true, true, false, 0, 0, PL_TOWER);
    add_platform(-4.25f, 0.737f - 0.387f, tw, 0.774f, true, true, false, 0, 0, PL_FLOOR);
    bool ai_ally = (g.prog && g.prog->coop_ai != 0);
    spawn_archer(-4.27f, 0.737f, +1, TEAM_PLAYER, true, false, 0, BOSS_NONE, 1, 1.0f);
    spawn_archer(-4.27f, -2.063f, +1, TEAM_PLAYER, true, ai_ally, 1, BOSS_NONE, 0, 1.0f);
    spawn_wave_bot();
    return;
  }

  /* Tower at (-3.5, -1.55), 1.1 wide: 3 tiles of 0.851 m, top at -1.163 */
  add_platform(-3.5f, -1.163f - 2.5f, 3.0f * 0.769f * 1.1f, 5.0f, true, true, false, 0, 0, PL_TOWER);
  int p = spawn_archer(-3.5f, -1.163f, +1, TEAM_PLAYER, true, (mode == MODE_MENU), 0, BOSS_NONE, 0, 1.0f);
  if (mode == MODE_MENU && p >= 0) g.archers[p].aim_angle = 0.8f; /* the menu's archer holds the bow up */
  if (mode == MODE_SOLO) spawn_wave_bot();
}

/* ------------------------------------------------------------------ Box2D Contact Callbacks */
bool game_contact_enabled(int tag_a, int tag_b, int body_a, int body_b) {
  (void)body_a; (void)body_b;
  int ka = TAG_KIND(tag_a), kb = TAG_KIND(tag_b);
  /* Ignore arrow hitting its shooter during launch grace period (first 0.16s) */
  if (ka == TAG_ARROW_KIND && kb == TAG_PART_KIND) {
    ArrowEnt *ar = &g.arrows[ARROW_IDX(tag_a)];
    if (ar->active && ar->age < 0.16f && PART_ARCHER(tag_b) == ar->owner_idx) return false;
    if (ar->stuck) return false;
  }
  if (kb == TAG_ARROW_KIND && ka == TAG_PART_KIND) {
    ArrowEnt *ar = &g.arrows[ARROW_IDX(tag_b)];
    if (ar->active && ar->age < 0.16f && PART_ARCHER(tag_a) == ar->owner_idx) return false;
    if (ar->stuck) return false;
  }
  return true;
}

void game_contact(int tag_a, int tag_b, int body_a, int body_b, float speed, float wx, float wy) {
  if (n_cevents >= MAX_CEVENTS) return;
  cevents[n_cevents++] = (CEvent){ tag_a, tag_b, body_a, body_b, speed, wx, wy };
}

static void handle_arrow_hit(int aidx, int other_tag, int other_body, float speed, float wx, float wy) {
  if (aidx < 0 || aidx >= MAX_ARROWS) return;
  ArrowEnt *ar = &g.arrows[aidx];
  if (!ar->active || ar->stuck) return;
  const ArrowSpec *sp = &ARROW_SPECS[ar->arrow_id < ARROW_COUNT ? ar->arrow_id : 0];
  int ok = TAG_KIND(other_tag);

  /* Hit Apple! (Exact Arrow.HitToApple: 0.85x speed pass-through + heal) */
  if (ok == TAG_APPLE_KIND) {
    float vx0, vy0;
    world_vel(ar->body, &vx0, &vy0, NULL);
    world_set_vel(ar->body, vx0 * 0.85f, vy0 * 0.85f);
    trigger_apple(APPLE_IDX(other_tag), ar->owner_idx);
    return;
  }

  /* Mid-air Arrow Clash! (Exact Arrow.HitToArrow: sparks + high-speed ignition!) */
  if (ok == TAG_ARROW_KIND) {
    int bidx = ARROW_IDX(other_tag);
    if (bidx >= 0 && bidx < MAX_ARROWS && g.arrows[bidx].active && !g.arrows[bidx].stuck) {
      if (speed > 4.0f) {
        burst_sparks(wx, wy, 0xFFE0, 6, 3.5f);
        if (speed * speed > 140.0f) {
          ar->on_fire = true;
          g.arrows[bidx].on_fire = true;
          burst_sparks(wx, wy, 0xFD20, 10, 4.2f);
        }
      }
    }
    return;
  }

  float vx, vy;
  world_vel(ar->body, &vx, &vy, NULL);

  /* Bomb / Rocket / Firework / Cracker / TNT impacts */
  if (ar->is_bomb || sp->special == SP_ROCKET || sp->special == SP_FIREWORK) {
    if (!ar->exploded) {
      ar->exploded = true;
      explode_at(wx, wy, ar->is_bomb ? 1.5f : 1.9f, ar->damage * 1.4f, 4.5f, ar->owner_idx, 0xFD20);
      destroy_arrow(aidx);
    }
    return;
  }
  if (sp->special == SP_ARROWRAIN && ar->sub_count == 0) {
    /* Rain 6 arrows from sky above impact! */
    for (int k = 0; k < 6; k++) {
      float rx = wx + rng_range(-1.4f, 1.4f);
      float ry = g.cam_y + g.cam_ortho + 0.6f + (float)k * 0.35f;
      spawn_arrow_raw(ar->owner_idx, 0, rx, ry, rng_range(-0.6f, 0.6f), -9.0f, ar->damage * 0.65f, false, false, false, 1);
    }
    ar->sub_count = 1;
  }

  if (ok == TAG_PART_KIND) {
    int ti = PART_ARCHER(other_tag);
    int pi = PART_IDX(other_tag);
    if (ar->age < 0.16f && ti == ar->owner_idx) return;
    float imp_scale = 0.045f + sp->mass * 0.03f;
    if (sp->special == SP_CHAIN || sp->special == SP_BALLS || sp->special == SP_AXE || sp->special == SP_SWORD)
      imp_scale *= 1.8f;
    if (sp->special == SP_TELESCOP) imp_scale *= 1.5f;
    bool pierce = (sp->special == SP_SAI || sp->special == SP_AXE || ar->is_bullet);
    uint8_t hit_sp = (ar->on_fire && sp->special == SP_NONE) ? SP_FIRE : sp->special;
    damage_archer(ti, pi, ar->damage, vx * imp_scale, vy * imp_scale, ar->owner_idx, hit_sp, pierce);

    if (sp->special == SP_ELECTRO) {
      add_beam(wx, wy, wx + rng_range(-0.4f, 0.4f), wy + rng_range(-0.4f, 0.4f), 0x5FFF, 0.18f);
      burst_sparks(wx, wy, 0x5FFF, 10, 4.0f);
    } else if (sp->special == SP_HOOK && ar->owner_idx < MAX_ARCHERS && g.archers[ar->owner_idx].active) {
      /* Yank target toward shooter! */
      drop_feet(&g.archers[ti]);
      float ox, oy;
      world_pos(g.archers[ar->owner_idx].bodies[P_TORSO_T], &ox, &oy, NULL);
      float dx = ox - wx, dy = oy - wy;
      float d = sqrtf(dx * dx + dy * dy);
      if (d > 0.2f) {
        world_apply_impulse(g.archers[ti].bodies[P_TORSO_T], (dx / d) * 0.9f, (dy / d) * 0.6f + 0.45f);
        add_beam(ox, oy, wx, wy, 0xC618, 0.30f);
      }
    } else if (sp->special == SP_SHURIKEN && ar->sub_count == 0) {
      for (int k = 0; k < 3; k++) {
        float a2 = rng_range(0.0f, 2.0f * PI_F);
        spawn_arrow_raw(ar->owner_idx, 7, wx, wy, cosf(a2) * 5.0f, sinf(a2) * 5.0f, ar->damage * 0.5f, true, false, false, 1);
      }
    } else if (sp->special == SP_TRAP) {
      burst_sparks(wx, wy, 0xF800, 8, 3.0f);
      g.archers[ti].shock_t = 1.2f;
    }

    if (ar->is_bullet) {
      destroy_arrow(aidx);
      return;
    }

    /* Stick into body part with WeldJoint! */
    ar->stuck = true;
    ar->stuck_archer = ti;
    ar->stuck_part = pi;
    ar->life = (sp->special == SP_TNT) ? 1.4f : 4.5f;
    ar->weld_joint = world_weld(ar->body, other_body, wx, wy);
    world_no_collide(ar->body);
  } else if (ok == TAG_GROUND || ok == TAG_PROP_KIND) {
    if (ar->is_bullet) {
      burst_sparks(wx, wy, 0xFFE0, 4, 2.2f);
      destroy_arrow(aidx);
      return;
    }
    if (ar->is_saw && ar->age < 2.0f) {
      /* Sawblade bounces & sparks off walls! */
      burst_sparks(wx, wy, 0xFFE0, 4, 2.5f);
      return;
    }
    if (speed > 2.2f) burst_sparks(wx, wy, 0xFFE0, 4, 2.2f);
    ar->stuck = true;
    ar->life = (sp->special == SP_TNT) ? 1.4f : 4.0f;
    ar->weld_joint = world_weld(ar->body, other_body, wx, wy);
    world_no_collide(ar->body);
  }
}

/* ------------------------------------------------------------------ Archer Balance & Controls */
static void balance_body(int bid, float target_angle, float stiffness, float max_w) {
  float x, y, a, vx, vy, w;
  world_pos(bid, &x, &y, &a);
  world_vel(bid, &vx, &vy, &w);
  float err = wrap_angle(target_angle - a);
  float want_w = clampf(err * stiffness, -max_w, max_w);
  float next_w = w + (want_w - w) * 0.35f;
  world_set_angvel(bid, next_w);
}

static bool archer_grounded(const Archer *a) {
  float lx, ly, rx, ry;
  world_pos(a->bodies[P_LEG_L2], &lx, &ly, NULL);
  world_pos(a->bodies[P_LEG_R2], &rx, &ry, NULL);
  uint16_t mask = (uint16_t)((1u << WC_GROUND) | (1u << WC_PROP));
  RayHit h1 = world_raycast(lx, ly, lx, ly - 0.38f * a->scale, mask, a->group);
  if (h1.hit) return true;
  RayHit h2 = world_raycast(rx, ry, rx, ry - 0.38f * a->scale, mask, a->group);
  return h2.hit;
}

static void archer_jump(Archer *a, float dir_x) {
  if (!a->alive || a->jump_cd > 0.0f || a->stamina < 5.0f) return;
  if (!archer_grounded(a)) return;
  /* Exact PlayerStickman.Jump: stamina -5, crisp directional jump */
  a->stamina = clampf(a->stamina - 5.0f, 0.0f, a->stamina_cap);
  a->jump_cd = 0.55f;
  for (int p = 0; p < P_COUNT; p++) {
    float vx, vy;
    world_vel(a->bodies[p], &vx, &vy, NULL);
    world_set_vel(a->bodies[p], vx + dir_x * 2.0f, vy + 4.9f);
  }
}

static float solve_ballistic_angle(float sx, float sy, float tx, float ty, float v, float g_acc, int8_t facing) {
  float dx = (tx - sx) * (float)facing;
  float dy = ty - sy;
  if (dx < 0.4f) dx = 0.4f;
  float v2 = v * v;
  float disc = v2 * v2 - g_acc * (g_acc * dx * dx + 2.0f * dy * v2);
  if (disc < 0.0f) return 0.58f; /* high lob */
  /* Low arc solution */
  float ang = atan2f(v2 - sqrtf(disc), g_acc * dx);
  return clampf(ang, -0.55f, 1.15f);
}

static void step_archer_ai(int idx) {
  Archer *a = &g.archers[idx];
  if (!a->alive) return;

  /* Find nearest opposing live target */
  int best = -1;
  float best_d = 1e9f;
  float sx, sy;
  world_pos(a->bodies[P_HEAD], &sx, &sy, NULL);
  for (int i = 0; i < MAX_ARCHERS; i++) {
    if (i == idx || !g.archers[i].active || !g.archers[i].alive) continue;
    if (a->team != TEAM_BOSS_NEUTRAL && g.archers[i].team == a->team) continue;
    float tx, ty;
    world_pos(g.archers[i].bodies[P_HEAD], &tx, &ty, NULL);
    float d = fabsf(tx - sx) + fabsf(ty - sy);
    if (d < best_d) { best_d = d; best = i; }
  }
  if (best < 0) {
    a->drawing = false;
    a->pull = clampf(a->pull - DT * 2.0f, 0.0f, 1.0f);
    return;
  }

  float tx, ty;
  world_pos(g.archers[best].bodies[P_HEAD], &tx, &ty, NULL);
  if (a->team == TEAM_BOSS_NEUTRAL) {
    a->facing = (tx >= sx) ? 1 : -1;
  }

  if (!a->drawing) {
    a->ai_timer -= DT;
    if (a->ai_timer <= 0.0f) {
      float v = a->shot_force * 1.05f;
      const ArrowSpec *sp = &ARROW_SPECS[a->arrow_id < ARROW_COUNT ? a->arrow_id : 0];
      float ideal = solve_ballistic_angle(sx, sy, tx, ty, v, 9.81f * sp->grav_scale, a->facing);
      /* Spread scaled by AimFactor (weak early bots miss more so players can learn, scaling up!) */
      float spread = a->aim_factor * (a->aim_factor >= 3.8f ? 0.1f : 0.042f);
      a->ai_target_angle = clampf(ideal + rng_range(-spread, spread), -0.65f, 1.25f);
      a->drawing = true;
      a->pull = 0.0f;
      a->ai_hold_t = rng_range(0.65f, 1.15f);
    }
  } else {
    float da = a->ai_target_angle - a->aim_angle;
    a->aim_angle += clampf(da, -2.5f * DT, 2.5f * DT);
    a->pull = clampf(a->pull + DT * 1.15f, 0.0f, 1.0f);
    a->ai_hold_t -= DT;
    if (a->ai_hold_t <= 0.0f && a->pull >= 0.72f) {
      if (g.mode != MODE_MENU) fire_archer_bow(idx, a->pull);
      a->drawing = false;
      a->pull = 0.0f;
      float base_lo = (a->boss_kind != BOSS_NONE) ? 0.95f : (a->aim_factor >= 3.8f ? 2.5f : 1.25f);
      float base_hi = (a->boss_kind != BOSS_NONE) ? 1.65f : (a->aim_factor >= 3.8f ? 3.5f : 2.25f);
      a->ai_timer = rng_range(base_lo, base_hi);
    }
  }
}

static void step_player_input(int idx, uint32_t keys, uint32_t prev_keys) {
  Archer *a = &g.archers[idx];
  if (!a->alive) return;

  bool two_p_local = ((g.mode == MODE_PVP && g.prog && !g.prog->pvp_cpu) ||
                      (g.mode == MODE_COOP && g.prog && !g.prog->coop_ai));

  bool up = false, down = false, left = false, right = false, fire_held = false, fire_rel = false, jump = false;
  if (two_p_local && a->player_idx == 0) {
    up = (keys & KB_P2_UP) != 0;
    down = (keys & KB_P2_DOWN) != 0;
    fire_held = (keys & KB_P2_FIRE) != 0;
    fire_rel = !(keys & KB_P2_FIRE) && (prev_keys & KB_P2_FIRE);
    jump = (keys & KB_P2_JUMP) && !(prev_keys & KB_P2_JUMP);
  } else {
    up = (keys & KB_UP) != 0;
    down = (keys & KB_DOWN) != 0;
    left = (keys & KB_LEFT) != 0;
    right = (keys & KB_RIGHT) != 0;
    fire_held = (keys & KB_OK) != 0;
    fire_rel = !(keys & KB_OK) && (prev_keys & KB_OK);
    uint32_t jb = two_p_local ? KB_ZERO : KB_JUMP;
    jump = (keys & jb) && !(prev_keys & jb);
  }

  /* Aiming: Up/Down tilts bow, Left/Right gives fine step / lean */
  float aim_spd = a->drawing ? 1.55f : 2.15f;
  if (up) a->aim_angle += aim_spd * DT;
  if (down) a->aim_angle -= aim_spd * DT;
  a->aim_angle = clampf(a->aim_angle, -0.75f, 1.32f);

  /* Horizontal gentle lean/nudge on tower */
  float move_x = (right ? 1.0f : 0.0f) - (left ? 1.0f : 0.0f);
  if (move_x != 0.0f) {
    world_apply_force(a->bodies[P_TORSO_B], move_x * 2.6f, 0.0f);
  }

  if (jump) archer_jump(a, move_x);

  /* Arrow slot switching (Solo/Co-op) */
  if (a->player_idx == 0 && g.prog && g.mode != MODE_PVP) {
    int max_slots = (int)up_value(UP_SLOTS, g.prog->up_slots);
    int want_slot = -1;
    if ((keys & KB_SLOT1) && !(prev_keys & KB_SLOT1)) want_slot = 0;
    if ((keys & KB_SLOT2) && !(prev_keys & KB_SLOT2) && max_slots >= 2) want_slot = 1;
    if ((keys & KB_SLOT3) && !(prev_keys & KB_SLOT3) && max_slots >= 3) want_slot = 2;
    if ((keys & KB_CYCLE) && !(prev_keys & KB_CYCLE) && max_slots > 1) {
      want_slot = (a->arrow_slot + 1) % max_slots;
    }
    if (want_slot >= 0) {
      a->arrow_slot = (uint8_t)want_slot;
      uint8_t aid = g.prog->equipped[want_slot];
      a->arrow_id = game_arrow_unlocked(g.prog, aid) ? aid : 0;
    }
  }

  /* Bow drawing, stamina drain, tiredness, burst firing */
  const ArrowSpec *sp = &ARROW_SPECS[a->arrow_id < ARROW_COUNT ? a->arrow_id : 0];
  if (a->tired) {
    a->drawing = false;
    a->pull = clampf(a->pull - DT * 3.0f, 0.0f, 1.0f);
    if (a->stamina >= a->max_stamina * 0.25f) a->tired = false;
  } else if (fire_held) {
    a->drawing = true;
    float p_rate = a->pull_speed * 0.24f;
    a->pull = clampf(a->pull + p_rate * DT, 0.0f, 1.0f);
    /* Drain stamina while drawing (scaled by Arrow.StaminaFactor) */
    float drain = (g.mode == MODE_PVP ? 3.0f : 2.0f) * sp->stam_factor * 7.5f * DT;
    a->stamina -= drain;
    if (a->stamina <= 0.0f) {
      a->stamina = 0.0f;
      a->tired = true;
      if (a->pull >= 0.35f) fire_archer_bow(idx, a->pull);
      a->drawing = false;
      a->pull = 0.0f;
    } else if (sp->burst && a->pull >= 0.55f) {
      /* Minigun burst mode! */
      a->burst_cd -= DT;
      if (a->burst_cd <= 0.0f) {
        fire_archer_bow(idx, 0.85f);
        a->burst_cd = 0.14f;
      }
    }
  } else if (fire_rel && a->drawing) {
    fire_archer_bow(idx, a->pull);   /* (a tap too: the weakest shot) */
    a->drawing = false;
    a->pull = 0.0f;
  } else {
    a->drawing = false;
    a->pull = clampf(a->pull - DT * 3.5f, 0.0f, 1.0f);
  }
}

/* ------------------------------------------------------------------ Main Simulation Tick */
void game_step(uint32_t keys, uint32_t prev_keys) {
  g.tick++;
  if (g.over) g.over_t += DT;

  /* Smooth camera zoom & screen shake */
  g.cam_ortho += (g.cam_target_ortho - g.cam_ortho) * 0.04f;
  if (g.shake_t > 0.0f) g.shake_t = clampf(g.shake_t - DT, 0.0f, 2.0f);

  /* Update moving platforms */
  for (int i = 0; i < MAX_PLATFORMS; i++) {
    PlatformEnt *pl = &g.plats[i];
    if (!pl->active || !pl->moving || pl->body < 0) continue;
    pl->phase += pl->move_spd * DT;
    float ny = pl->base_y + sinf(pl->phase) * pl->move_amp;
    float vy = (ny - pl->y) / DT;
    pl->y = ny;
    world_set_vel(pl->body, 0.0f, vy);
  }

  /* Update archers: input/AI, balance springs, status DoTs, fall check */
  for (int i = 0; i < MAX_ARCHERS; i++) {
    Archer *a = &g.archers[i];
    if (!a->active) continue;

    if (a->hit_flash > 0.0f) a->hit_flash -= DT;
    if (a->jump_cd > 0.0f) a->jump_cd -= DT;

    if (!a->alive) {
      a->dead_t += DT;
      if (!a->is_player && a->dead_t > 2.4f) destroy_archer(i);
      continue;
    }

    /* Controls / AI */
    if (!g.over && !g.round_over) {
      if (a->is_ai) step_archer_ai(i);
      else if (a->is_player) step_player_input(i, keys, prev_keys);
    }

    /* Stamina regen when not drawing (capped by tiredness stamina_cap!) */
    if (!a->drawing) {
      a->stamina = clampf(a->stamina + a->stam_regen * 16.0f * DT, 0.0f, a->stamina_cap);
    }

    /* Keep Boss 5 physical shield positioned in front of its torso */
    if (a->shield_body >= 0) {
      float tx, ty;
      world_pos(a->bodies[P_TORSO_T], &tx, &ty, NULL);
      world_set_transform(a->shield_body, tx + (float)a->facing * 0.52f * a->scale, ty - 0.06f * a->scale, 0.0f);
    }

    /* Status effects */
    if (a->poison_t > 0.0f) {
      a->poison_t -= DT;
      a->hp -= 4.0f * DT; /* Exact Poison.Damage = 4 */
      if ((g.tick & 7) == 0) {
        float px, py; world_pos(a->bodies[P_TORSO_T], &px, &py, NULL);
        add_particle(px + rng_range(-0.15f, 0.15f), py, 0, 0.8f, 0.35f, 0x37E4, 1, 0);
      }
      if (a->hp <= 0.0f) { kill_archer(i, 0, false); continue; }
    }
    if (a->fire_t > 0.0f) {
      a->fire_t -= DT;
      a->hp -= 6.0f * DT;
      if ((g.tick & 3) == 0) {
        float px, py; world_pos(a->bodies[P_TORSO_T], &px, &py, NULL);
        add_particle(px + rng_range(-0.14f, 0.14f), py, rng_range(-0.3f, 0.3f), 1.4f, 0.30f, 0xFD20, 2, 0);
      }
      if (a->hp <= 0.0f) { kill_archer(i, 0, false); continue; }
    }
    if (a->shock_t > 0.0f) {
      a->shock_t -= DT;
      if ((g.tick & 3) == 0) {
        float px, py; world_pos(a->bodies[P_TORSO_T], &px, &py, NULL);
        add_particle(px + rng_range(-0.2f, 0.2f), py + rng_range(-0.2f, 0.2f), 0, 0, 0.14f, 0x5FFF, 2, 0);
      }
    }
    if (a->balloon_t > 0.0f) {
      a->balloon_t -= DT;
      world_apply_force(a->bodies[P_TORSO_T], 0.0f, 18.0f * a->scale);
      world_apply_force(a->bodies[P_HEAD], 0.0f, 10.0f * a->scale);
    }

    /* Ragdoll upright Balance springs (disabled while electro-stunned!) */
    if (a->shock_t <= 0.0f) {
      balance_body(a->bodies[P_TORSO_B], 0.0f,  14.0f, 10.0f);
      balance_body(a->bodies[P_TORSO_T], 0.0f,  14.0f, 10.0f);
      balance_body(a->bodies[P_HEAD],    0.0f,  12.0f,  9.0f);
      balance_body(a->bodies[P_LEG_L1], a->pose[0], 13.0f, 10.0f);
      balance_body(a->bodies[P_LEG_L2], a->pose[1], 13.0f, 10.0f);
      balance_body(a->bodies[P_LEG_R1], a->pose[2], 13.0f, 10.0f);
      balance_body(a->bodies[P_LEG_R2], a->pose[3], 13.0f, 10.0f);

      /* Aim bow arm toward aim_angle */
      float w_ang = a->facing > 0 ? a->aim_angle : -a->aim_angle;
      balance_body(a->bodies[P_ARM_B1], w_ang, 16.0f, 12.0f);
      balance_body(a->bodies[P_ARM_B2], w_ang, 16.0f, 12.0f);
      float d_ang = w_ang + (float)a->facing * (0.35f + 0.75f * a->pull);
      balance_body(a->bodies[P_ARM_D1], d_ang, 12.0f, 10.0f);
      balance_body(a->bodies[P_ARM_D2], w_ang, 12.0f, 10.0f);

      /* Subtle upright lift & stance centering when grounded */
      if (archer_grounded(a)) {
        float px, py;
        world_pos(a->bodies[P_TORSO_B], &px, &py, NULL);
        if (!a->is_player && a->plat_idx >= 0 && g.plats[a->plat_idx].active) {
          float dx = g.plats[a->plat_idx].x - px;
          if (fabsf(dx) < 0.7f) world_apply_force(a->bodies[P_TORSO_B], dx * 1.6f, 0.0f);
        }
      }
    }

    /* Fall death check (Stickman.CheckForYDeath) */
    float py;
    world_pos(a->bodies[P_TORSO_B], NULL, &py, NULL);
    if (py < -5.5f) {
      kill_archer(i, -1, false);
    }
  }

  /* Update flying & stuck arrows (Fletching aerodynamic alignment + special behaviors) */
  for (int i = 0; i < MAX_ARROWS; i++) {
    ArrowEnt *ar = &g.arrows[i];
    if (!ar->active) continue;
    ar->age += DT;
    ar->life -= DT;
    if (ar->life <= 0.0f) {
      const ArrowSpec *sp = &ARROW_SPECS[ar->arrow_id < ARROW_COUNT ? ar->arrow_id : 0];
      if (sp->special == SP_TNT && !ar->exploded) {
        float ax, ay;
        world_pos(ar->body, &ax, &ay, NULL);
        ar->exploded = true;
        explode_at(ax, ay, 2.2f, ar->damage * 3.2f, 6.2f, ar->owner_idx, 0xF800);
      }
      destroy_arrow(i);
      continue;
    }

    float ax, ay, aa, vx, vy, aw;
    world_pos(ar->body, &ax, &ay, &aa);
    world_vel(ar->body, &vx, &vy, &aw);
    if (ay < -7.5f || fabsf(ax) > 13.0f) {
      destroy_arrow(i);
      continue;
    }

    const ArrowSpec *sp = &ARROW_SPECS[ar->arrow_id < ARROW_COUNT ? ar->arrow_id : 0];
    if (!ar->stuck) {
      /* Fletching aerodynamic alignment (unconditionally stable angular velocity blend) */
      if (!ar->is_saw && !ar->is_bomb) {
        float spd2 = vx * vx + vy * vy;
        if (spd2 > 0.5f) {
          float target = atan2f(vy, vx);
          float err = wrap_angle(target - aa);
          float want_w = clampf(err * 16.0f, -15.0f, 15.0f);
          world_set_angvel(ar->body, aw + (want_w - aw) * 0.45f);
        }
      }

      /* Mid-flight special arrow behaviors */
      if (sp->special == SP_SHOT && ar->sub_count == 0 && ar->age >= 0.22f) {
        ar->sub_count = 1;
        float ang = atan2f(vy, vx), spd = sqrtf(vx * vx + vy * vy);
        spawn_arrow_raw(ar->owner_idx, ar->arrow_id, ax, ay, cosf(ang + 0.14f) * spd, sinf(ang + 0.14f) * spd, ar->damage, false, false, false, 1);
        spawn_arrow_raw(ar->owner_idx, ar->arrow_id, ax, ay, cosf(ang - 0.14f) * spd, sinf(ang - 0.14f) * spd, ar->damage, false, false, false, 1);
      } else if (sp->special == SP_SIXPATHS && ar->sub_count == 0 && ar->age >= 0.20f) {
        ar->sub_count = 1;
        float ang = atan2f(vy, vx), spd = sqrtf(vx * vx + vy * vy);
        for (int k = -2; k <= 2; k++) {
          if (k == 0) continue;
          float a2 = ang + (float)k * 0.11f;
          spawn_arrow_raw(ar->owner_idx, ar->arrow_id, ax, ay, cosf(a2) * spd, sinf(a2) * spd, ar->damage * 0.55f, false, false, false, 1);
        }
      } else if (sp->special == SP_ROCKET) {
        world_apply_force(ar->body, cosf(aa) * 2.8f, sinf(aa) * 2.8f + 0.6f);
        if ((g.tick & 1) == 0) add_particle(ax - cosf(aa) * 0.2f, ay - sinf(aa) * 0.2f, -vx * 0.15f, -vy * 0.15f, 0.24f, 0xFD20, 2, 0);
      } else if (sp->special == SP_FIREWORK) {
        float perp = sinf(ar->age * 22.0f) * 2.5f;
        world_apply_force(ar->body, cosf(aa) * 2.0f - sinf(aa) * perp, sinf(aa) * 2.0f + cosf(aa) * perp);
        if ((g.tick & 1) == 0) add_particle(ax, ay, 0, 0, 0.25f, (g.tick & 4) ? 0xF81F : 0xFFE0, 1, 0);
      } else if (sp->special == SP_CORSAIR && !ar->is_bomb) {
        ar->special_t += DT;
        if (ar->special_t >= 0.32f && ar->sub_count < 3) {
          ar->special_t = 0.0f;
          ar->sub_count++;
          spawn_arrow_raw(ar->owner_idx, ar->arrow_id, ax, ay - 0.15f, vx * 0.35f, -1.5f, ar->damage * 0.9f, false, true, false, 1);
        }
      } else if (sp->special == SP_CRACKER) {
        ar->special_t += DT;
        if (ar->special_t >= 0.22f && ar->sub_count < 4) {
          ar->special_t = 0.0f;
          ar->sub_count++;
          explode_at(ax, ay, 0.9f, ar->damage * 0.45f, 1.8f, ar->owner_idx, 0xF800);
        }
      } else if (ar->on_fire || sp->special == SP_SPARKLER || sp->special == SP_FIRE) {
        if ((g.tick & 3) == 0) add_particle(ax, ay, rng_range(-0.6f, 0.6f), rng_range(0.2f, 1.0f), 0.22f, 0xFD20, 1, 0);
      } else if (sp->special == SP_MAGNET) {
        /* Gently curves toward nearest enemy head/armor */
        for (int k = 0; k < MAX_ARCHERS; k++) {
          Archer *t = &g.archers[k];
          if (!t->active || !t->alive || t->team == ar->owner_team) continue;
          float tx, ty; world_pos(t->bodies[P_HEAD], &tx, &ty, NULL);
          float dx = tx - ax, dy = ty - ay;
          float d = sqrtf(dx * dx + dy * dy);
          if (d < 3.0f && d > 0.2f) {
            world_apply_force(ar->body, (dx / d) * 2.2f, (dy / d) * 2.2f);
            break;
          }
        }
      }
    } else {
      /* Stuck special effects: Chainsaw continuous sawing, TNT blinking sparks */
      if (sp->special == SP_CHAINSAW && ar->stuck_archer >= 0 && g.archers[ar->stuck_archer].alive) {
        ar->special_t += DT;
        if (ar->special_t >= 0.18f) {
          ar->special_t = 0.0f;
          damage_archer(ar->stuck_archer, ar->stuck_part, 5.5f, cosf(aa) * 0.8f, 0.4f, ar->owner_idx, SP_NONE, false);
          burst_sparks(ax, ay, 0xFFE0, 3, 2.0f);
        }
      } else if (sp->special == SP_TNT && (g.tick & 3) == 0) {
        add_particle(ax, ay, rng_range(-0.5f, 0.5f), 1.0f, 0.2f, 0xFD20, 1, 0);
      }
    }
  }

  /* Step Box2D physics */
  n_cevents = 0;
  world_step(DT);

  /* Process deferred contacts */
  for (int i = 0; i < n_cevents; i++) {
    CEvent *e = &cevents[i];
    if (TAG_KIND(e->tag_a) == TAG_ARROW_KIND) {
      handle_arrow_hit(ARROW_IDX(e->tag_a), e->tag_b, e->body_b, e->speed, e->wx, e->wy);
    } else if (TAG_KIND(e->tag_b) == TAG_ARROW_KIND) {
      handle_arrow_hit(ARROW_IDX(e->tag_b), e->tag_a, e->body_a, e->speed, e->wx, e->wy);
    }
  }

  /* Update apples */
  for (int i = 0; i < MAX_APPLES; i++) {
    AppleEnt *ap = &g.apples[i];
    if (!ap->active) continue;
    ap->life -= DT;
    ap->phase += DT * 6.0f;
    float y;
    world_pos(ap->body, NULL, &y, NULL);
    if (ap->life <= 0.0f || y < -6.5f) {
      world_destroy_body(ap->body);
      ap->body = -1;
      ap->active = false;
    }
  }

  /* Update knocked-off helmets */
  for (int i = 0; i < MAX_HELMETS; i++) {
    HelmetEnt *he = &g.helmets[i];
    if (!he->active) continue;
    he->life -= DT;
    if (he->life <= 0.0f) {
      world_destroy_body(he->body);
      he->body = -1;
      he->active = false;
    }
  }

  /* Update particles, popups, beams */
  for (int i = 0; i < MAX_PARTICLES; i++) {
    Particle *p = &g.parts[i];
    if (p->life <= 0.0f) continue;
    p->life -= DT;
    if (p->kind != 1) {
      p->vy -= 6.5f * DT;
      p->x += p->vx * DT;
      p->y += p->vy * DT;
    }
  }
  for (int i = 0; i < MAX_POPUPS; i++) {
    if (g.popups[i].life > 0.0f) {
      g.popups[i].life -= DT;
      g.popups[i].y += g.popups[i].vy * DT;
    }
  }
  for (int i = 0; i < MAX_BEAMS; i++) {
    if (g.beams[i].life > 0.0f) g.beams[i].life -= DT;
  }

  /* Spawners (Solo / Co-op / PvP) */
  if (!g.over) {
    if (g.mode == MODE_SOLO || g.mode == MODE_COOP) {
      g.spawn_timer -= DT;
      if (g.spawn_timer <= 0.0f) {
        spawn_wave_bot();
        g.spawn_timer = 1.0f;
      }
      g.apple_timer -= DT;
      if (g.apple_timer <= 0.0f) {
        spawn_apple();
        g.apple_timer = rng_range(3.5f, 8.5f);
      }
    } else if (g.mode == MODE_PVP) {
      if (g.round_over) {
        g.round_timer -= DT;
        if (g.round_timer <= 0.0f) {
          g.pvp_round++;
          g.pvp_arena = (uint8_t)((g.pvp_arena + 1) % 5);
          setup_pvp_round();
        }
      } else {
        g.apple_timer -= DT;
        if (g.apple_timer <= 0.0f) {
          spawn_apple();
          g.apple_timer = rng_range(4.0f, 9.0f);
        }
      }
    }
  }
}
