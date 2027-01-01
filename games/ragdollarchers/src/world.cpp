/* Box2D 2.3.1 physics backend for Ragdoll Archers. */
#include <new>
#include <math.h>
#include <stdlib.h>
#include <Box2D/Dynamics/b2World.h>
#include <Box2D/Dynamics/b2Body.h>
#include <Box2D/Dynamics/b2Fixture.h>
#include <Box2D/Dynamics/b2WorldCallbacks.h>
#include <Box2D/Dynamics/Contacts/b2Contact.h>
#include <Box2D/Dynamics/Joints/b2RevoluteJoint.h>
#include <Box2D/Dynamics/Joints/b2WeldJoint.h>
#include <Box2D/Dynamics/Joints/b2DistanceJoint.h>
#include <Box2D/Collision/Shapes/b2CircleShape.h>
#include <Box2D/Collision/Shapes/b2PolygonShape.h>
#include "world.h"

void operator delete(void *p) noexcept { free(p); }
void operator delete(void *p, unsigned int) noexcept { free(p); }
void operator delete(void *p, unsigned long) noexcept { free(p); }
#ifndef HOST
extern "C" void __cxa_pure_virtual(void) {
  for (;;) {}
}
#endif

static union { char mem[sizeof(b2World)]; double align; } world_mem;
static b2World *world;
static b2Body *bodies[W_BODIES];
static int body_tag[W_BODIES];
static b2Joint *joints[W_JOINTS];

class Listener : public b2ContactListener {
 public:
  void BeginContact(b2Contact *c) {
    b2Body *a = c->GetFixtureA()->GetBody();
    b2Body *b = c->GetFixtureB()->GetBody();
    int ia = (int)(intptr_t)a->GetUserData() - 1;
    int ib = (int)(intptr_t)b->GetUserData() - 1;
    if (ia < 0 || ib < 0 || ia >= W_BODIES || ib >= W_BODIES) return;
    b2WorldManifold m;
    c->GetWorldManifold(&m);
    b2Vec2 p = c->GetManifold()->pointCount ? m.points[0] : 0.5f * (a->GetWorldCenter() + b->GetWorldCenter());
    b2Vec2 dv = b->GetLinearVelocityFromWorldPoint(p) - a->GetLinearVelocityFromWorldPoint(p);
    float speed = dv.Length();
    game_contact(body_tag[ia], body_tag[ib], ia, ib, speed, p.x, p.y);
  }
  void PreSolve(b2Contact *c, const b2Manifold *old) {
    (void)old;
    int ia = (int)(intptr_t)c->GetFixtureA()->GetBody()->GetUserData() - 1;
    int ib = (int)(intptr_t)c->GetFixtureB()->GetBody()->GetUserData() - 1;
    if (ia >= 0 && ib >= 0 && ia < W_BODIES && ib < W_BODIES) {
      if (!game_contact_enabled(body_tag[ia], body_tag[ib], ia, ib)) c->SetEnabled(false);
    }
  }
};

static union { char mem[sizeof(Listener)]; void *align; } listener_mem;
static Listener *listener;

static uint16_t mask_for(int cat) {
  const uint16_t G = 1u << WC_GROUND;
  const uint16_t R = 1u << WC_RAGDOLL;
  const uint16_t A = 1u << WC_ARROW;
  const uint16_t P = 1u << WC_APPLE;
  const uint16_t H = 1u << WC_HELMET;
  const uint16_t B = 1u << WC_PROP;
  switch (cat) {
    case WC_GROUND:  return (uint16_t)(R | A | P | H | B);
    case WC_RAGDOLL: return (uint16_t)(G | A | B); /* (not each other: too many contacts) */
    case WC_ARROW:   return (uint16_t)(G | R | A | P | B);
    case WC_APPLE:   return (uint16_t)(G | A | B);
    case WC_HELMET:  return (uint16_t)(G | B);
    case WC_PROP:    return (uint16_t)(G | R | A | P | H | B);
    default: return 0xFFFF;
  }
}

extern "C" bool world_begin(void) {
  world_end();
  world = new (world_mem.mem) b2World(b2Vec2(0.0f, -9.81f));
  world->SetAllowSleeping(true);
  world->SetWarmStarting(true);
  world->SetContinuousPhysics(true);
  if (!listener) listener = new (listener_mem.mem) Listener;
  world->SetContactListener(listener);
  return true;
}

extern "C" void world_end(void) {
  if (world) world->~b2World();
  world = 0;
  for (int i = 0; i < W_BODIES; i++) { bodies[i] = 0; body_tag[i] = 0; }
  for (int i = 0; i < W_JOINTS; i++) joints[i] = 0;
}

extern "C" void world_step(float dt) {
  if (world) world->Step(dt, 5, 3); /* Exact Unity Physics2DSettings: 5 vel, 3 pos */
}

extern "C" int world_body(int type, float x, float y, float angle, int tag,
                          bool bullet, bool fixed_rot, float gravity_scale,
                          float lin_damp, float ang_damp) {
  if (!world) return -1;
  int i = 0;
  while (i < W_BODIES && bodies[i]) i++;
  if (i == W_BODIES) return -1;
  b2BodyDef bd;
  bd.type = type == WB_STATIC ? b2_staticBody : type == WB_KINEMATIC ? b2_kinematicBody : b2_dynamicBody;
  bd.position.Set(x, y);
  bd.angle = angle;
  bd.bullet = bullet;
  bd.fixedRotation = fixed_rot;
  bd.gravityScale = gravity_scale;
  bd.linearDamping = lin_damp;
  bd.angularDamping = ang_damp;
  bd.userData = (void *)(intptr_t)(i + 1);
  b2Body *b = world->CreateBody(&bd);
  if (!b) return -1;
  bodies[i] = b;
  body_tag[i] = tag;
  return i;
}

extern "C" void world_destroy_body(int id) {
  if (!world || id < 0 || id >= W_BODIES || !bodies[id]) return;
  /* Clear any tracked joints referencing this body before DestroyBody removes them */
  b2Body *b = bodies[id];
  for (int j = 0; j < W_JOINTS; j++) {
    if (joints[j] && (joints[j]->GetBodyA() == b || joints[j]->GetBodyB() == b)) {
      joints[j] = 0;
    }
  }
  world->DestroyBody(b);
  bodies[id] = 0;
  body_tag[id] = 0;
}

extern "C" void world_add_box(int id, float hx, float hy, float cx, float cy,
                              float density, float friction, float restitution,
                              int cat, int16_t group, bool sensor) {
  if (id < 0 || id >= W_BODIES || !bodies[id]) return;
  b2PolygonShape sh;
  sh.SetAsBox(hx, hy, b2Vec2(cx, cy), 0.0f);
  b2FixtureDef fd;
  fd.shape = &sh;
  fd.density = density;
  fd.friction = friction;
  fd.restitution = restitution;
  fd.isSensor = sensor;
  fd.filter.categoryBits = (uint16_t)(1u << cat);
  fd.filter.maskBits = mask_for(cat);
  fd.filter.groupIndex = group;
  bodies[id]->CreateFixture(&fd);
}

extern "C" void world_add_circle(int id, float r, float cx, float cy,
                                 float density, float friction, float restitution,
                                 int cat, int16_t group, bool sensor) {
  if (id < 0 || id >= W_BODIES || !bodies[id]) return;
  b2CircleShape sh;
  sh.m_radius = r;
  sh.m_p.Set(cx, cy);
  b2FixtureDef fd;
  fd.shape = &sh;
  fd.density = density;
  fd.friction = friction;
  fd.restitution = restitution;
  fd.isSensor = sensor;
  fd.filter.categoryBits = (uint16_t)(1u << cat);
  fd.filter.maskBits = mask_for(cat);
  fd.filter.groupIndex = group;
  bodies[id]->CreateFixture(&fd);
}

extern "C" void world_no_collide(int id) {
  if (id < 0 || id >= W_BODIES || !bodies[id]) return;
  for (b2Fixture *f = bodies[id]->GetFixtureList(); f; f = f->GetNext()) {
    b2Filter flt = f->GetFilterData();
    flt.maskBits = 0;
    f->SetFilterData(flt);
  }
}

extern "C" void world_set_mass(int id, float mass) {
  if (id < 0 || id >= W_BODIES || !bodies[id]) return;
  b2MassData md;
  bodies[id]->GetMassData(&md);
  if (md.mass > 1e-6f) {
    float ratio = mass / md.mass;
    md.mass = mass;
    md.I *= ratio;
    bodies[id]->SetMassData(&md);
  }
}

static int alloc_joint(b2Joint *j) {
  if (!j) return -1;
  for (int i = 0; i < W_JOINTS; i++) {
    if (!joints[i]) { joints[i] = j; return i; }
  }
  world->DestroyJoint(j);
  return -1;
}

extern "C" int world_revolute(int a, int b, float ax, float ay, float bx, float by,
                              bool use_limit, float lo_rad, float hi_rad,
                              bool use_motor, float motor_speed, float max_torque) {
  if (!world || a < 0 || b < 0 || a >= W_BODIES || b >= W_BODIES || !bodies[a] || !bodies[b]) return -1;
  b2RevoluteJointDef jd;
  jd.bodyA = bodies[a];
  jd.bodyB = bodies[b];
  jd.localAnchorA.Set(ax, ay);
  jd.localAnchorB.Set(bx, by);
  jd.referenceAngle = bodies[b]->GetAngle() - bodies[a]->GetAngle(); /* limits hold the pose bodies are made in */
  jd.collideConnected = false;
  jd.enableLimit = use_limit;
  jd.lowerAngle = lo_rad;
  jd.upperAngle = hi_rad;
  jd.enableMotor = use_motor;
  jd.motorSpeed = motor_speed;
  jd.maxMotorTorque = max_torque;
  return alloc_joint(world->CreateJoint(&jd));
}

extern "C" int world_weld(int a, int b, float wx, float wy) {
  if (!world || a < 0 || b < 0 || a >= W_BODIES || b >= W_BODIES || !bodies[a] || !bodies[b]) return -1;
  b2WeldJointDef jd;
  jd.Initialize(bodies[a], bodies[b], b2Vec2(wx, wy));
  jd.collideConnected = false;
  jd.frequencyHz = 12.0f;
  jd.dampingRatio = 0.8f;
  return alloc_joint(world->CreateJoint(&jd));
}

extern "C" int world_distance(int a, int b, float ax, float ay, float bx, float by, float len, float freq, float damp) {
  if (!world || a < 0 || b < 0 || a >= W_BODIES || b >= W_BODIES || !bodies[a] || !bodies[b]) return -1;
  b2DistanceJointDef jd;
  jd.bodyA = bodies[a];
  jd.bodyB = bodies[b];
  jd.localAnchorA.Set(ax, ay);
  jd.localAnchorB.Set(bx, by);
  jd.length = len;
  jd.frequencyHz = freq;
  jd.dampingRatio = damp;
  jd.collideConnected = false;
  return alloc_joint(world->CreateJoint(&jd));
}

extern "C" void world_destroy_joint(int jid) {
  if (!world || jid < 0 || jid >= W_JOINTS || !joints[jid]) return;
  world->DestroyJoint(joints[jid]);
  joints[jid] = 0;
}

extern "C" void world_revolute_limit(int jid, bool enable) {
  if (!world || jid < 0 || jid >= W_JOINTS || !joints[jid]) return;
  if (joints[jid]->GetType() == e_revoluteJoint) {
    ((b2RevoluteJoint *)joints[jid])->EnableLimit(enable);
  }
}

extern "C" void world_pos(int id, float *x, float *y, float *angle) {
  if (id < 0 || id >= W_BODIES || !bodies[id]) {
    if (x) *x = 0;
    if (y) *y = 0;
    if (angle) *angle = 0;
    return;
  }
  const b2Transform &t = bodies[id]->GetTransform();
  if (x) *x = t.p.x;
  if (y) *y = t.p.y;
  if (angle) *angle = t.q.GetAngle();
}

extern "C" void world_vel(int id, float *vx, float *vy, float *w) {
  if (id < 0 || id >= W_BODIES || !bodies[id]) {
    if (vx) *vx = 0;
    if (vy) *vy = 0;
    if (w) *w = 0;
    return;
  }
  b2Vec2 v = bodies[id]->GetLinearVelocity();
  if (vx) *vx = v.x;
  if (vy) *vy = v.y;
  if (w) *w = bodies[id]->GetAngularVelocity();
}

extern "C" void world_set_vel(int id, float vx, float vy) {
  if (id >= 0 && id < W_BODIES && bodies[id]) bodies[id]->SetLinearVelocity(b2Vec2(vx, vy));
}
extern "C" void world_set_angvel(int id, float w) {
  if (id >= 0 && id < W_BODIES && bodies[id]) bodies[id]->SetAngularVelocity(w);
}
extern "C" void world_set_transform(int id, float x, float y, float angle) {
  if (id >= 0 && id < W_BODIES && bodies[id]) bodies[id]->SetTransform(b2Vec2(x, y), angle);
}
extern "C" void world_set_gravity(int id, float g) {
  if (id >= 0 && id < W_BODIES && bodies[id]) bodies[id]->SetGravityScale(g);
}
extern "C" void world_apply_force(int id, float fx, float fy) {
  if (id >= 0 && id < W_BODIES && bodies[id]) bodies[id]->ApplyForceToCenter(b2Vec2(fx, fy), true);
}
extern "C" void world_apply_impulse(int id, float ix, float iy) {
  if (id >= 0 && id < W_BODIES && bodies[id]) bodies[id]->ApplyLinearImpulse(b2Vec2(ix, iy), bodies[id]->GetWorldCenter(), true);
}
extern "C" void world_apply_torque(int id, float t) {
  if (id >= 0 && id < W_BODIES && bodies[id]) bodies[id]->ApplyTorque(t, true);
}
extern "C" void world_set_tag(int id, int tag) {
  if (id >= 0 && id < W_BODIES) body_tag[id] = tag;
}
extern "C" int world_get_tag(int id) {
  return (id >= 0 && id < W_BODIES) ? body_tag[id] : 0;
}
extern "C" bool world_alive(int id) {
  return id >= 0 && id < W_BODIES && bodies[id] != 0;
}

class RayCB : public b2RayCastCallback {
 public:
  uint16_t mask;
  int ignore_group;
  RayHit best;
  RayCB(uint16_t m, int ig) : mask(m), ignore_group(ig) {
    best.hit = false;
    best.body = -1;
    best.tag = 0;
    best.x = best.y = best.nx = best.ny = 0;
    best.frac = 1.0f;
  }
  float32 ReportFixture(b2Fixture *f, const b2Vec2 &p, const b2Vec2 &n, float32 frac) {
    const b2Filter &flt = f->GetFilterData();
    if (!(flt.categoryBits & mask)) return -1.0f;
    if (ignore_group != 0 && flt.groupIndex == ignore_group) return -1.0f;
    int bi = (int)(intptr_t)f->GetBody()->GetUserData() - 1;
    best.hit = true;
    best.body = bi;
    best.tag = (bi >= 0 && bi < W_BODIES) ? body_tag[bi] : 0;
    best.x = p.x;
    best.y = p.y;
    best.nx = n.x;
    best.ny = n.y;
    best.frac = frac;
    return frac;
  }
};

extern "C" RayHit world_raycast(float x0, float y0, float x1, float y1, uint16_t cat_mask, int ignore_group) {
  RayCB cb(cat_mask, ignore_group);
  if (world && (fabsf(x1 - x0) + fabsf(y1 - y0) > 1e-4f)) {
    world->RayCast(&cb, b2Vec2(x0, y0), b2Vec2(x1, y1));
  }
  return cb.best;
}
