/* Platform interface (calculator EADK or host test runner). */
#ifndef RA_PLAT_H
#define RA_PLAT_H
#include <stdbool.h>
#include <stdint.h>

enum {
  KB_OK    = 1u << 0,
  KB_UP    = 1u << 1,
  KB_DOWN  = 1u << 2,
  KB_LEFT  = 1u << 3,
  KB_RIGHT = 1u << 4,
  KB_BACK  = 1u << 5,
  KB_HOME  = 1u << 6,
  KB_JUMP  = 1u << 7,  /* Shift / Alpha */
  KB_SLOT1 = 1u << 8,  /* 1 */
  KB_SLOT2 = 1u << 9,  /* 2 */
  KB_SLOT3 = 1u << 10, /* 3 */
  KB_CYCLE = 1u << 11, /* Toolbox / Var */
  /* Player 2 keypad bindings (left-side / numpad keys for 2P same-device) */
  KB_P2_UP    = 1u << 12, /* x,n,t */
  KB_P2_DOWN  = 1u << 13, /* sqrt / ln */
  KB_P2_FIRE  = 1u << 14, /* Alpha / x^2 */
  KB_P2_JUMP  = 1u << 15, /* Shift */
  KB_ZERO     = 1u << 16, /* 0: the arrows player's jump in 2P */
};

uint32_t plat_keys(void);
uint32_t plat_millis(void);
void plat_sleep(uint32_t ms);
void plat_push(int x, int y, int w, int h, const uint16_t *px);
bool plat_save(const char *name, const void *data, uint32_t len);
const uint8_t *plat_load(const char *name, uint32_t *len);
void plat_begin(void);
int plat_end(void);
#endif
