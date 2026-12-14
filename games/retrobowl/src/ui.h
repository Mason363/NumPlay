/* Retro Bowl's screens: title, team pick, home, roster, front office, standings, draft, the game. */
#ifndef RB_UI_H
#define RB_UI_H
#include <stdbool.h>
#include <stdint.h>

void ui_init(uint16_t *strip, void *scratch);
bool ui_frame(uint32_t keys, uint32_t now_ms); /* false: leave the app */
bool ui_dirty(void);
void ui_draw(void);
#endif
