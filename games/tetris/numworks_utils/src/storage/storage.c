/* Files and app lifetime for the Rust games, on the calculator.
 *
 * A file is a save of NumPlay's, a line of numplay_saves.py (games/common/np_saves.h, on
 * games/common/epsilon_files.h). Read, it comes here first: a save is at most 32 words.
 *
 * np_app_run() runs the game with Home held back by Epsilon, so that leaving
 * cleans up first (see games/common/epsilon_app.h); np_app_leave() leaves
 * from anywhere, for Home or a panic. */
#include "storage.h"
#include "../../../../common/epsilon_files.h"
#define NP_SAVES_IMPL
#include "../../../../common/np_saves.h"
#include "../../../../common/jump.h"

static uint8_t file[256];

bool extapp_fileExists(const char *filename) { return np_save_read(NP_SAVES_NUMPLAY, filename, NULL, 0) >= 0; }

const char *extapp_fileRead(const char *filename, uint32_t *len) {
  int32_t n = np_save_read(NP_SAVES_NUMPLAY, filename, file, sizeof file);
  if (n < 0) return NULL;
  *len = n < (int32_t)sizeof file ? (uint32_t)n : sizeof file;
  return (const char *)file;
}

bool extapp_fileWrite(const char *filename, const char *content, uint32_t len) {
  return np_save_write(NP_SAVES_NUMPLAY, filename, content, len);
}

bool extapp_fileErase(const char *filename) { return np_save_remove(NP_SAVES_NUMPLAY, filename); }

static np_jump_t leave;
static bool running;

int np_app_run(void (*game)(void)) {
  np_app_begin();
  if (!np_save_jump(leave)) {
    running = true;
    game();
  }
  running = false;
  return np_app_end();
}

void np_app_leave(void) {
  if (running) np_jump(leave);
}
