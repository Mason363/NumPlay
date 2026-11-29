/* NumPlay on the TI-84 Plus CE: the games NumPlay.8xg brings, each its own program, started from this menu
 * (os_RunPrgm) and back to it when they end. The list is tools/bundle.py's (build/gen/games_ce.h); a game deleted from
 * the calculator leaves it. Drawn with NumPlay's own gfx.c, fonts and colours: the home screen's carousel is more
 * than the CE can draw. */
#include <eadk.h>
#include <fileioc.h>
#include <string.h>
#include <ti/vars.h>
#include "gfx.h"
#include "np_port.h"
#include "games_ce.h" /* GAMES[]: {program, title, tagline, top, bottom, accent} */

#define N_GAMES ((int)(sizeof GAMES / sizeof GAMES[0]))
#define LIST_Y 32
#define ROW_H 24
#define ROWS 7

typedef struct {
  int sel; /* the game picked last (its place in GAMES) */
} state_t;

typedef struct {
  int8_t shown[N_GAMES]; /* the games on the calculator */
  int n, sel, top;
} menu_t;

/* (gfx.c sends its strips through this) */
void np_push(int x, int y, int w, int h, const color_t *px) {
  eadk_display_push_rect((eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}, px);
}

static bool there(const char *name) {
  uint8_t h = ti_OpenVar(name, "r", OS_TYPE_PROT_PRGM);
  if (!h) h = ti_OpenVar(name, "r", OS_TYPE_PRGM);
  if (h) ti_Close(h);
  return h;
}

static void scene(void *ctx) {
  const menu_t *m = ctx;
  if (!m->n) {
    gfx_vgrad(0, 0, SCREEN_W, SCREEN_H, 0x4A5163, 0x1C1F27);
    gfx_text_center(&np_font_body, SCREEN_W / 2, 116, "No game here: send NumPlay.8xg again.", 0xFFFF, 256);
    return;
  }
  /* (one background for every game: the CE redraws only the rows that change, a whole screen taking over a second) */
  const game_ce_t *g = &GAMES[m->shown[m->sel]];
  gfx_vgrad(0, 0, SCREEN_W, SCREEN_H, 0x2E3445, 0x14161D);
  gfx_icon(&np_icon_logo, 12, 6, 0xFFFF, 256);
  gfx_text(&np_font_body, 40, 18, "NumPlay", 0xFFFF, 256);
  for (int k = 0; k < ROWS && m->top + k < m->n; k++) {
    int i = m->top + k, y = LIST_Y + k * ROW_H;
    const char *title = GAMES[m->shown[i]].title;
    if (i == m->sel) {
      gfx_rrect(16, y, SCREEN_W - 32, ROW_H - 2, 11, gfx_rgb(g->top), 256);
      gfx_text(&np_font_body, 30, y + 16, title, 0xFFFF, 256);
      gfx_icon(&np_icon_play, SCREEN_W - 38, y + 5, 0xFFFF, 256);
    } else {
      gfx_text(&np_font_body, 30, y + 16, title, 0xFFFF, 200);
    }
  }
  if (m->top > 0) gfx_text_center(&np_font_small, SCREEN_W / 2, LIST_Y - 2, "...", 0xFFFF, 160);
  if (m->top + ROWS < m->n) gfx_text_center(&np_font_small, SCREEN_W / 2, LIST_Y + ROWS * ROW_H + 4, "...", 0xFFFF, 160);
  gfx_text_center(&np_font_body, SCREEN_W / 2, 230, g->tagline, 0xFFFF, 200);
}

static int menu(int sel);

/* back from a game: the menu again, on it */
static int back(void *data, int retval) {
  (void)retval;
  return menu(((const state_t *)data)->sel);
}

static int menu(int sel) {
  np_begin();
  gfx_init();
  menu_t m = {{0}, 0, 0, 0};
  for (int i = 0; i < N_GAMES; i++)
    if (there(GAMES[i].program)) {
      if (i == sel) m.sel = m.n;
      m.shown[m.n++] = (int8_t)i;
    }
  eadk_keyboard_state_t before = eadk_keyboard_scan(); /* (a key still held from the game) */
  bool dirty = true;
  for (;;) {
    if (dirty) {
      m.top = m.sel < m.top ? m.sel : m.sel >= m.top + ROWS ? m.sel - ROWS + 1 : m.top;
      gfx_render(scene, &m, 0, SCREEN_H);
      dirty = false;
    }
    int32_t wait = 1000;
    eadk_event_t e = eadk_event_get(&wait);
    eadk_keyboard_state_t now = eadk_keyboard_scan();
    before &= now;
    if (e >= 64 || before >> e & 1) continue; /* (nothing, or a key held since before the menu) */
    if (e == eadk_event_up && m.sel > 0) m.sel--, dirty = true;
    else if (e == eadk_event_down && m.sel < m.n - 1) m.sel++, dirty = true;
    else if ((e == eadk_event_ok || e == eadk_event_exe) && m.n) {
      state_t s = {m.shown[m.sel]};
      np_end();
      os_RunPrgm(GAMES[s.sel].program, &s, sizeof s, back); /* (it returns only if it couldn't start the game) */
      np_begin();
      dirty = true;
    } else if (e == eadk_event_back || e == eadk_key_home || e == eadk_key_on_off)
      break;
  }
  return np_end();
}

int main(void) { return menu(0); }
