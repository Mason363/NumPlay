/* Plants vs. Zombies: the platform (the calculator, or a computer for tests).
 *
 * plat_eadk.c: the calculator's EADK display, keyboard, time and files.
 * plat_host.c: a frame buffer that tests save as images, scripted keys and
 * simulated time (tests/play.c). */
#ifndef PVZ_PLAT_H
#define PVZ_PLAT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SCREEN_W 320
#define SCREEN_H 240

/* keys held now, as bits */
enum {
  K_LEFT = 1 << 0, K_RIGHT = 1 << 1, K_UP = 1 << 2, K_DOWN = 1 << 3,
  K_OK = 1 << 4,        /* OK, EXE */
  K_BACK = 1 << 5,      /* Back: pause, or back in menus */
  K_SHOVEL = 1 << 6,    /* the delete key: the shovel */
  K_HOME = 1 << 7,      /* Home, On/Off: save and quit */
  K_ALMANAC = 1 << 8,   /* the toolbox key */
  K_D1 = 1 << 9,        /* the digits 1 to 9, then 0: K_D1 << (n - 1), 0 is the tenth */
  K_ANY = 1 << 19
};
#define K_DIGIT(n) (K_D1 << ((n) - 1))
#define K_DIGITS (0x3FF * K_D1)
uint32_t plat_keys(void);
uint32_t plat_millis(void);
void plat_sleep(uint32_t ms);
void plat_push(int x, int y, int w, int h, const uint16_t *px);
bool plat_save(const char *name, const void *data, uint32_t len);
const uint8_t *plat_load(const char *name, uint32_t *len);   /* NULL if absent */
bool plat_remove(const char *name);
void plat_begin(void);
int plat_end(void);
/* an N0110 or N0115 (216 MHz, the N0120 has 550) */
bool plat_slow(void);
#endif
