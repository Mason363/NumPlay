/* Box2D 2.3.1 physics wrapper for Ragdoll Archers (Unity Physics2D meters, Y-up). */
#ifndef RA_WORLD_H
#define RA_WORLD_H
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define W_BODIES 160
#define W_JOINTS 140

enum { WB_STATIC = 0, WB_KINEMATIC, WB_DYNAMIC };

enum {
  WC_GROUND = 0,
  WC_RAGDOLL,
  WC_ARROW,
  WC_APPLE,
  WC_HELMET,
  WC_PROP,
};

extern long b2_heap_limit;

bool world_begin(void);
void world_end(void);
void world_step(float dt);

int world_body(int type, float x, float y, float angle, int tag,
               bool bullet, bool fixed_rot, float gravity_scale,
               float lin_damp, float ang_damp);
void world_destroy_body(int id);
void world_add_box(int id, float hx, float hy, float cx, float cy,
                   float density, float friction, float restitution,
                   int cat, int16_t group, bool sensor);
void world_add_circle(int id, float r, float cx, float cy,
                      float density, float friction, float restitution,
                      int cat, int16_t group, bool sensor);
void world_no_collide(int id);
void world_set_mass(int id, float mass);

int world_revolute(int a, int b, float ax, float ay, float bx, float by,
                   bool use_limit, float lo_rad, float hi_rad,
                   bool use_motor, float motor_speed, float max_torque);
int world_weld(int a, int b, float wx, float wy);
int world_distance(int a, int b, float ax, float ay, float bx, float by, float len, float freq, float damp);
void world_destroy_joint(int jid);
void world_revolute_limit(int jid, bool enable);

void world_pos(int id, float *x, float *y, float *angle);
void world_vel(int id, float *vx, float *vy, float *w);
void world_set_vel(int id, float vx, float vy);
void world_set_angvel(int id, float w);
void world_set_transform(int id, float x, float y, float angle);
void world_set_gravity(int id, float g);
void world_apply_force(int id, float fx, float fy);
void world_apply_impulse(int id, float ix, float iy);
void world_apply_torque(int id, float t);
void world_set_tag(int id, int tag);
int world_get_tag(int id);
bool world_alive(int id);

typedef struct {
  bool hit;
  int body;
  int tag;
  float x, y;
  float nx, ny;
  float frac;
} RayHit;

RayHit world_raycast(float x0, float y0, float x1, float y1, uint16_t cat_mask, int ignore_group);

/* Callbacks implemented in game.c */
void game_contact(int tag_a, int tag_b, int body_a, int body_b, float speed, float wx, float wy);
bool game_contact_enabled(int tag_a, int tag_b, int body_a, int body_b);

#ifdef __cplusplus
}
#endif
#endif
