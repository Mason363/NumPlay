/* On/Off turns the screen off and holds the app; On/Off again turns it back on and the app goes on (#555).
 *
 * tools/onoff.py puts this between an app and the calculator: the app's calls to eadk_keyboard_scan,
 * eadk_event_get and eadk_timing_millis come here. On/Off never reaches the app, nor any key pressed while the
 * screen is off, and the time it was off doesn't count. Built for the calculator only (no floats: either ABI). */
#include <stdbool.h>
#include <stdint.h>

uint64_t eadk_keyboard_scan(void);
uint16_t eadk_event_get(int32_t *timeout);
uint64_t eadk_timing_millis(void);
void eadk_timing_msleep(uint32_t ms);
void eadk_backlight_set_brightness(uint8_t brightness);
uint8_t eadk_backlight_brightness(void);

#define ON_OFF ((uint64_t)1 << 8)
enum { EVENT_ON_OFF = 8, EVENT_NONE = 216 };

static uint64_t off_ms;

static void let_go(void) {
  while (eadk_keyboard_scan() & ON_OFF) eadk_timing_msleep(20);
}

/* the presses queued while the screen was off (the On/Off that woke it too) */
static void drain(void) {
  for (int i = 0; i < 32; i++) {
    int32_t t = 0;
    if (eadk_event_get(&t) == EVENT_NONE) break;
  }
}

static __attribute__((noinline)) void screen_off(bool events) {
  uint64_t t = eadk_timing_millis();
  uint8_t b = eadk_backlight_brightness();
  eadk_backlight_set_brightness(0);
  let_go();
  if (events) {
    for (;;) {
      int32_t w = 500;
      if (eadk_event_get(&w) == EVENT_ON_OFF) break;
    }
  } else {
    while (!(eadk_keyboard_scan() & ON_OFF)) eadk_timing_msleep(50);
  }
  let_go();
  if (!events) drain();
  eadk_backlight_set_brightness(b ? b : 128);
  off_ms += eadk_timing_millis() - t;
}

uint64_t np_onoff_scan(void) {
  uint64_t s = eadk_keyboard_scan();
  if (s & ON_OFF) {
    screen_off(false);
    s = eadk_keyboard_scan();
  }
  return s & ~ON_OFF;
}

uint16_t np_onoff_event(int32_t *timeout) {
  uint16_t e = eadk_event_get(timeout);
  if (e != EVENT_ON_OFF) return e;
  screen_off(true);
  return EVENT_NONE;
}

uint64_t np_onoff_millis(void) { return eadk_timing_millis() - off_ms; }
