/* Doom on the calculator: saved games.
 *
 * Doom's six slots, doomsav0.dsg to doomsav5.dsg, are in RP2040 Doom's compressed format (a few KB each). Home and
 * On/Off keep the moment in doomres.sav, loaded once on the next start. The settings (messages, brightness) are in
 * doom.cfg. Each is a line of doom_saves.py (games/common/np_saves.h): installing apps from the NumWorks website
 * keeps only Python scripts. */
#include <string.h>

#include "doomtype.h"
#include "doom/doomstat.h"
#include "doom/g_game.h"
#include "doom/m_menu.h"
#include "doom/p_saveg.h"
#include "i_video.h"
#include "m_misc.h"
#include "picodoom.h"
#include "plat.h"
#include "nw.h"
#include "../../../common/np_saves.h"

#define COPY_NAME "doom_saves.py"
#define CFG_NAME "doom.cfg"

extern isb_int8_t showMessages;
void nw_flats_forget(void);   /* pd_render.cpp */

static const char *const kept[NW_SLOTS] = {
    "doomsav0.dsg", "doomsav1.dsg", "doomsav2.dsg", "doomsav3.dsg", "doomsav4.dsg", "doomsav5.dsg", "doomres.sav"
};

/* ------------------------------------------------------------------ the slots, for g_game.c and m_menu.c */
static bool slot_ok(const void *data, uint32_t len) { return (void)data, len > SAVESTRINGSIZE; }

/* a slot's save, read into the renderer's work area (nothing is drawn while a game loads), or NULL */
const uint8_t *nw_slot_read(int slot) {
    uint32_t size;
    uint8_t *w = pd_get_work_area(&size);
    if (slot < 0 || slot >= NW_SLOTS) return NULL;
    int32_t n = np_save_load(COPY_NAME, kept[slot], w, size, slot_ok);
    nw_flats_forget();   /* (the flats kept there written over) */
    return n < 0 ? NULL : w;
}

/* a slot's name (SAVESTRINGSIZE bytes), false if there is no save there */
boolean nw_slot_name(int slot, char *name) {
    char d[SAVESTRINGSIZE];
    if (np_save_read(COPY_NAME, kept[slot], d, sizeof d) <= SAVESTRINGSIZE) return false;
    M_StringCopy(name, d, SAVESTRINGSIZE);
    return true;
}

boolean P_SaveGameWriteFlashSlot(int slot, const uint8_t *buffer, uint size, uint8_t *buffer4k) {
    if (slot < 0 || slot >= NW_SLOTS) return false;
    if (!buffer) return np_save_remove(COPY_NAME, kept[slot]);
    return np_save_write(COPY_NAME, kept[slot], buffer, size);
}

/* ------------------------------------------------------------------ the moment, on Home */
boolean nw_resume_ready(void) {
    uint8_t d;
    return np_save_read(COPY_NAME, kept[NW_RESUME_SLOT], &d, 0) > SAVESTRINGSIZE;
}

void G_SaveGameNow(int slot, const char *description);

void nw_resume_save(void) {
    if (gamestate == GS_LEVEL && usergame && !demoplayback && players[consoleplayer].playerstate == PST_LIVE) {
        G_SaveGameNow(NW_RESUME_SLOT, "the moment");
    } else {
        np_save_remove(COPY_NAME, kept[NW_RESUME_SLOT]);
    }
}

void nw_resume_done(void) { np_save_remove(COPY_NAME, kept[NW_RESUME_SLOT]); }

/* ------------------------------------------------------------------ settings */
boolean nw_first_start;

/* 'D', the version (3), messages, brightness, the map over the view, secrets on the map, the screen's refresh
 * (left to right, right to left, none), the detail, the screen size, always run, then each calculator key's
 * action (NK_COUNT of them). Version 2 had no always run. */
#define CFG_LEN (10 + NK_COUNT)
extern int nw_map_overlay, nw_map_secrets, nw_scan_right_to_left, nw_sync_off;
extern isb_int8_t detailLevel, screenblocks;

void nw_settings_load(void) {
    uint8_t d[CFG_LEN];
    int32_t len = np_save_read(COPY_NAME, CFG_NAME, d, sizeof d);
    nw_first_start = len < 0;
    if (len < 4 || d[0] != 'D' || d[1] < 1 || d[1] > 3) return;
    showMessages = d[2] ? 1 : 0;
    usegamma = d[3] <= 4 ? d[3] : 0;
    if (d[1] == 1 || len != CFG_LEN - (d[1] == 2)) return;
    nw_map_overlay = d[4] != 0;
    nw_map_secrets = d[5] != 0;
    nw_scan_right_to_left = d[6] == 1;
    nw_sync_off = d[6] == 2;
    detailLevel = d[7] == 1;
    screenblocks = d[8] >= 3 && d[8] <= 11 ? d[8] : 10;
    int at = 9;
    if (d[1] == 3) nw_always_run = d[at++] != 0;
    for (int k = 0; k < NK_COUNT; k++) nw_binding[k] = d[at + k] < NA_COUNT ? d[at + k] : NA_NONE;
    if (d[1] == 2) {   /* (the weapon keys came after: on ( and ) if those do nothing) */
        if (nw_binding[NK_LPAREN] == NA_NONE) nw_binding[NK_LPAREN] = NA_PREVWEAPON;
        if (nw_binding[NK_RPAREN] == NA_NONE) nw_binding[NK_RPAREN] = NA_NEXTWEAPON;
    }
    M_NwViewLoaded();
}

void nw_settings_save(void) {
    uint8_t d[CFG_LEN] = {'D', 3, (uint8_t)showMessages, (uint8_t)usegamma, (uint8_t)nw_map_overlay,
                          (uint8_t)nw_map_secrets, (uint8_t)(nw_sync_off ? 2 : nw_scan_right_to_left),
                          (uint8_t)detailLevel, (uint8_t)screenblocks, (uint8_t)nw_always_run};
    memcpy(d + 10, nw_binding, NK_COUNT);
    uint8_t old[CFG_LEN];
    if (np_save_read(COPY_NAME, CFG_NAME, old, sizeof old) == (int32_t)sizeof d && !memcmp(old, d, sizeof d)) return;
    np_save_write(COPY_NAME, CFG_NAME, d, sizeof d);
}
