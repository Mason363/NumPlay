/* Subway Surfers' route (route.c, made by tools/route.py from the game's own package): its chunks of track, the
 * sections they make and the scheduler that picks them, in the game's units (0.13 m; positions in quarters). */
#ifndef SS_ROUTE_H
#define SS_ROUTE_H
#include <stdint.h>

/* a chunk's object: what it is (op, with a and b), where (x, y, z, from its parent) and where the next object
 * after everything under it is */
enum {
  R_GROUP,     /* only a place */
  R_RANDOM,    /* one of what is under it, with a chance of a/255 (else none) */
  R_MIRROR,    /* left and right swapped, with a chance of a/255 (b: as its parent is) */
  R_LANE,      /* on one of the tracks a allows (bits: left, middle, right) */
  R_TRAIN,     /* a train standing there, a cars */
  R_MOVING,    /* a train coming, a wagons, at b/10 of the runner's speed; the runner meets it there */
  R_RAMP,      /* a ramp up to the roofs */
  R_BLOCK,     /* a barrier: a 0 to jump, 1 to roll under, 2 either */
  R_PLATFORM,  /* a station's platforms, on both side tracks, a stretch long */
  R_LINE,      /* a coins over 5 b units */
  R_CURVE,     /* coins over a jump, the jump's place a/10 of the way along them */
  R_COIN,      /* one coin */
  R_PICKUP,    /* a place for a pick-up: a 1 easy, 2 medium, 3 special, 4 the pogo stick's */
};
typedef struct {
  uint8_t op, a, b;
  int16_t x, y, z;
  uint16_t next;
} RNode;
/* a chunk: its objects, its length in stretches (180 units), and what it wants beside the tracks, 2 bits a stretch
 * (RK_*) */
enum { RK_NONE, RK_PILLARS, RK_STATION, RK_TUBE };
typedef struct {
  uint16_t node, end;
  uint8_t segs;
  uint32_t city;
} RChunk;
typedef struct {
  uint8_t first, n;      /* one of these chunks (route_alts) */
} RSlot;
typedef struct {
  uint8_t slot, n;       /* its slots, one after the other */
  uint8_t tube;          /* may be in a tunnel */
} RSection;
typedef struct {
  uint8_t section;
  uint16_t weight, zmin, zmax;   /* from zmin to zmax units into the run (zmax 0: on and on) */
} REntry;
extern const RNode route_nodes[];
extern const RChunk route_chunks[];
extern const RSlot route_slots[];
extern const uint8_t route_alts[];
extern const RSection route_sections[];
extern const REntry route_entries[];
extern const uint8_t route_special[4];   /* the intro, after a headstart, after a jetpack, when nothing else fits */
extern const float route_repeat;         /* a section comes again only this far (units) after itself */
extern const int route_nentries;
#endif
