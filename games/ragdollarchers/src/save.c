/* Save persistence: ragdollarchers.sav, a line of the Python script ragdollarchers_saves.py (games/common/np_saves.h:
 * installing apps from the NumWorks website keeps only scripts). */
#include <stddef.h>
#include <string.h>
#include "plat.h"
#include "save.h"
#include "../../common/np_saves.h"

static uint8_t *scratch;
void save_scratch(void *mem) { scratch = (uint8_t *)mem; }

void save_fresh(Progress *p) {
  memset(p, 0, sizeof *p);
  p->equipped[0] = 0;
  p->equipped[1] = 0;
  p->equipped[2] = 0;
  p->blood_color = BLOOD_RED;
  p->pvp_cpu = 1;
  p->coop_ai = 1;
}

uint32_t save_sum(const void *data, uint32_t n) {
  const uint8_t *p = (const uint8_t *)data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

bool save_ok(const SaveFile *f) {
  if (f->magic != RA_MAGIC || (f->version != RA_VERSION && f->version != 1) || f->size != sizeof *f) return false;
  if (f->sum != save_sum(f, offsetof(SaveFile, sum))) return false;
  const Progress *p = &f->p;
  if (p->up_health > 8 || p->up_stamina > 8 || p->up_stam_ref > 8 || p->up_damage > 8 || p->up_pull > 8)
    return false;
  if (p->up_armor > 6 || p->up_lives > 2 || p->up_slots > 2) return false;
  for (int i = 0; i < 3; i++)
    if (p->equipped[i] >= 33) return false;
  if (p->blood_color >= (f->version == 1 ? 4 : BLOOD_COUNT) || p->pvp_mode >= 5) return false;
  if (p->pvp_cpu > 1 || p->coop_ai > 1 || p->guide_seen > 1) return false;
  return true;
}

_Static_assert(sizeof(SaveFile) <= SAVE_SCRATCH, "scratch fits SaveFile");

static bool file_ok(const void *d, uint32_t n) { return n == sizeof(SaveFile) && save_ok(d); }

bool save_load(Progress *p) {
  SaveFile *file = (SaveFile *)scratch;
  if (np_save_load(RA_COPY_NAME, RA_SAVE_NAME, file, sizeof *file, file_ok) < 0) {
    save_fresh(p);
    return false;
  }
  *p = file->p;
  if (file->version == 1) {
    /* Version 1 had red, green, blue, none */
    static const uint8_t V1_BLOOD[4] = { BLOOD_RED, BLOOD_GREEN, BLOOD_BLUE, BLOOD_RED };
    p->off = p->blood_color == 3 ? SET_BLOOD : 0;
    p->blood_color = V1_BLOOD[p->blood_color];
    p->two_coop = 0;
  }
  return true;
}

bool save_write(const Progress *p) {
  SaveFile *file = (SaveFile *)scratch;
  memset(file, 0, sizeof *file);
  file->magic = RA_MAGIC;
  file->version = RA_VERSION;
  file->size = sizeof *file;
  file->p = *p;
  file->sum = save_sum(file, offsetof(SaveFile, sum));
  return np_save_write(RA_COPY_NAME, RA_SAVE_NAME, file, sizeof *file);
}
