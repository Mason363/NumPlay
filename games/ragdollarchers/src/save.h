/* Persistent progress: skulls, best kills, upgrades, equipped arrows, settings. */
#ifndef RA_SAVE_H
#define RA_SAVE_H
#include <stdbool.h>
#include <stdint.h>

#define RA_MAGIC     0x43524152u /* 'RARC' */
#define RA_VERSION   2u /* 1: same layout, blood 0..3 = red, green, blue, none */
#define RA_SAVE_NAME "ragdollarchers.sav"
#define RA_COPY_NAME "ragdollarchers_saves.py"
#define SAVE_SCRATCH 512

/* The Settings panel's blood dots */
enum {
  BLOOD_RED = 0,
  BLOOD_ORANGE,
  BLOOD_GREEN,
  BLOOD_BLUE,
  BLOOD_GRAY,
  BLOOD_COUNT
};

/* Settings toggles, stored inverted in Progress.off (0 = on, as the original starts) */
enum {
  SET_SHAKING = 1u << 0,
  SET_CRUELTY = 1u << 1,
  SET_BLOOD   = 1u << 2,
  SET_SQUARE  = 1u << 3,
};

typedef struct {
  uint32_t skulls;
  uint16_t high_score;
  uint16_t total_kills;
  uint8_t up_health;   /* 0..8 */
  uint8_t up_stamina;  /* 0..8 */
  uint8_t up_stam_ref; /* 0..8 */
  uint8_t up_damage;   /* 0..8 */
  uint8_t up_pull;     /* 0..8 */
  uint8_t up_armor;    /* 0..6 */
  uint8_t up_lives;    /* 0..2 */
  uint8_t up_slots;    /* 0..2 */
  uint8_t equipped[3]; /* arrow IDs 0..32 */
  uint8_t blood_color; /* BLOOD_* */
  uint8_t pvp_mode;    /* 0..4 */
  uint8_t pvp_cpu;     /* 0=2P, 1=vs CPU */
  uint8_t coop_ai;     /* 0=2P, 1=AI ally */
  uint8_t guide_seen;  /* 0..1 */
  uint8_t pvp_wins1;
  uint8_t pvp_wins2;
  uint8_t off;         /* SET_* bits turned off */
  uint8_t two_coop;    /* 2 PLAYERS tab: 0 versus, 1 co-op */
} Progress;

typedef struct {
  uint32_t magic;
  uint16_t version;
  uint16_t size;
  Progress p;
  uint32_t sum;
} SaveFile;

void save_scratch(void *mem);
void save_fresh(Progress *p);
uint32_t save_sum(const void *data, uint32_t n);
bool save_ok(const SaveFile *f);
bool save_load(Progress *p);
bool save_write(const Progress *p);
static inline bool setting_on(const Progress *p, unsigned bit) { return !(p->off & bit); }
#endif
