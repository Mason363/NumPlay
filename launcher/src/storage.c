/* Save files in Epsilon's file system, with the careful record handling shared with the games
 * (games/common/epsilon_files.h). NumPlay's settings and its games' saves are lines of one Python script,
 * numplay_saves.py (games/common/np_saves.h), the one kind of file installing apps from the NumWorks website
 * keeps. A game that keeps its saves in a script of its own (a big game) is left to it. */
#include <string.h>
#include "np.h"
#include "../../games/common/epsilon_files.h"
#define NP_SAVES_IMPL
#include "../../games/common/np_saves.h"
#define COPY_NAME NP_SAVES_NUMPLAY

/* A name ending with '*' stands for every record that starts with the rest
 * (a game that keeps its world in many records, like NumBlocks). */
static int prefix_len(const char *name) {
  int n = (int)strlen(name);
  return n > 0 && name[n - 1] == '*' ? n - 1 : -1;
}

/* the name of the first record starting with `p` (n bytes) into out, false if none */
static bool first_with_prefix(const char *p, int n, char *out, uint32_t size) {
  ef_fs_t fs;
  if (!ef_open(&fs)) return false;
  int end = ef_end(&fs);
  for (uint32_t at = 0; end >= 0 && (int)at < end; at += ef_rd16(fs.buf + at)) {
    const char *r = (const char *)fs.buf + at + 2;
    if (strncmp(r, p, (size_t)n)) continue;
    uint32_t k = 0;
    while (r[k] && k < size - 1) out[k] = r[k], k++;
    out[k] = 0;
    return true;
  }
  return false;
}

/* the name of the first line of the script starting with `p` (n bytes) into out, false if none */
static bool first_line_with_prefix(const char *p, int n, char out[32]) {
  uint32_t len;
  const uint8_t *t = nps_get(COPY_NAME, &len);
  if (!t) return false;
  uint32_t z = nps_text_end(t, len);
  for (uint32_t at = 1; at < z;) {
    uint32_t e = at, k = 0;
    while (e < z && t[e] != '\n') e++;
    if (e - at > 2 && t[at] == '#' && !strncmp((const char *)t + at + 2, p, (size_t)n)) {
      while (at + 2 + k < e && t[at + 2 + k] != ':' && k < 31) out[k] = (char)t[at + 2 + k], k++;
      out[k] = 0;
      if (at + 2 + k < e && t[at + 2 + k] == ':') return true;
    }
    at = e + 1;
  }
  return false;
}

/* a save gone: its line and its file (or every one with the prefix) */
bool np_storage_delete(const char *name) {
  int n = prefix_len(name);
  if (n < 0) return np_save_remove(COPY_NAME, name);
  char rec[64];
  while (first_with_prefix(name, n, rec, sizeof rec))
    if (!ef_remove(rec)) return false;
  while (first_line_with_prefix(name, n, rec))
    if (!np_save_remove(COPY_NAME, rec)) return false;
  return true;
}

bool np_reset_game(int game) {
  bool ok = true;
  for (const char *const *r = np_games[game].progress; r && *r; r++) ok &= np_storage_delete(*r);
  return ok;
}

#define CONFIG_NAME "numplay.set"
#define CONFIG_MAGIC 0x4E /* 'N' */

#if !NP_SIMULATOR
extern const uint8_t np_defaults[4];  /* how this NumPlay starts: launcher/app_name.c, or the website */
#endif

void np_config_load(np_config_t *c) {
  c->disguise = false;
  c->secret = NP_SECRET_XNT;
  c->hint = true;
#if !NP_SIMULATOR
  if (np_defaults[0] == 'D' && np_defaults[1] == 1) {
    c->disguise = np_defaults[2] & 1;
    c->hint = !(np_defaults[2] & 2);
    if (np_defaults[3] < NP_SECRET_COUNT) c->secret = np_defaults[3];
  }
#endif
  uint8_t d[4];
  if (np_save_read(COPY_NAME, CONFIG_NAME, d, sizeof d) != 4 || d[0] != CONFIG_MAGIC || d[1] != 1) return;
  c->disguise = d[2] & 1;
  c->hint = !(d[2] & 2); /* a flag for "no hint": older files keep the hint on */
  if (d[3] < NP_SECRET_COUNT) c->secret = d[3];
}

bool np_config_save(const np_config_t *c) {
  uint8_t d[4] = {CONFIG_MAGIC, 1, (uint8_t)(c->disguise | (c->hint ? 0 : 2)), c->secret};
  return np_save_write(COPY_NAME, CONFIG_NAME, d, sizeof d);
}

/* Which live background of the home screen was chosen last (launcher/src/live.c). */
#define BG_NAME "npbg.set"
bool np_bg_load(int *mode) {
  uint8_t d[3];
  if (np_save_read(COPY_NAME, BG_NAME, d, sizeof d) != 3 || d[0] != 'B' || d[1] < 1 || d[1] > 2) return false;
  /* (version 1 had six: Ocean was 5 and none 6) */
  *mode = d[1] == 2 || d[2] < 5 ? d[2] : d[2] == 5 ? 8 : 11;
  return true;
}

bool np_bg_save(int mode) {
  uint8_t d[3] = {'B', 2, (uint8_t)mode};
  return np_save_write(COPY_NAME, BG_NAME, d, sizeof d);
}

/* A game's save, for the games inside NumPlay. */
int32_t np_file_read(const char *name, void *out, uint32_t cap) { return np_save_read(COPY_NAME, name, out, cap); }
bool np_file_write(const char *name, const void *data, uint32_t len) { return np_save_write(COPY_NAME, name, data, len); }
const uint8_t *np_record_read(const char *name, uint32_t *len) { return ef_read(name, len); }
bool np_record_write(const char *name, const void *data, uint32_t len) { return ef_write(name, data, len); }

/* ---------------------------------------------------------------- after an update, and after each game
 * Up to NumPlay 1.24.41 each save was a file of its own with a copy in numplay_saves.py: the lines kept their form.
 * A file (an older NumPlay's, or one NumPlay Studio put back) is newer than its line and comes into the script.
 *
 * A game with a family of files (a name ending with '*', NumBlocks' world) reads its files where they are, so they
 * stay files, with a copy here as before: brought back when missing after an update, kept up after each game. */

/* a game that keeps its saves in a script of its own (one of its records): a big game */
static bool own_copy(int g) {
  for (const char *const *r = np_games[g].records; r && *r; r++) {
    size_t n = strlen(*r);
    if (n > 3 && !strcmp(*r + n - 3, ".py")) return true;
  }
  return false;
}

/* a game with a family of files: its files stay */
static bool keeps_files(int g) {
  for (const char *const *r = np_games[g].records; r && *r; r++)
    if (prefix_len(*r) >= 0) return true;
  return false;
}

/* a save NumPlay keeps (each once), false when i is past them; *family: a file of a game that keeps its files */
static bool save_name(int i, char out[64], bool *family) {
  *family = false;
  if (i-- == 0) return strcpy(out, CONFIG_NAME), true;
  if (i-- == 0) return strcpy(out, BG_NAME), true; /* the home screen's background */
  for (int g = 0; g < np_game_count; g++)
    for (const char *const *r = own_copy(g) ? NULL : np_games[g].records; r && *r; r++) {
      bool seen = false;
      for (int h = 0; h <= g && !seen; h++)
        for (const char *const *q = np_games[h].records; q && *q && q != r && !seen; q++) seen = !strcmp(*q, *r);
      if (seen) continue;
      int n = prefix_len(*r);
      if (n < 0) {
        if (i-- == 0) return *family = keeps_files(g), strcpy(out, *r), true;
        continue;
      }
      ef_fs_t fs;
      if (!ef_open(&fs)) return false;
      int end = ef_end(&fs);
      for (uint32_t at = 0; end >= 0 && (int)at < end; at += ef_rd16(fs.buf + at)) {
        const char *rec = (const char *)fs.buf + at + 2;
        if (strncmp(rec, *r, (size_t)n) || strlen(rec) >= 32 || i-- != 0) continue;
        *family = true;
        return strcpy(out, rec), true;
      }
    }
  return false;
}

/* a file of a game here that keeps its files */
static bool of_family(const char *name) {
  for (int g = 0; g < np_game_count; g++)
    for (const char *const *r = own_copy(g) || !keeps_files(g) ? NULL : np_games[g].records; r && *r; r++) {
      int n = prefix_len(*r);
      if (n >= 0 ? !strncmp(name, *r, (size_t)n) : !strcmp(name, *r)) return true;
    }
  return false;
}

/* the i-th line's name (not struck out), false when there are no more */
static bool line_name(int i, char out[32]) {
  uint32_t len;
  const uint8_t *t = nps_get(COPY_NAME, &len);
  if (!t) return false;
  uint32_t z = nps_text_end(t, len);
  for (uint32_t at = 1; at < z;) {
    uint32_t e = at, k = 0;
    while (e < z && t[e] != '\n') e++;
    while (at + 2 + k < e && t[at + 2 + k] != ':' && k < 31) out[k] = (char)t[at + 2 + k], k++;
    out[k] = 0;
    if (e - at > 2 && t[at] == '#' && t[at + 1] != '-' && at + 2 + k < e && t[at + 2 + k] == ':' && i-- == 0) return true;
    at = e + 1;
  }
  return false;
}

/* Set when a family's file could not come back (no room): its copy is then left as it is, so what it holds is
 * never lost. */
static bool restore_incomplete;

void np_saves_tidy(bool start) {
  char name[64];
  bool family;
  uint32_t len;
  np_save_drop_struck(COPY_NAME); /* (saves NumPlay Studio took off) */
  if (start) /* (just updated: a family's files back from their copy) */
    for (int i = 0; line_name(i, name); i++) {
      if (!of_family(name) || ef_read(name, &len)) continue;
      np_alloc_reset();
      int32_t size = np_save_read(COPY_NAME, name, NULL, 0);
      uint8_t *b = size > 0 ? np_alloc((uint32_t)size) : NULL;
      if (!b || np_save_read(COPY_NAME, name, b, (uint32_t)size) != size || !ef_write(name, b, (uint32_t)size))
        restore_incomplete = true;
    }
  for (int i = 0; save_name(i, name, &family); i++) {
    const uint8_t *d = ef_read(name, &len);
    if (!d || (family && restore_incomplete)) continue;
    np_alloc_reset();
    uint8_t *b = np_alloc(len ? len : 1);
    if (!b) continue;
    memcpy(b, d, len);
    if (family) nps_write(COPY_NAME, name, b, len, true); /* (its copy: the file stays) */
    else np_save_read(COPY_NAME, name, b, len);         /* (into the script) */
  }
  /* a family's file gone (taken away by its game): its copy too */
  for (int i = 0; !restore_incomplete && line_name(i, name);)
    if (of_family(name) && !ef_read(name, &len)) np_save_remove(COPY_NAME, name);
    else i++;
}
