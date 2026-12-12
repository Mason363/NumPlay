/* Saves: where the game was left (the act, lives, continues, emeralds, score; Home, On/Off and Quit
 * game keep it, and so does each act as it starts), and whether the keys screen was seen, in
 * sonic.sav, a line of the Python script sonic_saves.py (games/common/np_saves.h: installing apps
 * from the NumWorks website keeps only Python scripts). */
#include "s1.h"
#include "game.h"
#include "plat.h"
#include "../../common/np_saves.h"

#define SAVE_NAME "sonic.sav"
#define COPY_NAME "sonic_saves.py"
#define MAGIC 0x56533153u   /* "S1SV" */

typedef struct {
  uint32_t magic;
  uint8_t version, seen_keys, has_game, zone, act, lives, continues, emeralds;
  uint8_t emldlist[6], lastspecial, pad;
  uint32_t score, scorelife;
  uint32_t frames;    /* time played */
} SaveFile;

static SaveFile sv;
static bool loaded;
static uint32_t counted;   /* the frames already added to sv.frames */

static bool file_ok(const void *d, uint32_t n) {
  const SaveFile *f = d;
  return n == sizeof *f && f->magic == MAGIC;
}

static void load(void) {
  if (loaded) return;
  loaded = true;
  if (np_save_load(COPY_NAME, SAVE_NAME, &sv, sizeof sv, file_ok) < 0) memset(&sv, 0, sizeof sv);
  sv.magic = MAGIC, sv.version = 1;
}

static void write(void) { np_save_write(COPY_NAME, SAVE_NAME, &sv, sizeof sv); }

bool save_seen_keys(void) {
  load();
  return sv.seen_keys;
}
void save_set_seen_keys(void) {
  load();
  sv.seen_keys = 1;
  write();
}

bool save_exists(void) {
  load();
  return sv.has_game;
}
void save_peek(int *zone, int *act, int *lives) {
  load();
  *zone = sv.zone, *act = sv.act, *lives = sv.lives;
}

/* the game as it is: in a level (or its special stage), the act it is at */
void save_progress(void) {
  load();
  if (V.f_demo || (V.gamemode != id_Level && V.gamemode != id_Special && V.gamemode != id_Continue)) return;
  if (V.gamemode == id_Level && !V.lives) return;
  sv.has_game = 1;
  sv.zone = V.zone, sv.act = V.act;
  sv.lives = V.lives ? V.lives : 1;
  sv.continues = V.continues;
  if (V.gamemode == id_Continue) sv.lives = 3, sv.continues = V.continues ? V.continues - 1 : 0;
  sv.emeralds = V.emeralds;
  memcpy(sv.emldlist, V.emldlist, 6);
  sv.lastspecial = V.lastspecial;
  sv.score = V.score;
  sv.scorelife = V.scorelife;
  sv.frames += V.vblank_count - counted;
  counted = V.vblank_count;
  write();
}

bool save_load_progress(void) {
  load();
  if (!sv.has_game) return false;
  V.zone = sv.zone, V.act = sv.act;
  V.lives = sv.lives;
  V.continues = sv.continues;
  V.emeralds = sv.emeralds;
  memcpy(V.emldlist, sv.emldlist, 6);
  V.lastspecial = sv.lastspecial;
  V.score = sv.score;
  V.scorelife = sv.scorelife;
  return true;
}

/* the game over, or the game finished: nothing to continue */
void save_clear_progress(void) {
  load();
  if (!sv.has_game) return;
  sv.has_game = 0;
  write();
}

void game_save_on_quit(void) { save_progress(); }
