/* Exact arrow and upgrade tables from PlayerStats.Web and Arrow.*.prefab. */
#include "arrows.h"
#include "data.h"

const ArrowSpec ARROW_SPECS[ARROW_COUNT] = {
  { 0,   0, 1.00f, 1.00f, 0.50f, 0.50f, 0, SP_NONE,      PIC_ARR_0,  "Default",    "Balanced standard arrow" },
  { 1,  10, 0.80f, 1.00f, 0.50f, 0.50f, 0, SP_POISON,    PIC_ARR_1,   "Poison",     "Drains health over time" },
  { 2,  20, 0.80f, 1.20f, 0.70f, 0.50f, 0, SP_ELECTRO,   PIC_ARR_2,  "Electro",    "Shocks and stuns target" },
  { 3,  30, 0.80f, 1.20f, 0.60f, 0.50f, 0, SP_FIRE,      PIC_ARR_3,     "Fire",       "Ignites enemies on hit" },
  { 4,  40, 0.60f, 1.00f, 0.60f, 0.50f, 0, SP_BALLOON,   PIC_ARR_4,  "Balloon",    "Lifts hit target upward" },
  { 5,  50, 0.80f, 1.40f, 0.70f, 0.50f, 0, SP_SHOT,      PIC_ARR_5,     "Shot",     "Splits into 3 arrows" },
  { 6,  60, 0.40f, 1.60f, 0.20f, 0.50f, 1, SP_MINIGUN,   PIC_ARR_6,  "Minigun",    "Hold to rapid fire" },
  { 7,  70, 0.60f, 1.40f, 0.60f, 0.50f, 0, SP_SHURIKEN,  PIC_ARR_7, "Shuriken",   "Spins blades on hit" },
  { 8,  80, 0.80f, 1.80f, 0.50f, 0.50f, 0, SP_HOOK,      PIC_ARR_8,     "Hook",       "Yanks target toward you" },
  { 9,  90, 1.60f, 1.60f, 1.50f, 0.50f, 0, SP_CHAIN,     PIC_ARR_9,    "Mace",      "Heavy mace knockback" },
  {10, 100, 2.00f, 1.60f, 2.00f, 0.50f, 0, SP_AXE,       PIC_ARR_10,      "Axe",        "Massive 2x heavy hit" },
  {11, 110, 1.40f, 1.20f, 1.00f, 0.50f, 0, SP_TELESCOP,  PIC_ARR_11, "Telescop", "Extends shaft on impact" },
  {12, 120, 1.00f, 2.00f, 1.50f, 0.50f, 0, SP_CHAINSAW,  PIC_ARR_12, "Chainsaw",   "Saws and pushes target" },
  {13, 130, 1.00f, 1.00f, 0.50f, 0.50f, 0, SP_MAGNET,    PIC_ARR_13,   "Magnet",     "Curves toward armor" },
  {14, 140, 0.60f, 3.00f, 2.00f, 0.50f, 0, SP_TNT,       PIC_ARR_14,      "TNT",        "Explodes after fuse" },
  {15, 150, 1.40f, 1.40f, 0.50f, 0.50f, 0, SP_SIXPATHS,  PIC_ARR_15, "Six Paths",  "Splits into 6 blades" },
  {16, 160, 1.20f, 1.00f, 0.80f, 0.50f, 0, SP_SAI,       PIC_ARR_16,      "Sai",        "Fast, pierces helmets" },
  {17, 170, 0.80f, 1.60f, 1.00f, 0.50f, 0, SP_TRAP,      PIC_ARR_17,     "Trap",  "Snaps shut on impact" },
  {18, 180, 0.60f, 1.80f, 0.70f, 0.50f, 0, SP_VAMPIRE,   PIC_ARR_18,  "Vampire",    "Steals enemy health" },
  {19, 190, 1.00f, 2.00f, 1.00f, 0.50f, 0, SP_ROCKET,    PIC_ARR_19,   "Rocket",     "Boosts forward + blast" },
  {20, 200, 0.40f, 1.20f, 0.50f, 0.50f, 0, SP_SPARKLER,  PIC_ARR_20, "Sparkler",   "Showers burning sparks" },
  {21, 210, 1.00f, 1.60f, 0.50f, 0.50f, 0, SP_CRACKER,   PIC_ARR_21,  "Cracker",    "Scatters firecrackers" },
  {22, 220, 1.00f, 1.80f, 0.50f, 0.50f, 0, SP_CORSAIR,   PIC_ARR_22,  "Corsair",    "Drops bombs mid-flight" },
  {23, 230, 0.40f, 2.20f, 0.50f, 0.50f, 0, SP_FIREWORK,  PIC_ARR_23, "Firework",   "Spirals then bursts" },
  {24, 240, 1.20f, 0.80f, 0.60f, 0.50f, 0, SP_SLIDING,   PIC_ARR_24,  "Sliding",    "Light, fast blade" },
  {25, 250, 1.40f, 1.40f, 1.20f, 0.50f, 0, SP_SWORD,     PIC_ARR_25,    "Sword",      "Heavy broadsword arrow" },
  {26, 260, 1.00f, 1.60f, 1.60f, 0.50f, 0, SP_BALLS,     PIC_ARR_26,    "Balls", "Twin iron balls slam" },
  {27, 270, 0.60f, 1.40f, 0.80f, 0.50f, 0, SP_COLT,      PIC_ARR_27,     "Colt",       "Fires high-speed shot" },
  {28, 280, 0.60f, 1.60f, 1.00f, 0.50f, 0, SP_SHOTGUN,   PIC_ARR_28,  "Shotgun",    "Blasts 4 pellets" },
  {29, 290, 1.00f, 1.40f, 2.00f, 0.50f, 0, SP_LEWIS,     PIC_ARR_29,    "Lewis",  "Fires rapid bullets" },
  {30, 300, 1.00f, 2.00f, 1.50f, 0.50f, 0, SP_CIRCULAR,  PIC_ARR_30, "Circular",   "Spinning rotary blade" },
  {31, 310, 0.60f, 2.00f, 0.50f, 0.50f, 0, SP_LASER,     PIC_ARR_31,    "Laser",      "Instant piercing beam" },
  {32, 320, 1.00f, 3.00f, 0.50f, 0.50f, 0, SP_ARROWRAIN, PIC_ARR_32,     "Arrow Rain", "Barrage from the sky" },
};

static const int STD_PRICES[9] = { 0, 10, 20, 40, 80, 160, 320, 640, 1280 };
static const int LIVES_PRICES[3] = { 0, 100, 1000 };
static const int SLOTS_PRICES[3] = { 0, 50, 500 };

int up_max_level(int stat) {
  switch (stat) {
    case UP_ARMOR: return 6;
    case UP_LIVES: return 2;
    case UP_SLOTS: return 2;
    default: return 8;
  }
}

float up_value(int stat, int level) {
  if (level < 0) level = 0;
  int mx = up_max_level(stat);
  if (level > mx) level = mx;
  switch (stat) {
    case UP_HEALTH:   return 100.0f + 25.0f * (float)level;
    case UP_STAMINA:  return 100.0f + 25.0f * (float)level;
    case UP_STAM_REF: return 1.2f + 0.2f * (float)level;
    case UP_DAMAGE:   return 25.0f + 3.0f * (float)level;
    case UP_PULL:     return 5.0f + 1.0f * (float)level;
    case UP_ARMOR:    return (float)level;
    case UP_LIVES:    return (float)level;
    case UP_SLOTS:    return 1.0f + (float)level;
    default: return 0.0f;
  }
}

int up_price(int stat, int next_level) {
  if (next_level <= 0 || next_level > up_max_level(stat)) return -1;
  if (stat == UP_LIVES) return LIVES_PRICES[next_level];
  if (stat == UP_SLOTS) return SLOTS_PRICES[next_level];
  return STD_PRICES[next_level];
}

const char *up_name(int stat) {
  static const char *const names[UP_COUNT] = {
    "Health", "Stamina", "Stamina Refresh", "Damage", "Pull Speed", "Armor", "Lives", "Arrow Slots"
  };
  return (stat >= 0 && stat < UP_COUNT) ? names[stat] : "";
}
