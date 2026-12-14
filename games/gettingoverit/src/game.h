#ifndef GOI_GAME_H
#define GOI_GAME_H
#include <stdbool.h>
#include <stdint.h>
#include "save.h"

#define POT_R         5.5f
#define HAM_MIN_LEN   6.5f
#define HAM_MAX_LEN   25.5f
#define SPACE_START_Y 3040.5f /* Scratch PLAYER Y >= 11990 */
#define SUMMIT_Y      4043.0f /* Scratch PLAYER Y > 16000 */

typedef struct {
  float x, y, vx, vy;
  uint8_t ttl;
} Spark;

typedef struct {
  float px, py;      /* Pot center in world tile px (Y increases upward!) */
  float vx, vy;
  float ham_ang;     /* Hammer angle (rad, 0 = right, +pi/2 = up) */
  float ham_len;     /* Target hammer reach (HAM_MIN_LEN..HAM_MAX_LEN) */
  float hx, hy;      /* Actual hammer head position in world tile px */
  bool gripped;      /* True when hammer head is touching solid terrain */
  bool grounded;     /* True when pot rests on terrain */
  bool facing_left;
  bool won;

  float peak_y;      /* Recent peak for tracking falls */
  float max_y;       /* Highest altitude reached this climb */
  uint32_t run_ms;
  uint32_t falls;

  float cam_x, cam_y; /* Camera center in world tile px */
  Spark sparks[12];
  uint32_t tick;
  uint32_t rng;
} GoiGame;

typedef struct {
  float x, y, r, g;
} SpacePlanet;

#define GOI_PLANET_COUNT 7
extern const SpacePlanet GOI_PLANETS[GOI_PLANET_COUNT];

extern GoiGame goi;

void game_new(GoiSave *sv);
void game_restore(const GoiSave *sv);
void game_to_save(GoiSave *sv);
void game_step(uint32_t keys, uint32_t prev_keys);
int game_altitude_pct(void);
#endif
