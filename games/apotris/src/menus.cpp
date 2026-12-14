// Apotris's menus: the title (screenTitle.cpp), the lists (scene.cpp SimpleListScene, OptionListScene), the modes'
// pages and leaderboards (screenPlayOptions.cpp, sceneModes.hpp), the settings (sceneGraphics, sceneHandling,
// sceneGameplay), stats, credits, and the pause and results screens (menus.cpp)
#include <string.h>
#include "ui.h"

using namespace BlockEngine;

int scene = SC_TITLE;
int cursorFloat;
static int frames; // since the scene began

static const Pal& tpal(int c) { return c >= 15 ? P_TEXT : c == 14 ? P_SUB : P_FADED; }
static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }
static uint16_t small_col() { return P_TEXT.c[2]; }

// ---- the falling blocks behind the menus (fallingBlocks) ----
enum { BG_H = 30 };
static uint16_t bgArr[BG_H][30];
static int bgGravity, bgSpawn;

void falling_tick() {
    if (++bgGravity > 10) {
        bgGravity = 0;
        memmove(bgArr[1], bgArr[0], sizeof bgArr[0] * (BG_H - 1));
        memset(bgArr[0], 0, sizeof bgArr[0]);
    }
    if (++bgSpawn > 30) {
        bgSpawn = 0;
        const int n = (int)(randNext() % 7);
        const uint16_t* p = getShape(n, (int)(randNext() % 4), SRS);
        if (!save->settings.big) {
            const int x = (int)(randNext() % 27);
            bool found = false;
            for (int i = 0; i < 4; i++)
                for (int j = 0; j < 4; j++)
                    if (bgArr[i][j + x])
                        found = true;
            if (!found)
                for (int i = 0; i < 4; i++)
                    for (int j = 0; j < 4; j++)
                        if (p[i * 4 + j])
                            bgArr[i][j + x] = (uint16_t)((n + 1) | (p[i * 4 + j] & 0xfff0));
        } else {
            const int x = (int)(randNext() % 13) * 2;
            bool found = false;
            for (int i = 0; i < 8; i++)
                for (int j = 0; j < 8; j++)
                    if (j + x * 2 >= 30 || bgArr[i][j + x * 2])
                        found = true;
            if (!found)
                for (int i = 0; i < 4; i++)
                    for (int j = 0; j < 4; j++) {
                        const int xo = (j + x) * 2, yo = i * 2;
                        if (!p[i * 4 + j] || yo > 23 || xo > 28)
                            continue;
                        bgArr[yo][xo] = bgArr[yo][xo + 1] = bgArr[yo + 1][xo] = bgArr[yo + 1][xo + 1] =
                            (uint16_t)(n + 1);
                    }
        }
    }
}

// the menus' background: black (gray in light mode), the dotted grid, the blocks; dim: under the dark veil (BG3)
__attribute__((optimize("O2"))) void falling_draw(bool dim) {
    const bool light = save->settings.lightMode;
    const int y0 = g_strip_y0(), h = g_strip_h();
    s_fill(0, y0, SCREEN_W, h, c565(light ? 0x5ad6 : 0x0000));
    if (!light) {
        // tile 35: every other pixel 0x0c63 (on the screen's own pixels, an even dither)
        const uint16_t c = c565(0x0c63);
        for (int r = y0; r < y0 + h; r++)
            for (int x = r & 1; x < SCREEN_W; x += 2)
                s_fill(x, r, 1, 1, c);
    }
    const int skin = save->settings.skin;
    const int off = 4 + 6 * save->settings.big;
    for (int i = 0; i < 20; i++) {
        const int gy = i * 8;
        if (SY(gy + 8) <= y0 || SY(gy) >= y0 + h)
            continue;
        for (int j = 0; j < 30; j++) {
            const int v = bgArr[i + off][j];
            if (!v)
                continue;
            const int n = (v - 1) & 0xf, r = v >> 4;
            g_tile(j * 8, gy, art_block(skin, n, skin >= 11 ? r : 0), P_BG[n], 0);
        }
    }
    if (dim)
        g_fill_blend(0, 0, 240, 160, c565(light ? 0x5ad6 : 0x0c63));
}

// ---- the cursor: the skin's block in the T's colours, breathing (a double-size affine sprite at x, y) ----
static int cursor_offset() { return (isin(cursorFloat << 7) * 2) >> 12; }

void menu_cursor(int x, int y) {
    static const int16_t SCALE[5] = {307, 281, 256, 230, 204}; // float2fx(1 - 0.1 * offset), offset -2..2
    const int sc = SCALE[cursor_offset() + 2];
    g_affine(x, y, art_block(save->settings.skin, 5, 0), 1, 8, 8, P_BG[5], 0, sc, 0, 0, sc, true);
}

void ui_text_center(int gy, const char* s, const Pal& p) { t_var((240 - t_width(s)) / 2, gy, s, p); }

// the description under a list: centred, or scrolled when longer than the screen (214 wide, as Apotris's 4:3)
static char descText[160];
static int descLen, descOff, descDelay, descEnd;

static void desc_set(const char* s) {
    if (!s)
        s = "";
    if (!strcmp(s, descText))
        return;
    strncpy(descText, s, sizeof descText - 1);
    descLen = t_width(descText);
    descOff = -imax(214 - descLen, 0) / 2;
    descDelay = 0;
    descEnd = 0;
}

static void desc_tick() {
    if (descEnd) {
        if (!--descEnd) {
            descOff = 0;
            descDelay = 0;
        }
    } else if (descDelay < 60) {
        descDelay++;
    } else if (descLen > 214) {
        if (++descOff >= imax(descLen - 214, 0))
            descEnd = 80;
    }
}

static void desc_draw() {
    if (descText[0])
        t_var(13 - descOff, 152, descText, P_SUB);
}

// the keys, as the computer versions show them
static void hints_draw() {
    const uint16_t c = small_col();
    t_small(4, 216, "Move: arrows", c, c);
    t_small(SCREEN_W - 4 - 8 * 11, 206, "Confirm: OK", c, c);
    t_small(SCREEN_W - 4 - 8 * 12, 216, "Cancel: Back", c, c);
}

// the path at the top left ("Settings > Graphics")
static void path_draw(const char* a, const char* b) {
    char s[48];
    strcpy(s, a);
    if (b) {
        strcat(s, " > ");
        strcat(s, b);
    }
    t_var(4 + 13, 4, s, P_SUB);
}

static void arrow_draw(int x, int y, bool down) { g_tiles(x, y, res(R_SPRITE41), 2, 1, P_SUB, down ? T_VF : 0); }

// ---- a list (SimpleListScene: elementMax 4; OptionListScene: 5) ----
struct MenuList {
    int n, sel, start, max;
    bool moving;
    int movingTimer, movingDir;
    int dasVer, dasHor, arr;
};
static MenuList L;

static void list_begin(int n, int sel, int max) {
    memset(&L, 0, sizeof L);
    L.n = n;
    L.max = max;
    L.sel = sel < 0 ? 0 : sel >= n ? n - 1 : sel;
    // the rows shown keep the selection off the faded edges
    if (L.sel > L.max)
        L.start = L.sel - L.max;
    if (L.sel == n - 1)
        L.start = imax(0, L.sel - L.max);
}

static void list_up_rows() {
    if (L.sel == L.n - 1)
        L.start = imax(0, L.sel - L.max);
    else if (L.sel < L.start + 1)
        L.start = imax(L.start - 1, 0);
}
static void list_down_rows() {
    if (L.sel == 0)
        L.start = 0;
    else if (L.sel > L.start + L.max)
        L.start++;
}

// up and down, wrapping, held to repeat; selectable: rows that can take the cursor (nullptr: all)
static void list_control(bool (*selectable)(int)) {
    const int prev = L.start;
    if (hit(K_UP)) {
        L.movingDir = -1;
        int guard = L.n;
        do {
            L.sel = L.sel == 0 ? L.n - 1 : L.sel - 1;
            list_up_rows();
        } while (selectable && !selectable(L.sel) && --guard > 0);
    }
    if (hit(K_DOWN)) {
        L.movingDir = 1;
        int guard = L.n;
        do {
            L.sel = L.sel == L.n - 1 ? 0 : L.sel + 1;
            list_down_rows();
        } while (selectable && !selectable(L.sel) && --guard > 0);
    }
    if (held(K_UP) || held(K_DOWN)) {
        if (L.dasVer < 12) {
            L.dasVer++;
        } else {
            const int dir = held(K_UP) ? -1 : 1;
            if (L.sel + dir >= 0 && L.sel + dir <= L.n - 1 && L.arr++ > 3) {
                L.arr = 0;
                L.movingDir = dir;
                L.sel += dir;
                if (dir < 0)
                    list_up_rows();
                else
                    list_down_rows();
            }
        }
    } else {
        L.dasVer = 0;
    }
    if (prev != L.start) {
        L.moving = true;
        L.movingTimer = 0;
    }
}

// left and right held to repeat (OptionListScene): the direction to act on this frame, or 0
static int list_lr() {
    int d = 0;
    if (hit(K_LEFT))
        d = -1;
    if (hit(K_RIGHT))
        d = 1;
    if (held(K_LEFT) || held(K_RIGHT)) {
        if (L.dasHor < 12) {
            L.dasHor++;
        } else if (L.arr++ > 3) {
            L.arr = 0;
            d = held(K_LEFT) ? -1 : 1;
        }
    } else {
        L.dasHor = 0;
    }
    return d;
}

static void list_tick() {
    if (L.moving && ++L.movingTimer > 4) {
        L.moving = false;
        L.movingTimer = 0;
        L.movingDir = 0;
    }
}

// the rows' slide when the list moves: (1 - t/4)^2 of a row
static int list_slide() {
    if (!L.moving)
        return 0;
    const int t = 4 - L.movingTimer;
    return L.movingDir * t * t;
}

// the colour of row i (drawn index): 15 chosen, 14 others, one less on the faded edges
static int row_colour(int i, bool chosen) {
    return 15 - !chosen - (i == L.max + 1 || (L.start && i == 0));
}

// a simple list: items centred, 16 apart from y 40, the cursor on both sides
static void simple_draw(const char* const* items, int startY) {
    const int off = cursor_offset();
    const int slide = list_slide();
    for (int i = 0; i <= L.max + 1 && L.start + i < L.n; i++) {
        const int k = L.start + i;
        const char* s = items[k];
        const int len = t_width(s);
        const int y = startY + 16 * i + slide;
        t_var((240 - len) / 2, y, s, tpal(row_colour(i, k == L.sel)));
        if (k == L.sel)
            for (int c = 0; c < 2; c++)
                menu_cursor(120 - ((len + 8) / 2 + off + 4) * (c ? -1 : 1) - 8, y - 5);
    }
    if (L.start > 0)
        arrow_draw(112, startY - 16, false);
    if (L.start + L.max + 2 < L.n)
        arrow_draw(112, (L.max + 2) * 16 + startY, true);
}

// ---- an option list: label at x 24, value right-aligned at x 208, the cursor left of the label ----
struct Row {
    const char* label;
    char value[24];
    uint8_t style; // 0 "<v>", 1 "[v]", 2 " v " (shown only)
    bool lt, gt, selectable;
};
enum { ST_ARROWS, ST_BRACKETS, ST_PLAIN };

static void option_rows_draw(const Row* rows, int n, int startY, bool cursor) {
    const int off = cursor_offset();
    const int slide = list_slide();
    for (int i = 0; i <= L.max + 1 && L.start + i < n; i++) {
        const int k = L.start + i;
        const Row& r = rows[k];
        const bool chosen = k == L.sel && r.selectable && cursor;
        const int col = row_colour(i, chosen);
        const int y = startY + 16 * i + slide;
        char v[32];
        if (chosen && r.style == ST_ARROWS) {
            v[0] = r.lt ? '<' : ' ';
            strcpy(v + 1, r.value);
            if (r.gt)
                strcat(v, ">");
        } else if (chosen && r.style == ST_BRACKETS) {
            v[0] = '[';
            strcpy(v + 1, r.value);
            strcat(v, "]");
        } else {
            v[0] = ' ';
            strcpy(v + 1, r.value);
            if (chosen)
                strcat(v, " ");
        }
        // the value's right edge stays put: its cursor characters stick out
        const int x = 26 * 8 - t_width(r.value) - (v[0] != ' ' ? t_width("<") : t_width(" "));
        t_var(x, y, v, tpal(col));
        t_var(24, y, r.label, tpal(col));
        if (k == L.sel && cursor)
            menu_cursor(24 - (8 + off + 4) - 4, y - 5);
    }
    if (L.start > 0)
        arrow_draw(112, startY - 11 - 16, false);
    if (L.start + L.max + 2 < n)
        arrow_draw(112, (L.max + 2) * 16 + startY - 16 + 2, true);
}

// ---- settings ----
enum { PG_GRAPHICS, PG_HANDLING, PG_GAMEPLAY, PG_BACKGROUND, PG_STATS };
static int page;
static Row rows[24];
static int nrows;
static int startY;
static bool previewOn;

static void set_num(Row& r, int v) { put_int(r.value, v); }
static void set_str(Row& r, const char* s) { strcpy(r.value, s); }

static Row& add_row(const char* label, int style) {
    Row& r = rows[nrows++];
    memset(&r, 0, sizeof r);
    r.label = label;
    r.style = (uint8_t)style;
    r.selectable = true;
    return r;
}
static Row& add_range(const char* label, int v, int lo, int hi, int shown) {
    Row& r = add_row(label, ST_ARROWS);
    r.lt = v > lo;
    r.gt = v < hi;
    set_num(r, shown);
    return r;
}
static Row& add_toggle(const char* label, bool on) {
    Row& r = add_row(label, ST_BRACKETS);
    set_str(r, on ? "ON" : "OFF");
    return r;
}

static const char* const ARR_NAMES[5] = {"INSTANT", "V.FAST", "FAST", "MID", "SLOW"};

static void build_rows() {
    Settings& s = save->settings;
    nrows = 0;
    switch (page) {
    case PG_GRAPHICS: {
        set_str(add_row("Background", ST_BRACKETS), "...");
        add_range("Grid", s.grid, 0, 7, s.grid + 1);
        add_range("Skin", s.skin, 0, 14, s.skin + 1);
        add_range("Ghost Piece", s.shadow, 0, 7, s.shadow + 1);
        add_range("Frame Color", s.palette, 0, 7, s.palette + 1);
        add_range("Frame Backgrounds", s.frameBackground, 0, 2, s.frameBackground + 1);
        add_range("Palette", s.colors, 0, 6, s.colors + 1);
        add_toggle("Block Edges", s.edges);
        add_toggle("Light Mode", s.lightMode);
        Row& e = add_range("Board Effects", s.effects, 0, 2, s.effects);
        if (!s.effects)
            set_str(e, "OFF");
        add_range("Clear Style", s.clearEffect, 0, 3, s.clearEffect + 1);
        add_toggle("Place Effect", s.placeEffect);
        Row& sh = add_range("Screen Shake", s.shake, 0, 4, s.shake * 25);
        strcat(sh.value, "%");
        static const char* const CT[3] = {"OFF", "OFFBOARD", "ALL"};
        set_str(add_range("Clear Text", s.clearText, 0, 2, 0), CT[s.clearText]);
        set_str(add_row("Reset Graphics", ST_BRACKETS), "_");
        break;
    }
    case PG_HANDLING: {
        Row& d = add_row("DAS", ST_ARROWS);
        d.lt = !(s.das == 1 && s.customDas);
        d.gt = !(s.das == 8 && !s.customDas);
        if (s.customDas) {
            set_num(d, s.das);
            strcat(d.value, "f");
        } else {
            set_str(d, s.das == 16 ? "SLOW" : s.das == 11 ? "MID" : s.das == 9 ? "FAST" : "V.FAST");
        }
        Row& a = add_row("ARR", ST_ARROWS);
        a.lt = s.arr < 3;
        a.gt = s.arr > -1;
        set_str(a, ARR_NAMES[s.arr + 1]);
        Row& f = add_row("SDF", ST_ARROWS);
        f.lt = s.sfr < 3;
        f.gt = s.sfr > -1;
        set_str(f, ARR_NAMES[s.sfr + 1]);
        add_toggle("Delay Soft Drop", s.delaySoftDrop);
        add_toggle("Sonic Drop", s.sonicDrop);
        Row& p = add_range("Drop Protection", s.dropProtection, 0, 20, s.dropProtection);
        if (s.dropProtection)
            strcat(p.value, "f");
        else
            set_str(p, "OFF");
        add_toggle("Directional Delay", s.directionalDas);
        add_toggle("Initial Hold", s.ihs);
        add_toggle("Initial Rotation", s.irs);
        set_str(add_row("Initial System", ST_BRACKETS), s.initialType ? "TYPE B" : "TYPE A");
        set_str(add_row("Reset Handling", ST_BRACKETS), "_");
        break;
    }
    case PG_GAMEPLAY: {
        add_range("Previews", s.maxQueue, 1, 5, s.maxQueue);
        add_toggle("Pro Mode", s.proMode);
        add_toggle("Peek Above", s.peek);
        static const char* const GL[3] = {"OFF", "DOTTED", "SOLID"};
        set_str(add_range("Goal Line", s.goalLine, 0, 2, 0), GL[s.goalLine]);
        add_toggle("Spawn Preview", s.spawnPreview);
        static const char* const RS[5] = {"SRS", "NRS", "ARS", "BARS", "SDRS"};
        set_str(add_range("Rotation System", s.rotationSystem, 0, SDRS, 0), RS[s.rotationSystem]);
        static const char* const RZ[3] = {"RANDOM", "7-BAG", "35-BAG"};
        set_str(add_range("Randomizer", s.randomizer, 0, BAG_35, 0), RZ[s.randomizer]);
        add_toggle("Big Mode", s.big);
        set_str(add_row("Reset Options", ST_BRACKETS), "_");
        break;
    }
    case PG_BACKGROUND: {
        // GradientEditorScene, as a list: the type, then the colours' red, green and blue (0-31)
        set_str(add_row("Type", ST_ARROWS), s.backgroundType ? "DUAL" : "SINGLE");
        rows[0].lt = s.backgroundType > 0;
        rows[0].gt = s.backgroundType < 1;
        static const char* const LB[2][3] = {{"Top Red", "Top Green", "Top Blue"},
                                             {"Bottom Red", "Bottom Green", "Bottom Blue"}};
        static const char* const LS[3] = {"Red", "Green", "Blue"};
        for (int c = 0; c < 1 + s.backgroundType; c++) {
            const uint16_t col = (uint16_t)(s.gradient >> (16 * c));
            for (int k = 0; k < 3; k++) {
                const int v = (col >> (5 * k)) & 31;
                add_range(s.backgroundType ? LB[c][k] : LS[k], v, 0, 31, v);
            }
        }
        set_str(add_row("Randomize", ST_BRACKETS), "_");
        break;
    }
    case PG_STATS: {
        const TotalStats& t = save->stats;
        Row* r;
        r = &add_row("Play Time", ST_PLAIN);
        {
            const int sec = (int)((long long)t.timePlayed * 167 / 10000);
            char* p = r->value;
            const int hh = sec / 3600, mm = (sec / 60) % 60;
            if (hh < 10)
                *p++ = '0';
            p = put_int(p, hh);
            *p++ = ':';
            *p++ = (char)('0' + mm / 10);
            *p++ = (char)('0' + mm % 10);
            *p = 0;
        }
        const struct {
            const char* label;
            int32_t v;
        } S[] = {{"Games Started", t.gamesStarted},
                 {"Games Completed", t.gamesCompleted},
                 {"Lines Cleared", t.totalLines},
                 {"Singles", t.clears[0]},
                 {"Doubles", t.clears[1]},
                 {"Triples", t.clears[2]},
                 {"Quads", t.clears[3]},
                 {"T-Spins", t.tspins},
                 {"Perfect Clears", t.perfectClears},
                 {"Times Held", t.holds},
                 {"Max Streak", t.maxStreak},
                 {"Max Combo", t.maxCombo},
                 {"Max MultiClear", t.maxZoned},
                 {"Max Cascade", t.maxCascade},
                 {"Max Secret Grade", t.secretGrade},
                 {"Highest Level", t.maxLevel}};
        for (unsigned i = 0; i < sizeof S / sizeof S[0]; i++)
            set_num(add_row(S[i].label, ST_PLAIN), S[i].v);
        for (int i = 0; i < nrows; i++)
            rows[i].selectable = true;
        break;
    }
    }
}

static const char* settings_desc(const char* label) {
    static const struct {
        const char *k, *v;
    } D[] = {
        {"DAS", "Delay before auto repeat starts."},
        {"ARR", "How often auto repeat activates."},
        {"SDF", "Soft Drop Auto Repeat Rate."},
        {"Delay Soft Drop", "Whether DAS affects Soft Drop or not."},
        {"Sonic Drop", "Make hard drop not lock the falling piece after dropping."},
        {"Drop Protection", "Disables back-to-back hard drops for the set frames."},
        {"Directional Delay", "Reset DAS on direction change."},
        {"Initial Hold", "Buffer hold during delays."},
        {"Initial Rotation", "Buffer rotations during delays."},
        {"Initial System",
         "TYPE A always buffers actions, TYPE B only buffers if you started holding the button during a delay."},
        {"Reset Handling", "Set handling options back to default."},
        {"Previews", "Number of upcoming pieces to show."},
        {"Pro Mode", "Removes clear delays and enables features for advanced players."},
        {"Goal Line", "Shows the remaining lines to clear."},
        {"Spawn Preview", "Shows where the next piece will spawn so you can avoid blocking out."},
        {"Rotation System", "Changes how minos rotate."},
        {"Randomizer", "Changes the method of generating random minos."},
        {"Big Mode", "Minos are twice as big! (Disables Highscores)"},
        {"Peek Above", "Moves the camera up when trying to place near the top of the field."},
    };
    for (unsigned i = 0; i < sizeof D / sizeof D[0]; i++)
        if (!strcmp(D[i].k, label))
            return D[i].v;
    return "";
}

static void graphics_changed() {
    apply_palettes();
    if (previewOn)
        preview_start();
}

static void change_row(int k, int dir) {
    Settings& s = save->settings;
    const int d = dir > 0 ? 1 : dir < 0 ? -1 : 0;
    auto step = [&](int8_t& v, int lo, int hi) {
        if (d == 0)
            return;
        int n = v + d;
        if (n >= lo && n <= hi)
            v = (int8_t)n;
    };
    switch (page) {
    case PG_GRAPHICS:
        switch (k) {
        case 0:
            if (d == 0) {
                page = PG_BACKGROUND;
                build_rows();
                list_begin(nrows, 0, 5);
            }
            return;
        case 1: step(s.grid, 0, 7); break;
        case 2:
            if (d && s.skin + d >= 0 && s.skin + d <= 14)
                s.skin = (int16_t)(s.skin + d);
            break;
        case 3: step(s.shadow, 0, 7); break;
        case 4: step(s.palette, 0, 7); break;
        case 5: step(s.frameBackground, 0, 2); break;
        case 6: step(s.colors, 0, 6); break;
        case 7: s.edges = !s.edges; break;
        case 8: s.lightMode = !s.lightMode; break;
        case 9:
            step(s.effects, 0, 2);
            if (d && s.effects == 1 && V.neffects < 4)
                V.effects[V.neffects++] = Effect{0, 36, 1, 4, 5};
            break;
        case 10: step(s.clearEffect, 0, 3); break;
        case 11: s.placeEffect = !s.placeEffect; break;
        case 12:
            step(s.shake, 0, 4);
            V.shake = 10 * s.shake / 4;
            break;
        case 13:
            step(s.clearText, 0, 2);
            V.nfloats = 0;
            if (s.clearText == 2)
                float_add("quad");
            break;
        case 14:
            if (d == 0) {
                const int16_t keep = 0;
                (void)keep;
                graphics_defaults(s);
            }
            break;
        }
        graphics_changed();
        break;
    case PG_BACKGROUND: {
        if (k == 0) {
            step(s.backgroundType, 0, 1);
        } else if (k == nrows - 1) {
            if (d != 0)
                return;
            // Randomize: two colours and the type, as the editor's key does
            uint32_t g = 0;
            for (int c = 0; c < 2; c++)
                for (int i = 0; i < 3; i++)
                    g |= (uint32_t)(randNext() % 31) << (16 * c + 5 * i);
            s.gradient = g;
            s.backgroundType = (randNext() % 10) > 3;
        } else {
            const int c = (k - 1) / 3, i = (k - 1) % 3;
            const int sh = 16 * c + 5 * i;
            int v = (int)((s.gradient >> sh) & 31) + d;
            if (v < 0 || v > 31)
                return;
            s.gradient = (s.gradient & ~(31u << sh)) | ((uint32_t)v << sh);
        }
        apply_palettes();
        break;
    }
    case PG_HANDLING:
        switch (k) {
        case 0: {
            // SLOW, MID, FAST, V.FAST, or below SLOW a number of frames (1-30)
            if (d == 0)
                return;
            int n;
            if (s.customDas)
                n = s.das - 30;
            else
                n = s.das == 16 ? 1 : s.das == 11 ? 2 : s.das == 9 ? 3 : 4;
            if (n + d <= 4 && n + d >= -29)
                n += d;
            if (n > 0) {
                static const int8_t P[5] = {0, 16, 11, 9, 8};
                s.das = P[n];
                s.customDas = 0;
            } else {
                s.das = (int8_t)(n + 30);
                s.customDas = 1;
            }
            break;
        }
        case 1:
            if (d > 0 && s.arr > -1)
                s.arr--;
            else if (d < 0 && s.arr < 3)
                s.arr++;
            break;
        case 2:
            if (d > 0 && s.sfr > -1)
                s.sfr--;
            else if (d < 0 && s.sfr < 3)
                s.sfr++;
            break;
        case 3: s.delaySoftDrop = !s.delaySoftDrop; break;
        case 4: s.sonicDrop = !s.sonicDrop; break;
        case 5: step(s.dropProtection, 0, 20); break;
        case 6: s.directionalDas = !s.directionalDas; break;
        case 7: s.ihs = !s.ihs; break;
        case 8: s.irs = !s.irs; break;
        case 9: s.initialType = !s.initialType; break;
        case 10:
            if (d == 0)
                handling_defaults(s);
            break;
        }
        break;
    case PG_GAMEPLAY:
        switch (k) {
        case 0: step(s.maxQueue, 1, 5); break;
        case 1: s.proMode = !s.proMode; break;
        case 2: s.peek = !s.peek; break;
        case 3: step(s.goalLine, 0, 2); break;
        case 4: s.spawnPreview = !s.spawnPreview; break;
        case 5: step(s.rotationSystem, 0, SDRS); break;
        case 6: step(s.randomizer, 0, BAG_35); break;
        case 7: s.big = !s.big; break;
        case 8:
            if (d == 0)
                gameplay_defaults(s);
            break;
        }
        break;
    }
}

static bool row_selectable(int k) { return rows[k].selectable; }

static const char* page_name() {
    static const char* const N[5] = {"Graphics", "Handling", "Gameplay", "Background", "Stats"};
    return N[page];
}

static void setlist_enter(int pg) {
    page = pg;
    build_rows();
    list_begin(nrows, 0, 5);
    startY = 24;
    if (nrows < 7)
        startY += ((7 - nrows) * 8) & ~0xf;
    previewOn = pg == PG_GRAPHICS || pg == PG_BACKGROUND;
    if (previewOn)
        preview_start();
    desc_set("");
}

static void setlist_tick() {
    list_tick();
    desc_tick();
    if (hit(K_BACK)) {
        if (page == PG_BACKGROUND) {
            page = PG_GRAPHICS;
            build_rows();
            list_begin(nrows, 0, 5);
            save_write(*save);
            return;
        }
        save_write(*save);
        if (previewOn)
            preview_end();
        previewOn = false;
        scene_go(page == PG_STATS ? SC_MENU : SC_SETTINGS);
        return;
    }
    if (page != PG_STATS) {
        const int d = list_lr();
        if (d)
            change_row(L.sel, d);
        if (hit(K_OK))
            change_row(L.sel, 0);
    }
    build_rows();
    L.n = nrows;
    if (L.sel >= nrows)
        L.sel = nrows - 1;
    list_control(row_selectable);
    build_rows();
    desc_set(page == PG_HANDLING || page == PG_GAMEPLAY ? settings_desc(rows[L.sel].label) : "");
    if (previewOn && game)
        view_board_tick();
}

static void setlist_draw() {
    if (previewOn && game) {
        // the live game behind the graphics settings
        V.veil = true;
        draw_backdrop_board(true, true);
        V.veil = false;
    } else {
        falling_draw(true);
    }
    if (page == PG_STATS)
        path_draw("Stats", nullptr);
    else if (page == PG_BACKGROUND)
        path_draw("Graphics", "Background");
    else
        path_draw("Settings", page_name());
    option_rows_draw(rows, nrows, startY, true);
    desc_draw();
    hints_draw();
}

// ---- the modes (ModeListScene) and their pages (PlayOptionScene) ----
static const uint8_t MODE_OF[13] = {MARATHON, SPRINT,  DIG,    ULTRA, BLITZ,  COMBO,   SURVIVAL,
                                    CLASSIC,  MASTER,  DEATH,  ZEN,   BATTLE, TRAINING};
static const char* const MODE_NAMES[13] = {"Marathon", "Sprint",  "Dig",   "Ultra", "Blitz",
                                           "Combo",    "Survival", "Classic", "Master", "Death",
                                           "Zen",      "CPU Battle", "Training"};
static const char* const MODE_DESC[13] = {
    "Try to get the best score as the game gets faster and faster.",
    "Clear lines to reach the goal as fast as possible.",
    "Dig through lines of garbage.",
    "Score as much as possible in a limited time.",
    "Get the best score in a limited time while the game gets faster and faster.",
    "Aim for the most consecutive clears in a 4-wide well.",
    "Survive as long as possible while garbage rises from below.",
    "Old school stacking mechanics.",
    "Get the highest Grade while the game gets aggressively faster.",
    "Try to survive at brutal speeds.",
    "The goal is to relax...",
    "Go against an AI opponent.",
    "Try out new strategies or improve your playing.",
};

// a mode's options: a list of names, or numbers lo..hi
struct Field {
    const char* label;
    const char* const* names;
    int8_t n, lo, def;
};
static const char* const F_TYPE4[] = {"Normal", "Zone", "Tower", "Cascade"};
static const char* const F_TYPE_SPRINT[] = {"Normal", "Attack"};
static const char* const F_TYPE_DIG[] = {"Normal", "Efficiency"};
static const char* const F_LINES_M[] = {"150", "200", "300", "Endless"};
static const char* const F_LINES_S[] = {"20", "40", "100"};
static const char* const F_LINES_D[] = {"10", "20", "100"};
static const char* const F_MIN[] = {"3", "5", "10"};
static const char* const F_DIFF[] = {"EASY", "MEDIUM", "HARD", "V.HARD", "INSANE"};
static const char* const F_CLASSIC[] = {"A-TYPE", "B-TYPE"};
static const char* const F_RULES[] = {"Normal", "Classic"};
static const char* const F_ONOFF[] = {"OFF", "ON"};

static const Field FIELDS[13][3] = {
    {{"Type", F_TYPE4, 4, 0, 0}, {"Level", nullptr, 20, 1, 0}, {"Lines", F_LINES_M, 4, 0, 0}},
    {{"Type", F_TYPE_SPRINT, 2, 0, 0}, {"Lines", F_LINES_S, 3, 0, 1}, {}},
    {{"Type", F_TYPE_DIG, 2, 0, 0}, {"Lines", F_LINES_D, 3, 0, 0}, {}},
    {{"Minutes", F_MIN, 3, 0, 0}, {}, {}},
    {{}, {}, {}},
    {{}, {}, {}},
    {{"Difficulty", F_DIFF, 3, 0, 0}, {}, {}},
    {{"Type", F_CLASSIC, 2, 0, 0}, {"Level", nullptr, 20, 0, 0}, {"Height", nullptr, 6, 0, 0}},
    {{"Rules", F_RULES, 2, 0, 0}, {}, {}},
    {{"Rules", F_RULES, 2, 0, 0}, {}, {}},
    {{"Type", F_TYPE4, 4, 0, 0}, {}, {}},
    {{"Difficulty", F_DIFF, 5, 0, 0}, {}, {}},
    {{"Level", nullptr, 21, 0, 0}, {"Finesse Training", F_ONOFF, 2, 0, 0}, {}},
};

static int pmode;                // the mode's index in the list
static int prow_field[6];        // a row's field, or -1 (Zen's numbers)
static bool onScore, onStart;
static int optStartY;
static int modesSel, menuSel, settingsSel;

static int8_t& fsel(int f) { return save->options.sel[pmode][f]; }

static int nfields() {
    int n = 0;
    while (n < 3 && FIELDS[pmode][n].label)
        n++;
    return n;
}

static void mode_options_fix() {
    for (int f = 0; f < nfields(); f++) {
        int8_t& v = fsel(f);
        if (v < 0 || v >= FIELDS[pmode][f].n)
            v = FIELDS[pmode][f].def;
    }
}

// the page's rows, as the scene's element list is at the time (Classic's Height, Zen's numbers come and go)
static void mode_rows() {
    nrows = 0;
    const int nf = nfields();
    for (int f = 0; f < nf; f++) {
        const Field& F = FIELDS[pmode][f];
        if (MODE_OF[pmode] == CLASSIC && f == 2 && fsel(0) == 0)
            continue;
        Row& r = add_row(F.label, ST_ARROWS);
        const int v = fsel(f);
        r.lt = v > 0;
        r.gt = v < F.n - 1;
        if (F.names)
            set_str(r, F.names[v]);
        else
            set_num(r, F.lo + v);
        prow_field[nrows - 1] = f;
    }
    if (MODE_OF[pmode] == ZEN) {
        const Boards& b = save->boards;
        const int t = fsel(0);
        Row& s = add_row("Score", ST_PLAIN);
        s.selectable = false;
        set_num(s, (long)(t == 0 ? b.zen : t == 1 ? b.zenZone : t == 2 ? b.zenTower : b.zenCascade));
        prow_field[nrows - 1] = -1;
        if (t < 2) {
            Row& l = add_row("Lines Cleared", ST_PLAIN);
            l.selectable = false;
            set_num(l, (long)b.zenLines);
            prow_field[nrows - 1] = -1;
        }
    }
}

// the field's value: the option's index, its number, or its goal
static int fval(int f) { return fsel(f); }

static Board* mode_board() {
    Boards& B = save->boards;
    const int gm = MODE_OF[pmode];
    switch (gm) {
    case MARATHON: {
        const int sub = fval(0), g = fval(2);
        return sub == 0 ? &B.marathon[g] : sub == 2 ? &B.tower[g] : sub == 3 ? &B.cascade[g] : &B.zone[g];
    }
    case SPRINT: return fval(0) == 0 ? &B.sprint[fval(1)] : &B.sprintAttack[fval(1)];
    case DIG: return fval(0) == 0 ? &B.dig[fval(1)] : &B.digEfficiency[fval(1)];
    case ULTRA: return &B.ultra[fval(0)];
    case BLITZ: return &B.blitz[0];
    case COMBO: return &B.combo;
    case SURVIVAL: return &B.survival[fval(0)];
    case CLASSIC: return &B.classic[fval(0)];
    case MASTER: return &B.master[fval(0)];
    case DEATH: return &B.death[fval(0)];
    }
    return nullptr;
}

static bool mode_time() {
    const int gm = MODE_OF[pmode];
    return gm == SPRINT || (gm == DIG && fval(0) == 0) || gm == SURVIVAL || gm == MASTER || gm == DEATH;
}

static void options_enter(int m) {
    pmode = m;
    mode_options_fix();
    mode_rows();
    list_begin(nrows, 0, 5);
    optStartY = 24;
    if (nrows < 7)
        optStartY += ((7 - nrows) * 8) & ~0xf;
    onScore = onStart = false;
    if (nrows == 0) {
        onStart = true;
        onScore = mode_board() != nullptr;
    }
    desc_set("");
}

static void show_guide_then(int next);

static void mode_start() {
    const int gm = MODE_OF[pmode];
    Options o;
    o.mode = (Modes)gm;
    int goal = 0, level = 0, sub = 0, height = 0, mode = 0;
    bool training = false;
    switch (gm) {
    case MARATHON: {
        static const int G[4] = {150, 200, 300, 0};
        sub = fval(0);
        level = 1 + fval(1);
        goal = G[fval(2)];
        mode = fval(2);
        break;
    }
    case SPRINT: {
        static const int G[3] = {20, 40, 100};
        sub = fval(0);
        goal = G[fval(1)];
        mode = fval(1);
        break;
    }
    case DIG: {
        static const int G[3] = {10, 20, 100};
        sub = fval(0);
        goal = G[fval(1)];
        mode = fval(1);
        break;
    }
    case ULTRA: {
        static const int G[3] = {3, 5, 10};
        goal = G[fval(0)] * 3600;
        mode = fval(0);
        break;
    }
    case BLITZ:
        goal = 2 * 3600;
        level = 1;
        break;
    case SURVIVAL:
        goal = 1 + fval(0);
        mode = fval(0);
        break;
    case CLASSIC:
        sub = fval(0);
        level = fval(1);
        if (sub)
            height = fval(2);
        break;
    case MASTER:
    case DEATH:
        sub = fval(0);
        break;
    case ZEN:
        sub = fval(0);
        break;
    case BATTLE: {
        static const int PPS100[5] = {60, 150, 400, 1000, 10000};
        botThinkingSpeed = 12;
        botSleepDuration = (int)(100 * 60 / PPS100[fval(0)]);
        botStepMax = 10;
        mode = fval(0) + 1;
        goal = 250;
        break;
    }
    case TRAINING:
        level = fval(0);
        training = fval(1);
        break;
    }
    if (gm == CLASSIC) {
        o.rotationSystem = NRS;
        o.randomizer = RANDOM;
    } else {
        o.rotationSystem = save->settings.rotationSystem;
        o.randomizer = save->settings.randomizer >= 0 && save->settings.randomizer <= 2 ? save->settings.randomizer
                                                                                     : BAG_7;
    }
    o.goal = goal;
    o.level = level;
    o.bigMode = save->settings.big;
    o.subMode = sub;
    o.trainingMode = training;
    o.bTypeHeight = height;
    proMode = save->settings.proMode;
    V.demo = false;
    game_start(o, (int)randNext(), mode);
    save_write(*save);
    if (!save->seenGuide) {
        show_guide_then(SC_GAME);
        return;
    }
    scene_go(SC_GAME);
}

static void options_tick() {
    list_tick();
    desc_tick();
    mode_rows();
    L.n = nrows;
    Board* board = mode_board();
    if (hit(K_BACK)) {
        if (!(onScore || onStart) || nrows == 0) {
            scene_go(SC_MODES);
            return;
        }
        if (onStart)
            onStart = false;
        if (onScore) {
            onScore = false;
            L.movingDir = -1;
            L.start = 0;
        }
        if (nrows && !rows[L.sel].selectable)
            L.sel = 0;
    }
    if (!(onScore || onStart) && nrows) {
        const int d = list_lr();
        if (d && rows[L.sel].selectable) {
            const int f = prow_field[L.sel];
            const int v = fsel(f) + d;
            if (v >= 0 && v < FIELDS[pmode][f].n)
                fsel(f) = (int8_t)v;
            mode_rows();
            L.n = nrows;
            board = mode_board();
        }
    }
    const int prev = L.start;
    if (hit(K_UP)) {
        L.movingDir = -1;
        if ((onScore || onStart) && nrows) {
            onScore = onStart = false;
            L.sel = nrows;
            do
                L.sel--;
            while (L.sel > 0 && !rows[L.sel].selectable);
        } else if (L.sel > 0) {
            int s = L.sel;
            do
                s--;
            while (s > 0 && !rows[s].selectable);
            if (rows[s].selectable)
                L.sel = s;
        }
        if (L.sel == nrows - 1)
            L.start = imax(0, L.sel - L.max);
        else if (L.sel < L.start + 1)
            L.start = imax(L.start - 1, 0);
    }
    if (hit(K_DOWN) && !onScore) {
        L.movingDir = 1;
        bool found = false;
        int s = L.sel;
        while (s < nrows - 1) {
            s++;
            if (rows[s].selectable) {
                found = true;
                L.sel = s;
                break;
            }
        }
        if (!found) {
            if (board)
                onScore = true;
            onStart = true;
        }
        if (L.sel == 0)
            L.start = 0;
        else if (L.sel > L.start + L.max)
            L.start++;
    }
    if (prev != L.start) {
        L.moving = true;
        L.movingTimer = 0;
    }
    if (hit(K_OK)) {
        if (!onScore && board) {
            onScore = true;
            onStart = true;
        } else if (!onStart) {
            onStart = true;
        } else {
            mode_start();
            return;
        }
    }
    if (onScore || onStart)
        desc_set("");
    else if (nrows) {
        // the option's own description (getDescription(mode, element, option))
        const char* d = "";
        const char* lab = rows[L.sel].label;
        const char* opt = rows[L.sel].value;
        const int gm = MODE_OF[pmode];
        if (!strcmp(lab, "Level"))
            d = gm == TRAINING ? "Starting Level. (Level 0 turns off gravity)" : "Starting Level.";
        else if (!strcmp(lab, "Lines"))
            d = gm == MARATHON ? "How many lines to clear before the game ends." : "Goal lines.";
        else if (!strcmp(lab, "Height"))
            d = "How high the starting garbage lines are.";
        else if (!strcmp(lab, "Finesse Training"))
            d = "Forces you to play with perfect finesse, showing the correct move when you make a mistake.";
        else if (!strcmp(lab, "Difficulty") && gm == SURVIVAL)
            d = "How often garbage lines rise from the bottom.";
        else if (!strcmp(lab, "Type") || !strcmp(lab, "Rules")) {
            static const struct {
                uint8_t gm;
                const char *o, *t;
            } T[] = {
                {MARATHON, "Normal", "The traditional marathon experience."},
                {MARATHON, "Zone",
                 "Clearing lines charges the Zone meter. Activate Zone to slow time and clear as many times as you can."},
                {MARATHON, "Tower", "Build as high as possible leaving no empty space."},
                {MARATHON, "Cascade",
                 "After a line clear, disconnected blocks fall and can clear more lines. Chain clears to score more "
                 "points."},
                {SPRINT, "Normal", "Reach the goal by clearing lines."},
                {SPRINT, "Attack", "Reach the goal by sending garbage."},
                {DIG, "Normal", "Clear the garbage lines as fast as possible."},
                {DIG, "Efficiency", "Clear the garbage lines using as few pieces as possible."},
                {CLASSIC, "A-TYPE", "Score as much as possible while the game gets faster and faster."},
                {MASTER, "Normal", "Mechanics that mirror the other normal modes."},
                {MASTER, "Classic", "Classic mechanics for Grandmaster fanatics."},
            };
            for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++)
                if (T[i].gm == gm && !strcmp(T[i].o, opt))
                    d = T[i].t;
        }
        desc_set(d);
    }
}

static void board_value(const Entry& e, char* out) {
    char* p = out;
    const int gm = MODE_OF[pmode];
    if (gm == MASTER && e.value > 0) {
        const char* g = GameInfo::masterGrades[e.grade < 0 ? 0 : e.grade > 32 ? 32 : e.grade];
        strcpy(p, g);
        p += strlen(p);
        *p++ = ' ';
        *p = 0;
    }
    if (mode_time())
        time_string(p, e.value, false);
    else
        put_int(p, e.value);
}

static void options_draw() {
    falling_draw(true);
    path_draw("Play", MODE_NAMES[pmode]);
    Board* board = mode_board();
    const int gm = MODE_OF[pmode];
    if (!onScore) {
        option_rows_draw(rows, nrows, optStartY, !onStart);
        if (board)
            arrow_draw(112, (L.max + 2) * 16 + optStartY - 48, true);
    } else if (board) {
        const bool death = gm == DEATH;
        for (int i = 0; i < 5; i++) {
            const int y = optStartY + 8 * i;
            const Entry& e = board->e[i];
            char b[24];
            char* p = put_int(b, i + 1);
            *p++ = '.';
            *p++ = ' ';
            memcpy(p, e.name, 8);
            p[8] = 0;
            t_var(24 - (death ? 4 : 0), y, b, P_TEXT);
            char v[32];
            board_value(e, v);
            const int right = 26 * 8 + (death ? 8 : 0);
            const int x = right - t_width(v);
            t_var(x, y, v, P_TEXT);
            if (death && e.value > 0) {
                // the grade and level reached, small, left of the time
                const int g = e.grade & 0xf;
                char s[24];
                strcpy(s, GameInfo::deathGrades[g > 13 ? 13 : g]);
                strcat(s, " ");
                if (e.grade >= 16)
                    put_int(s + strlen(s), imin((e.grade >> 4) - 1, 1300));
                else
                    strcat(s, "?");
                strcat(s, "L");
                const int sx = SX(x - 4) - 8 * (int)strlen(s);
                t_small(sx, SY(y + 2), s, small_col(), small_col());
            }
            if (e.pro)
                g_tile(right + 4, y, res(R_SPRITE49), P_TEXT, 0);
        }
        // the options chosen, top right (the level left out but in Classic's B-TYPE)
        int k = 0;
        for (int r = 0; r < nrows; r++) {
            if (!strcmp(rows[r].label, "Level") && !(gm == CLASSIC && fval(0)))
                continue;
            t_var(30 * 8 - 4 - 13 - t_width(rows[r].value), 4 + 8 * k, rows[r].value, P_SUB);
            k++;
        }
    }
    if (onScore || !board) {
        const int w = t_width("START");
        t_var((240 - w) / 2, 132, "START", P_TEXT);
        if (onScore || onStart) {
            const int off = cursor_offset();
            for (int c = 0; c < 2; c++)
                menu_cursor(120 - ((w + 8) / 2 + off + 4) * (c ? -1 : 1) - 10 + 2 * c, 132 - 5);
        }
    }
    desc_draw();
    hints_draw();
}

// ---- the title (TitleScene) ----
static int titleFloat, flashTimer, demoTimer;
static Pal titlePal;

static void title_enter() {
    const uint8_t* p = res(R_TITLE_PAL);
    memset(&titlePal, 0, sizeof titlePal);
    for (int i = 1; i < 16; i++)
        titlePal.c[i] = c565((uint16_t)(p[2 * i] | p[2 * i + 1] << 8));
    flashTimer = 0;
    demoTimer = 0;
}

static void title_tick() {
    titleFloat = (titleFloat + 3) % 512;
    if (++flashTimer > 47)
        flashTimer = 0;
    falling_tick();
    if (keys.hit & ~K_HOME) {
        scene_go(SC_MENU);
        return;
    }
    if (++demoTimer >= 600) {
        demoTimer = 0;
        V.demo = true;
        botThinkingSpeed = 6;
        botSleepDuration = 5;
        botStepMax = 1;
        proMode = false;
        Options o;
        game_start(o, (int)randNext(), 0);
        scene_go(SC_GAME);
    }
}

static void title_draw() {
    falling_draw(false);
    int off = (isin(titleFloat << 7) * 3) >> 12;
    if (off == 3)
        off = 2;
    for (int i = 0; i < 2; i++)
        g_affine(120 - 64 + 128 * i - 64, 24 + off, res(R_TITLE1 + i), 8, 64, 32, titlePal, 0, 128, 0, 0, 128, true);
    t_var(13 + 2, 152, "v4.2.0", P_TEXT);
    if (flashTimer < 24) {
        const int w0 = t_width("Press Any"), w = w0 + t_width("Button") + 6;
        t_var((240 - w) / 2, 112, "Press Any", P_TEXT);
        t_var((240 - w) / 2 + w0 + 6, 112, "Button", P_TEXT);
    }
}

// ---- the main menu, the modes, the settings (SimpleListScene) ----
static const char* const MENU_ITEMS[] = {"Play", "Settings", "Stats", "How to play", "Credits", "Quit"};
static const char* const SETTINGS_ITEMS[] = {"Graphics", "Handling", "Gameplay"};
bool app_quit;

static void menu_tick() {
    list_tick();
    falling_tick();
    if (hit(K_OK)) {
        menuSel = L.sel;
        switch (L.sel) {
        case 0: scene_go(SC_MODES); break;
        case 1: scene_go(SC_SETTINGS); break;
        case 2: scene_go(SC_STATS); break;
        case 3: show_guide_then(SC_MENU); break;
        case 4: scene_go(SC_CREDITS); break;
        case 5: app_quit = true; break;
        }
        return;
    }
    if (hit(K_BACK)) {
        menuSel = L.sel;
        scene_go(SC_TITLE);
        return;
    }
    list_control(nullptr);
}

static void modes_tick() {
    list_tick();
    desc_tick();
    falling_tick();
    if (hit(K_OK)) {
        modesSel = L.sel;
        options_enter(L.sel);
        scene_go(SC_OPTIONS);
        return;
    }
    if (hit(K_BACK)) {
        modesSel = L.sel;
        scene_go(SC_MENU);
        return;
    }
    list_control(nullptr);
    desc_set(MODE_DESC[L.sel]);
}

static void settings_tick() {
    list_tick();
    falling_tick();
    if (hit(K_OK)) {
        settingsSel = L.sel;
        setlist_enter(L.sel);
        scene = SC_SETLIST;
        frames = 0;
        return;
    }
    if (hit(K_BACK)) {
        settingsSel = L.sel;
        scene_go(SC_MENU);
        return;
    }
    list_control(nullptr);
}

// ---- how to play (the first game shows it too) ----
static int guideNext;

static void show_guide_then(int next) {
    guideNext = next;
    scene_go(SC_HELP);
}

static void help_tick() {
    falling_tick();
    if (hit(K_OK) || hit(K_BACK)) {
        save->seenGuide = 1;
        save_write(*save);
        scene_go(guideNext);
    }
}

static void help_draw() {
    falling_draw(true);
    path_draw("How to play", nullptr);
    ui_text_center(22, "Fill rows to clear them.", P_TEXT);
    static const char* const K[][2] = {
        {"Move", "left right"},     {"Soft drop", "down"},       {"Hard drop", "up"},
        {"Rotate", "OK  9"},        {"Rotate left", "toolbox  7"}, {"Rotate twice", "x,n,t  3"},
        {"Hold", "backspace  1"},   {"Zone", "var  5"},           {"Pause", "Back"},
    };
    for (int i = 0; i < 9; i++) {
        const int y = 38 + 11 * i;
        t_var(24, y, K[i][0], P_SUB);
        t_right(26 * 8, y, K[i][1], P_TEXT);
    }
    const uint16_t c = small_col();
    t_small(SCREEN_W - 4 - 8 * (guideNext == SC_GAME ? 9 : 10), 216, guideNext == SC_GAME ? "Start: OK" : "Back: OK", c,
            c);
}

// ---- credits ----
static void credits_tick() {
    falling_tick();
    if (hit(K_OK) || hit(K_BACK))
        scene_go(SC_MENU);
}

static void credits_draw() {
    falling_draw(true);
    path_draw("Credits", nullptr);
    ui_text_center(24, "Apotris", P_TEXT);
    ui_text_center(36, "A game by akouzoukos", P_SUB);
    ui_text_center(46, "AGPL-3.0", P_SUB);
    ui_text_center(62, "Code Contributors:", P_TEXT);
    ui_text_center(74, "Toolchain by Sarah Truffle", P_SUB);
    ui_text_center(84, "BARS, SDRS by CreeperCraft", P_SUB);
    ui_text_center(94, "Tower Mode by Alexis_Moroz", P_SUB);
    ui_text_center(112, "Made as part of NumPlay.", P_TEXT);
    ui_text_center(124, "Not affiliated", P_SUB);
    ui_text_center(134, "with akouzoukos.", P_SUB);
}

// ---- pause and results ----
static bool statsShown;

// showModeText: the mode and its options, right-aligned at the top right
static void mode_text_draw() {
    const int gm = game->gameMode;
    if (gm < 1 || gm > 13)
        return;
    static const char* const MODES[] = {"Marathon", "Sprint",   "Dig",    "Battle",   "Ultra", "Blitz", "Combo",
                                        "Survival", "Classic", "Master", "Training", "Zen",   "Death"};
    static const char* const OPTS[13][5] = {
        {"150", "200", "300", "Endless"}, {"20", "40", "100"}, {"10", "20", "100"},
        {"EASY", "MEDIUM", "HARD", "V.HARD", "INSANE"}, {"3", "5", "10"}, {""}, {""}, {"EASY", "MEDIUM", "HARD"},
        {"", ""}, {"Normal", "Classic"}, {""}, {""}, {"Normal", "Classic"}};
    const int right = 227 - 4;
    int y = 8;
    auto line = [&](const char* s) {
        if (!s || !s[0])
            return;
        t_right(right, y, s, P_SUB);
        y += 8;
    };
    line(MODES[gm - 1]);
    const int m = V.mode;
    const char* s = "";
    if (gm == TRAINING)
        s = game->trainingMode ? "Finesse" : "";
    else if (gm == BATTLE)
        s = m >= 1 && m <= 5 ? OPTS[gm - 1][m - 1] : "";
    else if (gm != CLASSIC && gm != MASTER)
        s = m >= 0 && m < 5 ? OPTS[gm - 1][m] : "";
    else if (gm == MASTER)
        s = OPTS[gm - 1][game->subMode & 1];
    line(s);
    char b[16] = "";
    s = "";
    if (game->subMode) {
        if (gm == MARATHON || gm == ZEN)
            s = game->subMode == 3 ? "Cascade" : game->subMode == 2 ? "Tower" : "Zone";
        else if (gm == SPRINT)
            s = "Attack";
        else if (gm == DIG)
            s = "Efficiency";
        else if (gm == CLASSIC) {
            s = "B-Type";
            char* p = put_int(b, V.initialLevel);
            *p++ = '-';
            put_int(p, game->bTypeHeight);
        }
    } else if (gm == CLASSIC) {
        s = "A-Type";
    }
    line(s);
    line(b);
    if (game->pawn.big)
        line("BIG");
    const bool classicRules = gm == CLASSIC || ((gm == MASTER || gm == DEATH) && game->subMode);
    if (game->rotationSystem != SRS && !classicRules) {
        static const char* const RS[5] = {"SRS", "NRS", "ARS", "BARS", "SDRS"};
        line(RS[game->rotationSystem < 5 ? game->rotationSystem : 0]);
    }
    if (game->randomizer != BAG_7 && !classicRules)
        line(game->randomizer == BAG_35 ? "35-BAG" : "RANDOM");
}

// showStats: the small text at the top left
static void stats_draw(bool end) {
    const uint16_t c = small_col();
    int x = 4, y = SY(8);
    if (!statsShown) {
        t_small(x, y, "Press var", c, c);
        t_small(x, y + 11, "for Stats", c, c);
        return;
    }
    char b[40];
    auto line = [&](const char* label, long v, bool time) {
        char* p = b;
        strcpy(p, label);
        p += strlen(p);
        if (time)
            time_string(p, (int)v, false);
        else
            put_int(p, v);
        t_small(x, y, b, c, c);
        y += 11;
    };
    const int g = game->gameMode;
    line("Time: ", V.gameSeconds, true);
    if (!proMode)
        line("IGT: ", game->inGameTimer, true);
    if (g == MARATHON || g == BLITZ || g == CLASSIC) {
        if (g != BLITZ)
            line("Start Level: ", V.initialLevel, false);
        line("Final Level: ", game->level, false);
        line("Score: ", (long)game->score, false);
    } else if (g == ULTRA) {
        line("Score: ", (long)game->score, false);
    } else if (g == MASTER || g == DEATH) {
        line("Level: ", game->level, false);
    }
    if ((g == MARATHON || g == ZEN) && game->subMode == 2)
        line("Height: ", game->towerScrollCount + (game->lengthY - game->stackHeight), false);
    line("Lines: ", game->linesCleared, false);
    line("Pieces: ", game->pieceCounter, false);
    {
        const long t = V.gameSeconds;
        const long pps = t > 0 ? (long)game->pieceCounter * 100 * 10000 / (t * 167) : 0;
        char* p = b;
        strcpy(p, "PPS: ");
        p = put_int(p + 5, pps / 100);
        *p++ = '.';
        *p++ = (char)('0' + pps / 10 % 10);
        *p++ = (char)('0' + pps % 10);
        *p = 0;
        t_small(x, y, b, c, c);
        y += 11;
    }
    if (game->rotationSystem == SRS)
        line("Finesse: ", game->finesseFaults, false);
    if (y > 200)
        return;
    line("Singles: ", game->statTracker.clears[0], false);
    line("Doubles: ", game->statTracker.clears[1], false);
    line("Triples: ", game->statTracker.clears[2], false);
    line("Quads: ", game->statTracker.clears[3], false);
    if (g != CLASSIC) {
        line("T-Spins: ", game->statTracker.tspins, false);
        line("PCs: ", game->statTracker.perfectClears, false);
    }
    (void)end;
}

static void pause_draw_() {
    draw_backdrop_board(false, false);
    ui_text_center(32, "PAUSE!", P_TEXT);
    static const char* const O[3] = {"Resume", "Restart", "Quit"};
    const int off = cursor_offset();
    for (int k = 0; k < 3; k++) {
        const int w = t_width(O[k]);
        const int y = (10 + 2 * k) * 8;
        t_var(15 * 8 - w / 2, y, O[k], tpal(15 - (pause_selection() != k)));
        if (k == pause_selection())
            for (int c = 0; c < 2; c++)
                menu_cursor(120 - ((w + 8) / 2 + off + 4) * (c ? -1 : 1) - 8, y - 5);
    }
    mode_text_draw();
    stats_draw(false);
    const int h = pause_hold();
    if (h > 0) {
        // the zone meter fills while OK is held
        const int progress = imin(h * 12 / 60, 12);
        Pal p = P_BG[12];
        p.c[2] = c565(0x7fff);
        for (int i = 0; i < 12; i++)
            p.c[4 + i] = c565(i < progress ? 0x7fff : 0x0c63);
        g_tiles(13, 160 - 36, res(R_METER1), 4, 4, p, 0);
    }
}

static const char* place_name(int r) {
    static const char* const P[5] = {"1st", "2nd", "3rd", "4th", "5th"};
    return r >= 0 && r < 5 ? P[r] : "";
}

// showScore: the result over the board
static void score_draw(bool place = true) {
    const int gm = game->gameMode;
    char b[32];
    if (gm == BATTLE) {
        t_mono(11 * 8, 3 * 8, game->lost ? "YOU LOSE" : "YOU WIN!", P_TEXT);
        t_mono(10 * 8, 7 * 8, "Lines Sent", P_TEXT);
        put_int(b, game->linesSent);
        t_mono(14 * 8, 9 * 8, b, P_TEXT);
    } else if (gm == MASTER) {
        int grade = game->grade + game->coolCount + (int)game->creditGrade;
        if (grade > 32)
            grade = 32;
        const char* g = GameInfo::masterGrades[grade];
        if (g[0] == ' ')
            g++;
        strcpy(b, "Grade: ");
        strcat(b, g);
        if (game->won && game->level / 100 == 5)
            t_mono(13 * 8, 3 * 8, "TIME!", P_TEXT);
        else if (game->won && game->level == 999)
            t_mono(12 * 8, 3 * 8, "CLEAR!", P_TEXT);
        else
            t_mono(11 * 8, 3 * 8, "GAME OVER", P_TEXT);
        t_mono((15 - (int)strlen(b) / 2) * 8, 7 * 8, b, P_TEXT);
    } else if (gm == DEATH) {
        const int section = game->level / 100;
        if (game->won && (section == 5 || section == 10))
            t_mono(13 * 8, 3 * 8, "TIME!", P_TEXT);
        else if (game->won && game->level == 1300)
            t_mono(12 * 8, 3 * 8, "CLEAR!", P_TEXT);
        else
            t_mono(11 * 8, 3 * 8, "GAME OVER", P_TEXT);
        const int grade = imax(section - game->regretCount, 0);
        if (grade > 0 && grade <= 13) {
            strcpy(b, "Grade: S");
            put_int(b + 8, grade);
            t_mono((15 - (int)strlen(b) / 2) * 8, 7 * 8, b, P_TEXT);
        }
    } else if (gm == MARATHON || game->lost || gm >= ULTRA || (gm == DIG && game->subMode == 1)) {
        b[0] = 0;
        if (gm == DIG) {
            if (game->subMode == 1)
                put_int(b, game->pieceCounter);
        } else if (gm == ZEN && game->subMode == 2) {
            put_int(b, game->towerScrollCount + (game->lengthY - game->stackHeight));
        } else if (gm != COMBO) {
            put_int(b, (long)game->score);
        } else {
            put_int(b, game->statTracker.maxCombo);
        }
        if (game->lost)
            t_mono(11 * 8, 3 * 8, "GAME OVER", P_TEXT);
        else if (gm != ULTRA && gm != BLITZ)
            t_mono(12 * 8, 3 * 8, "CLEAR!", P_TEXT);
        else
            t_mono(13 * 8, 3 * 8, "TIME!", P_TEXT);
        if (gm == MARATHON || gm == ULTRA || gm == BLITZ || gm == COMBO || gm == DIG || gm == CLASSIC)
            t_mono((15 - (int)strlen(b) / 2) * 8, 7 * 8, b, P_TEXT);
        else if (gm == SURVIVAL) {
            time_string(b, V.gameSeconds, false);
            t_mono(11 * 8, 7 * 8, b, P_TEXT);
        }
    } else {
        t_mono(12 * 8, 3 * 8, "CLEAR!", P_TEXT);
        time_string(b, V.gameSeconds, false);
        t_mono(11 * 8, 7 * 8, b, P_TEXT);
    }
    const int r = end_record();
    const bool shown = place && r != -1 && gm != BATTLE && (game->won || gm == MARATHON || gm >= ULTRA);
    if (shown) {
        strcpy(b, place_name(r));
        strcat(b, " Place");
        t_var(15 * 8 - t_width(b) / 2, 5 * 8, b, P_TEXT);
    }
}

static void end_draw_() {
    draw_backdrop_board(false, false);
    score_draw();
    static const char* const O[3][2] = {{"Play", "Again"}, {"Change", "Options"}, {"Main", "Menu"}};
    const int sel = end_sel();
    for (int k = 0; k < 3; k++) {
        const Pal& p = tpal(14 + (sel == k));
        t_var(12 * 8, (11 + 3 * k) * 8, O[k][0], p);
        t_var(14 * 8, (11 + 3 * k + 1) * 8, O[k][1], p);
    }
    const int off = cursor_offset();
    menu_cursor(120 - (20 + off + 4) - 16, (11 + sel * 3) * 8 - 5);
    mode_text_draw();
    stats_draw(true);
}

// nameInput: the record's name, letter by letter, then DONE
static void name_draw_() {
    draw_backdrop_board(false, false);
    score_draw(false);
    const int gm = game->gameMode;
    if (end_record() == 0 && gm != BATTLE && (game->won || gm == MARATHON || gm >= BLITZ))
        t_mono(10 * 8, 5 * 8, "New Record", P_TEXT);
    t_mono(11 * 8, 12 * 8, "Name: ", P_TEXT);
    char n[9];
    memcpy(n, name_text(), 9);
    if (!name_on_done() && name_blink())
        n[name_pos()] = '_';
    t_mono(13 * 8, 14 * 8, n, P_TEXT);
    t_mono(14 * 8, 16 * 8, "DONE", P_TEXT);
    if (name_on_done()) {
        const int off = cursor_offset();
        for (int c = 0; c < 2; c++)
            menu_cursor(16 * 8 - ((32 + 8) / 2 + off + 4) * (c ? -1 : 1) - 10, 16 * 8 - 5);
    }
    const uint16_t col = small_col();
    t_small(4, 196, "Letter:", col, col);
    t_small(4, 207, "up down", col, col);
    t_small(4, 224, "Erase: Back", col, col);
    t_small(SCREEN_W - 4 - 8 * 8, 224, "Next: OK", col, col);
}

// ---- scenes ----
void scene_go(int id) {
    const int prev = scene;
    scene = id;
    frames = 0;
    switch (id) {
    case SC_TITLE:
        title_enter();
        apply_palettes();
        break;
    case SC_MENU:
        list_begin(6, prev == SC_TITLE ? 0 : menuSel, 4);
        apply_palettes();
        break;
    case SC_MODES:
        list_begin(13, modesSel, 4);
        desc_set(MODE_DESC[L.sel]);
        apply_palettes();
        break;
    case SC_OPTIONS:
        if (prev == SC_END)
            options_enter(pmode);
        apply_palettes();
        break;
    case SC_SETTINGS:
        list_begin(3, settingsSel, 4);
        apply_palettes();
        break;
    case SC_STATS:
        setlist_enter(PG_STATS);
        scene = SC_SETLIST;
        break;
    case SC_PAUSE:
        V.paused = true;
        statsShown = false;
        pause_reset();
        break;
    case SC_END:
        statsShown = false;
        break;
    case SC_NAME:
        name_begin();
        break;
    case SC_GAME:
        V.paused = false;
        break;
    }
}

void app_tick() {
    cursorFloat = (cursorFloat + 6) % 512;
    frames++;
    switch (scene) {
    case SC_TITLE: title_tick(); break;
    case SC_MENU: menu_tick(); break;
    case SC_MODES: modes_tick(); break;
    case SC_OPTIONS: falling_tick(); options_tick(); break;
    case SC_SETTINGS: settings_tick(); break;
    case SC_SETLIST:
        if (!previewOn)
            falling_tick();
        setlist_tick();
        break;
    case SC_HELP: help_tick(); break;
    case SC_CREDITS: credits_tick(); break;
    case SC_GAME: game_tick(); break;
    case SC_PAUSE:
        if (hit(K_ZONE))
            statsShown = !statsShown;
        pause_tick();
        break;
    case SC_END:
        if (hit(K_ZONE))
            statsShown = !statsShown;
        end_tick();
        break;
    case SC_NAME: name_tick(); break;
    }
}

void app_draw() {
    switch (scene) {
    case SC_TITLE: title_draw(); break;
    case SC_MENU:
        falling_draw(true);
        simple_draw(MENU_ITEMS, 40);
        hints_draw();
        break;
    case SC_MODES:
        falling_draw(true);
        path_draw("Play", nullptr);
        simple_draw(MODE_NAMES, 40);
        desc_draw();
        hints_draw();
        break;
    case SC_OPTIONS: options_draw(); break;
    case SC_SETTINGS:
        falling_draw(true);
        path_draw("Settings", nullptr);
        simple_draw(SETTINGS_ITEMS, 40);
        hints_draw();
        break;
    case SC_SETLIST: setlist_draw(); break;
    case SC_HELP: help_draw(); break;
    case SC_CREDITS: credits_draw(); break;
    case SC_GAME: game_draw(); break;
    case SC_PAUSE: pause_draw_(); break;
    case SC_END: end_draw_(); break;
    case SC_NAME: name_draw_(); break;
    }
}
