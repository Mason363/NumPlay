/* UI screens, menus, upgrades shop, arrow armory, and frame loop. */
#ifndef RA_UI_H
#define RA_UI_H
#include <stdbool.h>
#include <stdint.h>

void ui_init(uint16_t *strip, void *scratch);
bool ui_frame(uint32_t keys, uint32_t now_ms);
bool ui_dirty(void);
void ui_draw(void);
#endif
