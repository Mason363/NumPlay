/* Saves: the game in cookieclicker.sav, written every minute (as the game saves itself) and when it
 * quits, a line of the Python script cookieclicker_saves.py (games/common/np_saves.h: installing apps
 * erases every file but Python scripts). */
#include <stddef.h>
#include <string.h>
#include "game.h"
#include "../../common/np_saves.h"

#define SAVE_NAME "cookieclicker.sav"
#define COPY_NAME "cookieclicker_saves.py"
#define MAGIC 0x314B4343u   /* "CCK1" */

/* ------------------------------------------------------------------ the game */
extern void game_recount(void);
extern void ui_init(void);

static bool state_ok(const void *d, uint32_t n) {
  const SaveState *s = d;
  return n == sizeof *s && s->magic == MAGIC;
}

bool game_load(void) {
  if (!np_save_room(COPY_NAME, SAVE_NAME)) return false;
  if (np_save_load(COPY_NAME, SAVE_NAME, &S, sizeof S, state_ok) < 0) {   /* (damaged, read over the new game) */
    memset(&S, 0, sizeof S);
    game_new();
    return false;
  }
  /* no golden cookie or reindeer comes back with the save: one that was on the screen is gone, so their timers
     start again (or they would wait for it to go forever, as a save made while one showed did) */
  if (S.golden_spawned) S.golden_spawned = 0, S.golden_time = 0;
  if (S.reindeer_spawned) S.reindeer_spawned = 0, S.reindeer_time = 0;
  game_recount();
  if (S.on_ascend) {   /* (quit while ascending: back to the heavens) */
    extern void earn_heavenly_chips(double forfeited, bool silent);
    earn_heavenly_chips(S.cookies_earned, true);
    G.on_ascend = true;
  }
  G.recalculate = true, G.upgrades_dirty = true, G.store_dirty = true;
  calculate_gains();
  G.cookies_d = S.cookies;
  return true;
}

bool game_save(void) {
  S.magic = MAGIC;
  S.on_ascend = G.on_ascend || G.ascend_timer > 0;
  return np_save_write(COPY_NAME, SAVE_NAME, &S, sizeof(SaveState));
}

/* the Options' "Wipe save" */
void game_wipe(void) {
  np_save_remove(COPY_NAME, SAVE_NAME);
  game_new();
  calculate_gains();
  ui_init();
  S.seen_keys = 1;
}
