/* Saves (save.h): the game's SAVE (undertale.sav), the moment kept when Home quits (utresume.sav, read once
 * on the next start) and the settings, each a line of the Python script undertale_saves.py (games/common/np_saves.h:
 * installing apps from the NumWorks website keeps only scripts). */
#include <string.h>
#include "game.h"
#include "menu.h"
#include "plat.h"
#include "../../common/np_saves.h"
#include "save.h"
#include "text.h"
#include "world.h"

#define SAVE_NAME "undertale.sav"
#define RESUME_NAME "utresume.sav"
#define COPY_NAME "undertale_saves.py"
#define CONFIG_NAME "utconfig.sav"
#define MAGIC 0x31305455u   /* "UT01" */
#define CONFIG_MAGIC 0x31435455u   /* "UTC1" */

typedef struct {
  uint32_t magic;
  uint32_t size;
  Save s;
} SaveFile;

static bool write_file(const char *name, const Save *s) {
  SaveFile f;
  memset(&f, 0, sizeof f);
  f.magic = MAGIC, f.size = sizeof(Save), f.s = *s;
  return np_save_write(COPY_NAME, name, &f, sizeof f);
}

static bool file_ok(const void *d, uint32_t n) {
  const SaveFile *f = d;
  return n == sizeof *f && f->magic == MAGIC && f->size == sizeof(Save);
}

static bool read_file(const char *name, Save *s) {
  SaveFile f;
  if (np_save_load(COPY_NAME, name, &f, sizeof f, file_ok) < 0) return false;
  *s = f.s;
  return true;
}

bool save_write(void) { return write_file(SAVE_NAME, &sv); }
bool save_write_auto(void) { return write_file(SAVE_NAME, &sv); }
bool save_exists(void) {
  Save s;
  return read_file(SAVE_NAME, &s);
}
bool save_peek(Save *s) { return read_file(SAVE_NAME, s); }

bool save_load(void) {
  Save s;
  if (!read_file(SAVE_NAME, &s)) return false;
  sv = s;
  memcpy(g_name, sv.name, sizeof g_name);
  sv.hp = sv.maxhp;
  g_mode = MODE_WORLD;
  world_enter(sv.room, sv.x, sv.y, DIR_DOWN);
  return true;
}

/* Home: the moment kept as it is, room and place; read back once */
void save_resume_write(void) {
  if (g_mode != MODE_WORLD && g_mode != MODE_MENU && g_mode != MODE_SAVE) {
    /* (in a battle: kept as it was before it) */
  }
  Save s = sv;
  s.room = (int16_t)g_room, s.x = pl.x, s.y = pl.y;
  write_file(RESUME_NAME, &s);
}

bool save_resume_load(void) {
  Save s;
  if (!read_file(RESUME_NAME, &s)) return false;
  np_save_remove(COPY_NAME, RESUME_NAME);
  sv = s;
  memcpy(g_name, sv.name, sizeof g_name);
  g_mode = MODE_WORLD;
  world_enter(sv.room, sv.x, sv.y, DIR_DOWN);
  return true;
}

/* Settings: kept apart from the SAVE (a new game keeps them), as the game keeps its own */
uint8_t g_walk_fast;
typedef struct {
  uint32_t magic;
  uint8_t walk_fast, unused[3];
} ConfigFile;

static bool config_ok(const void *d, uint32_t n) {
  const ConfigFile *f = d;
  return n == sizeof *f && f->magic == CONFIG_MAGIC;
}

void config_load(void) {
  ConfigFile f;
  if (np_save_load(COPY_NAME, CONFIG_NAME, &f, sizeof f, config_ok) >= 0) g_walk_fast = f.walk_fast ? 1 : 0;
}

void config_save(void) {
  ConfigFile f;
  memset(&f, 0, sizeof f);
  f.magic = CONFIG_MAGIC, f.walk_fast = g_walk_fast;
  np_save_write(COPY_NAME, CONFIG_NAME, &f, sizeof f);
}
