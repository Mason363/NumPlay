#ifndef GOI_SAVE_H
#define GOI_SAVE_H
#include <stdbool.h>
#include <stdint.h>

#define GOI_SAVE_NAME "gettingoverit.sav"
#define GOI_COPY_NAME "gettingoverit_saves.py"
#define GOI_SAVE_MAGIC 0x474F4931u
#define GOI_SAVE_VER   1u
#define SAVE_SCRATCH   1024

typedef struct {
  uint32_t magic;
  uint16_t version;
  uint16_t size;
  uint8_t has_run;
  uint8_t wins;
  uint8_t pad[2];
  float px, py;
  float ham_ang, ham_len;
  uint32_t run_ms;
  uint32_t best_ms;
  uint32_t max_alt;
  uint32_t falls;
  uint32_t checksum;
} GoiSave;

void save_scratch(void *buf);
void save_defaults(GoiSave *s);
bool save_load(GoiSave *s);
bool save_write(const GoiSave *s);
#endif
