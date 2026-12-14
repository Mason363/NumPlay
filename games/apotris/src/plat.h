/* Apotris: the platform (the calculator, or a computer for tests).
 *
 * plat_eadk.c: the calculator's display, keyboard, time and files.
 * plat_host.c: a frame buffer tests save as images, scripted keys, simulated time (tests/play.cpp). */
#ifndef APO_PLAT_H
#define APO_PLAT_H
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the keypad, as bits */
enum {
  K_LEFT = 1 << 0,   /* left, 4 */
  K_RIGHT = 1 << 1,  /* right, 6 */
  K_UP = 1 << 2,     /* up, 8: hard drop */
  K_DOWN = 1 << 3,   /* down, 2: soft drop */
  K_OK = 1 << 4,     /* OK, EXE: rotate right, confirm */
  K_CW = 1 << 5,     /* 9: rotate right */
  K_CCW = 1 << 6,    /* toolbox, 7: rotate left */
  K_180 = 1 << 7,    /* x,n,t, 3: rotate twice */
  K_HOLD = 1 << 8,   /* backspace, 1: hold */
  K_ZONE = 1 << 9,   /* var, 5: zone, stats */
  K_BACK = 1 << 10,  /* back: pause, cancel */
  K_HOME = 1 << 11   /* home: save and quit */
};

uint32_t plat_keys(void);
bool plat_in_numplay(void); /* a game of NumPlay's: its save in numplay_saves.py */
uint32_t plat_millis(void);
void plat_sleep(uint32_t ms);
void plat_push(int x, int y, int w, int h, const uint16_t *px);
void plat_begin(void);
int plat_end(void);

#ifdef __cplusplus
}
#endif
#endif
