/* Exact arrow and upgrade specifications extracted from Ragdoll Archers. */
#ifndef RA_ARROWS_H
#define RA_ARROWS_H
#include <stdint.h>

#define ARROW_COUNT 33

enum {
  SP_NONE = 0,
  SP_POISON,
  SP_ELECTRO,
  SP_FIRE,
  SP_BALLOON,
  SP_SHOT,       /* splits into 3 */
  SP_MINIGUN,    /* burst rapid fire */
  SP_SHURIKEN,   /* releases spinning shuriken */
  SP_HOOK,       /* grapples & pulls target */
  SP_CHAIN,      /* heavy chain ball */
  SP_AXE,        /* 2x heavy cleave */
  SP_TELESCOP,   /* extends shaft on hit */
  SP_CHAINSAW,   /* continuous saw damage + push */
  SP_MAGNET,     /* attracts metal/arrows, homes slightly */
  SP_TNT,        /* fuse + big explosion */
  SP_SIXPATHS,   /* splits into 6 */
  SP_SAI,        /* high speed armor pierce */
  SP_TRAP,       /* snaps bear trap on target */
  SP_VAMPIRE,    /* heals shooter on hit */
  SP_ROCKET,     /* continuous thrust + explosion */
  SP_SPARKLER,   /* burning sparks + fire */
  SP_CRACKER,    /* scatters firecrackers */
  SP_CORSAIR,    /* drops bombs in flight */
  SP_FIREWORK,   /* spirals + bursts */
  SP_SLIDING,    /* fast sliding blade */
  SP_SWORD,      /* heavy sword cleave */
  SP_BALLS,      /* double heavy cannonballs */
  SP_COLT,       /* fires 1 fast bullet */
  SP_SHOTGUN,    /* fires 4 spread bullets */
  SP_LEWIS,      /* fires 6 rapid bullets */
  SP_CIRCULAR,   /* spinning circular saw */
  SP_LASER,      /* instant laser beam */
  SP_ARROWRAIN,  /* rains 6 arrows from sky */
};

typedef struct {
  uint8_t id;
  uint16_t threshold;
  float dmg_factor;
  float stam_factor;
  float mass;
  float grav_scale;
  uint8_t burst;
  uint8_t special;
  uint8_t pic;
  const char *name;
  const char *desc;
} ArrowSpec;

enum {
  UP_HEALTH = 0,
  UP_STAMINA,
  UP_STAM_REF,
  UP_DAMAGE,
  UP_PULL,
  UP_ARMOR,
  UP_LIVES,
  UP_SLOTS,
  UP_COUNT
};

extern const ArrowSpec ARROW_SPECS[ARROW_COUNT];

int up_max_level(int stat);
float up_value(int stat, int level);
int up_price(int stat, int next_level);
const char *up_name(int stat);
#endif
