// Apotris's game screen (game.cpp: showBackground, drawGrid, showPawn, showShadow, showHold, showQueue,
// showBar, showAttackBar, showPlaceEffect, showText, showClearText), drawn a strip at a time
#include <string.h>
#include <stdlib.h>
#include "ui.h"
#include "engine/tetromino.hpp"

using namespace BlockEngine;

enum { FX = 80, FY = 0, HX = 40, HY = 80, QX = 173, QY = 12, GLOW = 12 };

static bool zone_on() { return game && game->zoneTimer; }
static const uint16_t EDGES[16] = {0,      0x080f, 0x0410, 0x0c16, 0x0010, 0x0816, 0x0011, 0x0817,
                                   0x000f, 0x0012, 0x0416, 0x0418, 0x0016, 0x0018, 0x0017, 0x0019};
static const uint8_t QUEUE_LEN[5] = {32, 42, 60, 78, 96};

void view_reset() { memset(&V, 0, sizeof V); }

// ---- numbers ----
char* put_int(char* p, long v) {
    char t[12];
    int n = 0;
    bool neg = v < 0;
    unsigned long u = neg ? (unsigned long)-v : (unsigned long)v;
    do {
        t[n++] = (char)('0' + u % 10);
        u /= 10;
    } while (u);
    if (neg)
        *p++ = '-';
    while (n)
        *p++ = t[--n];
    *p = 0;
    return p;
}
static char* put2(char* p, int v) {
    *p++ = (char)('0' + v / 10 % 10);
    *p++ = (char)('0' + v % 10);
    *p = 0;
    return p;
}

// timeToString: minutes, seconds and hundredths the way the GBA counts them (0.0167 s a frame)
void time_string(char* out, int frames, bool small) {
    if (frames < 0)
        frames = 0;
    int t = (int)((long long)frames * 167 / 10000);
    int millis = (int)((long long)frames * 167 / 100 % 100);
    char* p = put2(out, t / 60 > 99 ? 99 : t / 60);
    *p++ = ':';
    p = put2(p, t % 60);
    if (!small) {
        *p++ = '.';
        put2(p, millis);
    }
}

// ---- effects ----
void float_add(const char* s) {
    if (V.nfloats == 6) {
        memmove(&V.floats[0], &V.floats[1], sizeof(FloatText) * 5);
        V.nfloats--;
    }
    FloatText& f = V.floats[V.nfloats++];
    strncpy(f.text, s, sizeof f.text - 1);
    f.text[sizeof f.text - 1] = 0;
    f.timer = 0;
}

static int isqrt(int v) {
    int r = 0;
    while ((r + 1) * (r + 1) <= v)
        r++;
    return r;
}

void glow_drop(const Drop& d0) {
    Drop d = d0;
    if (game->pawn.big) {
        d.startY *= 2;
        d.endY *= 2;
        d.startX *= 2;
        d.endX *= 2;
    }
    for (int i = 0; i < d.endY && i < 20; i++)
        for (int j = d.startX; j < d.endX; j++)
            if (i >= 0 && j >= 0 && j < 10)
                V.glow[i][j] = GLOW;
    if (game->comboCounter >= 0 || game->zoneTimer) {
        int xc = (d.endX - d.startX) / 2 + d.startX;
        for (int i = 0; i < 20; i++)
            for (int j = 0; j < 10; j++) {
                int ax = abs(xc - j), ay = abs(d.endY - i);
                int v = GLOW + (game->previousClear.isTSpin ? ax + ay : isqrt(ax * ax + ay * ay));
                V.glow[i][j] = (uint8_t)(v > 255 ? 255 : v);
            }
        if (game->previousClear.isBackToBack == 1 && V.neffects < 4)
            V.effects[V.neffects++] = Effect{0, GLOW, 1 + (game->previousClear.isTSpin != 0), xc, d.endY};
    }
}

void place_add(const Drop& d) {
    if (V.nplace >= 3 || !save->settings.placeEffect || game->pawn.big)
        return;
    PlaceFx& p = V.place[V.nplace++];
    p.x = (FX / 8 + d.x) * 8 - 16 - 32;
    p.y = (FY / 8 + d.y) * 8 - 16;
    p.dx = d.dx;
    p.dy = d.dy;
    p.piece = d.piece;
    p.rotation = d.rotation;
    p.rotating = d.rotating * (game->gameMode != CLASSIC);
    p.timer = 12;
}

// what runs every frame: glow, effects, shake, peek, floating texts (drawGrid, screenShake, checkPeek)
static uint8_t gridBank[22][10];

void view_board_tick() {
    const Settings& st = save->settings;
    // effects
    for (int k = 0; k < V.neffects;) {
        Effect& e = V.effects[k];
        if (st.effects && e.timer < e.duration) {
            switch (e.type) {
            case 0:
                if (e.timer % GLOW == 0)
                    memset(V.glow, GLOW, sizeof V.glow);
                break;
            case 1:
            case 2:
                if (e.timer == e.duration - 1)
                    for (int i = 0; i < 20; i++)
                        for (int j = 0; j < 10; j++)
                            if (V.glow[i][j] < GLOW) {
                                int ax = abs(e.x - j), ay = abs(e.y - i);
                                int v = GLOW + (e.type == 1 ? isqrt(ax * ax + ay * ay) : ax + ay);
                                V.glow[i][j] = (uint8_t)(v > 255 ? 255 : v);
                            }
                break;
            }
            e.timer++;
            k++;
        } else {
            V.effects[k] = V.effects[--V.neffects];
        }
    }
    // shake (GBA's kind)
    if (V.shake) {
        if (V.shake > 0)
            V.shake--;
        else
            V.shake++;
        V.shake = -V.shake;
    }
    const int pushMax = 4 * st.shake / 4;
    if (game->pushDir != 0) {
        if (abs(V.push) < pushMax)
            V.push += game->pushDir * (1 + (st.shake > 2));
    } else if (V.push > 0) {
        V.push--;
    } else if (V.push < 0) {
        V.push++;
    }
    // peek
    if (st.peek && !V.ended) {
        int goal = game->peek * 8 * 256;
        if (game->lost || game->won)
            goal = 0;
        const int speed = 200;
        if (V.peekValue != goal) {
            if (abs(V.peekValue - goal) < speed)
                V.peekValue = goal;
            else
                V.peekValue += speed * (V.peekValue < goal ? 1 : -1);
        }
        V.peek = (V.peekValue / 8) >> 8;
        V.peekShift = ((V.peekValue >> 8) & 7) * (1 + game->pawn.big);
    }
    // floating texts
    for (int k = 0; k < V.nfloats;) {
        if (++V.floats[k].timer > 100) {
            memmove(&V.floats[k], &V.floats[k + 1], sizeof(FloatText) * (V.nfloats - k - 1));
            V.nfloats--;
        } else {
            k++;
        }
    }
    // place effects
    for (int k = 0; k < V.nplace;) {
        if (--V.place[k].timer <= 0) {
            memmove(&V.place[k], &V.place[k + 1], sizeof(PlaceFx) * (V.nplace - k - 1));
            V.nplace--;
        } else {
            k++;
        }
    }
    if (V.attackAnim)
        V.attackAnim--;
    if (++V.attackFlash > 10)
        V.attackFlash = 0;
    // Zone's rainbow
    if ((game->gameMode == MARATHON && game->subMode) || (game->gameMode == ZEN && game->subMode == 1)) {
        if (V.gameSeconds % 2 == 0) {
            V.rainbow += V.rainbowUp ? 1 : -1;
            if (V.rainbow >= 63 || V.rainbow <= 0)
                V.rainbowUp = !V.rainbowUp;
        }
        if (game->zoneCharge != 32) {
            V.fullMeterTimer = 0;
        } else if (--V.fullMeterTimer <= 0) {
            V.fullMeterTimer = 5 * 60;
        }
    }
    // grid colours, glow fading (drawGrid)
    const int peekAmount = V.peek * (1 + game->pawn.big);
    for (int i = -2; i < 20; i++)
        for (int j = 0; j < 10; j++) {
            uint8_t& g = i >= 0 ? V.glow[i][j] : V.glow[0][0];
            int bank = 0;
            if (i < peekAmount) {
                if (i >= 0 && g > 0)
                    g--;
                bank = V.peekValue ? 15 : 0;
            } else if (i < 0 || g == 0 || !st.effects) {
                bank = 0;
            } else if (g > GLOW) {
                g--;
            } else {
                g--;
                bank = g >= GLOW * 3 / 4 ? 3 : g >= GLOW / 2 ? 2 : g >= GLOW / 4 ? 1 : 0;
            }
            if (bank != 15)
                bank += 4 * (st.lightMode && !zone_on());
            gridBank[i + 2][j] = (uint8_t)bank;
        }
}

// ---- palettes ----
static int classic_palette() {
    if (!game)
        return abs(save->seed) % 10;
    int m = game->gameMode;
    if ((m == MARATHON || m == BLITZ || m == CLASSIC) && game->level >= 0 && game->level < 255)
        return ((game->level - (m != CLASSIC)) % 10 + 10) % 10;
    return 0;
}


void apply_palettes() {
    Settings s = save->settings;
    if (zone_on()) {
        s.colors = 4;
        s.palette = 7;
        s.clearEffect = 2;
    }
    art_palettes(s, classic_palette());
    if (zone_on()) {
        uint16_t c = c565(s.lightMode ? 0x5ad6 : 0);
        for (int i = 0; i < 160; i++)
            g_grad[i] = c;
    } else {
        art_gradient(s.gradient, s.backgroundType, s.lightMode);
    }
}

// the frame's per-frame state
static int fskin;
static bool fedges;
static Pal pawnPal, shadowPal, boardPal0;
static uint8_t barCol[20 * 32];
static uint8_t holdBox[16 * 32];
static uint8_t queueBox[48 * 32];
static uint8_t pieceBig[6][16 * 32]; // hold and queue pieces for the skins drawn scaled
static int queueMax;

static inline void put_row(uint8_t* tile, int row, uint32_t v) {
    uint8_t* p = tile + row * 4;
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}
static inline uint32_t interior(int nib) {
    return nib ? 0x13000032u | (nib << 20) | (nib << 16) | (nib << 12) | (nib << 8) : 0x13000032u;
}
static inline uint32_t shoulder(int nib) { return nib ? 0x13300332u | (nib << 16) | (nib << 12) : 0x13300332u; }

// a bar of 160 rows: the texture's empty column, then each row's fill (0 none, 4 white, 5 flashing)
static void build_bar(const uint8_t* fill) {
    const uint8_t* tex = res(R_SPRITE8);
    memcpy(barCol, tex, 32);
    for (int i = 1; i < 19; i++)
        memcpy(barCol + i * 32, tex + 32, 32);
    memcpy(barCol + 19 * 32, tex + 6 * 32, 32);
    for (int y = 1; y < 159; y++) {
        int nib = fill[y];
        if (!nib)
            continue;
        uint32_t v = (y == 1 || y == 158) ? shoulder(nib) : interior(nib);
        put_row(barCol + (y >> 3) * 32, y & 7, v);
    }
}

static void build_progress(int current, int max) {
    if (max > 10000) {
        current /= 10;
        max /= 10;
    }
    if (max <= 0)
        max = 1;
    if (current < 0)
        current = 0;
    long px = (long)current * 158 / max;
    if (px > 158)
        px = 158;
    uint8_t fill[160] = {0};
    for (int y = 159 - (int)px; y < 159; y++)
        if (y >= 1)
            fill[y] = 4;
    build_bar(fill);
}

static void build_attack() {
    uint8_t zoneOf[160] = {0};
    int gp = 0, zone = 1;
    auto& q = game->garbageQueue;
    int k = 0;
    for (auto it = q.begin(); it != q.end() && gp < 158; ++it, k++, zone++) {
        int cnt = it->amount * 8;
        if (gp + cnt > 158)
            cnt = 158 - gp;
        for (int c = 0; c < cnt; c++)
            zoneOf[gp++] = (uint8_t)zone;
        if (k + 1 < q.size() && gp < 158)
            zoneOf[gp++] = 0;
    }
    uint8_t fill[160] = {0};
    for (int y = 1; y < 159; y++) {
        int z = zoneOf[159 - y];
        fill[y] = (uint8_t)(z == 0 ? 0 : z == 1 ? 5 : 4);
    }
    build_bar(fill);
}

// hold and queue backgrounds (drawFrameBackgrounds)
static void build_boxes() {
    int fb = save->settings.frameBackground;
    if (fb == 2) {
        memset(holdBox, 0, sizeof holdBox);
        memset(queueBox, 0, sizeof queueBox);
        return;
    }
    const uint8_t* src = res(fb == 0 ? R_SPRITE44 : R_SPRITE43);
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            const uint8_t* t = src;
            if (i == 0 && j == 0)
                t = src + 32;
            else if (i == 0 && j == 3)
                t = src + 64;
            else if (i == 3 && j == 0)
                t = src + 96;
            else if (i == 3 && j == 3)
                t = src + 128;
            memcpy(holdBox + (i * 4 + j) * 32, t, 32);
        }
    memset(queueBox, 0, sizeof queueBox);
    const int l = QUEUE_LEN[queueMax - 1];
    const int segs = l / 8;
    int rows = l % 8 - 2;
    if (rows < 0)
        rows = 0;
    for (int i = 0; i < segs; i++)
        for (int j = 0; j < 4; j++) {
            const uint8_t* t = src;
            if (i == 0 && j == 0)
                t = src + 32;
            else if (i == 0 && j == 3)
                t = src + 64;
            else if ((i == 3 || i == 11) && j == 0)
                t = src + 96;
            else if ((i == 3 || i == 11) && j == 3)
                t = src + 128;
            memcpy(queueBox + (i * 4 + j) * 32, t, 32);
        }
    if (segs < 12)
        for (int j = 0; j < 4; j++)
            memcpy(queueBox + (segs * 4 + j) * 32, src, rows * 4);
}

static int cur_skin() { return V.boneSkin ? V.boneSkin : save->settings.skin; }

// a whole piece in the skin, 4x4 tiles (setSkin's piece sprites)
static void build_piece(uint8_t* out, int piece) {
    memset(out, 0, 16 * 32);
    const uint16_t* shape = getShape(piece, 0, game->rotationSystem);
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            int n = shape[i * 4 + j];
            if (n)
                memcpy(out + (i * 4 + j) * 32, art_block(fskin, piece, n >> 4), 32);
        }
}

static bool mini_skin(int skin) { return skin < 7 || skin == 9 || skin == 10 || skin > 1000; }

static int max_queue() {
    int m = save->settings.maxQueue;
    if (game->gameMode == CLASSIC)
        m = 1;
    else if (game->gameMode == MASTER || game->gameMode == DEATH)
        m = m < 3 ? m : 3;
    return m < 1 ? 1 : m > 5 ? 5 : m;
}

// the rainbow of the Zone (rainbowPalette)
static void zone_tint(Pal& p, int fadeTo, bool light) {
    int n = (V.rainbow >> 3) + 24;
    uint16_t col = light ? (uint16_t)(n | (31 << 5) | (31 << 10)) : (uint16_t)(31 | (n << 5) | (n << 10));
    for (int k = 0; k < 4; k++) {
        uint16_t c = palette[0][1 + k];
        int r = (c & 31) * (col & 31) / 31, g = ((c >> 5) & 31) * ((col >> 5) & 31) / 31,
            b = ((c >> 10) & 31) * ((col >> 10) & 31) / 31;
        if (fadeTo) {
            r = r * (32 - fadeTo) / 32;
            g = g * (32 - fadeTo) / 32;
            b = b * (32 - fadeTo) / 32;
        }
        p.c[1 + k] = c565((uint16_t)(r | (g << 5) | (b << 10)));
    }
}

static void prepare() {
    const Settings& st = save->settings;
    fskin = cur_skin();
    fedges = st.edges && !V.boneSkin;
    queueMax = max_queue();
    const int n = game->activePiece >= 0 ? game->activePiece : 0;
    int blend = 0;
    if (game->maxLockTimer > 1) {
        blend = 16 - (game->lockTimer * 16) / game->maxLockTimer;
        if (blend < 0)
            blend = 0;
    }
    art_piece_pal(pawnPal, n, blend, false);
    const bool bld = st.shadow == 3 || st.shadow == 7;
    art_piece_pal(shadowPal, n, 14 * bld, st.shadow == 7);
    boardPal0 = P_BG[0];
    if (zone_on() && !V.flashTimer) {
        zone_tint(boardPal0, 10, st.lightMode);
        zone_tint(pawnPal, 0, st.lightMode);
        zone_tint(shadowPal, 0, st.lightMode);
    } else if (zone_on()) {
        pawnPal = P_BG[0];
        shadowPal = P_BG[0];
    }
    // bars
    if (game->gameMode == BATTLE) {
        build_attack();
    } else if (game->goal != 0 && !zone_on() && !(game->gameMode == ZEN && game->subMode == 2)) {
        int cur = 0;
        int gm = game->gameMode;
        if (gm == MARATHON && game->subMode == 2)
            cur = game->towerScrollCount + (game->lengthY - game->stackHeight);
        else if (gm == DIG)
            cur = game->garbageCleared;
        else if (gm == ULTRA || gm == BLITZ)
            cur = game->timer;
        else if (gm == SPRINT && game->subMode)
            cur = game->linesSent;
        else if (gm != SURVIVAL)
            cur = game->linesCleared;
        build_progress(cur, game->goal);
    }
    build_boxes();
    if (!mini_skin(fskin)) {
        if (game->held >= 0)
            build_piece(pieceBig[0], game->held);
        for (int k = 0; k < queueMax && k < game->queue.size(); k++)
            build_piece(pieceBig[1 + k], game->queue.array[k]);
    }
    // the progress bar's flash, the attack bar's red
    if (game->gameMode == BATTLE) {
        bool flashOn = V.attackFlash < 5;
        P_FRAMEOBJ.c[4] = c565(0x7fff);
        P_FRAMEOBJ.c[5] = c565(flashOn ? 0x7fff : 0x001f);
    }
}

// ---- drawing ----
static inline bool show_frame() { return !zone_on(); }

static void cell_tile(int gx, int gy, const uint8_t* t, const Pal& p, int flags, bool big) {
    if (big)
        g_affine(gx, gy, t, 1, 8, 8, p, flags, 128, 0, 0, 128, true);
    else
        g_tiles(gx, gy, t, 1, 1, p, flags);
}

static void draw_grid(int ox, int oy) {
    const int setting = save->settings.grid;
    static const int8_t GRID[8] = {R_SPRITE3, R_SPRITE10, R_SPRITE17, R_SPRITE22, R_SPRITE23, R_SPRITE24, R_SPRITE47, -1};
    const int y0 = g_strip_y0(), y1 = y0 + g_strip_h();
    const int id = setting >= 0 && setting < 8 ? GRID[setting] : R_SPRITE3;
    for (int i = -2; i < 20; i++) {
        int gy = FY + i * 8 + oy;
        if (SY(gy + 8) <= y0 || SY(gy) >= y1)
            continue;
        for (int j = 0; j < 10; j++) {
            int bank = gridBank[i + 2][j];
            if (id < 0) {
                // no grid: the board's own colour
                Pal p = {};
                p.c[1] = P_BG[bank].c[5];
                g_fill_blend(FX + j * 8 + ox, gy, 8, 8, p.c[1]);
            } else {
                g_tiles(FX + j * 8 + ox, gy, res(id), 1, 1, P_BG[bank], T_BLEND);
            }
        }
    }
}

static const uint8_t* clear_tile() {
    switch (zone_on() ? 2 : save->settings.clearEffect) {
    case 0: return res(R_SPRITE4);
    case 1: return res(R_SPRITE25);
    default: return res(R_SPRITE26);
    }
}

static inline int cell_at(int i, int j) {
    if (i < 0 || i >= 40 || j < 0 || j >= 10)
        return 0;
    if (game->disappearTimers[i][j] == 1)
        return 0;
    return game->board[i][j];
}

static void draw_board(int ox, int oy) {
    const bool big = game->pawn.big;
    const int y0 = g_strip_y0(), y1 = y0 + g_strip_h();
    const uint8_t* lines = res(R_SPRITE13);
    const uint8_t* clr = clear_tile();
    const int light = save->settings.lightMode;
    const Pal& edgePal = P_BG[light];
    for (int y = -1; y < 20; y++) {
        int gy = FY + y * 8 + oy;
        if (SY(gy + 8) <= y0 || SY(gy) >= y1 || gy + 8 <= FY + oy)
            continue;
        int i = (big ? y + 20 - 2 * V.peek : y + 20 - V.peek) - V.endOff;
        int bi = big ? i / 2 : i;
        if (bi < 0 || bi >= 40 || (big && i < 0))
            continue;
        bool before = false, after = false;
        if (game->clearLock) {
            int prev = big ? (i - 1) / 2 : bi - 1;
            int next = big ? (i + 1) / 2 : bi + 1;
            before = prev >= 0 && game->lineClearArray[prev];
            after = next < 40 && game->lineClearArray[next];
        }
        for (int x = 0; x < 10; x++) {
            int bj = big ? x / 2 : x;
            int gx = FX + x * 8 + ox;
            int b = game->board[bi][bj];
            if (!b || game->lineClearArray[bi] || game->disappearTimers[bi][bj] == 1) {
                if (!fedges)
                    continue;
                int up_i = big ? (i - 1) / 2 : bi - 1, dn_i = big ? (i + 1) / 2 : bi + 1;
                int lf_j = big ? (x - 1) / 2 : bj - 1, rt_j = big ? (x + 1) / 2 : bj + 1;
                if (big && x == 0)
                    lf_j = -1;
                bool up = (big ? i - 1 >= 0 : true) && cell_at(up_i, bj) > 0 && !before;
                bool lf = cell_at(bi, lf_j) > 0 && !game->lineClearArray[bi];
                bool rt = (big ? x + 1 < 10 : true) && cell_at(bi, rt_j) > 0 && !game->lineClearArray[bi];
                bool dn = dn_i < (big ? 20 : 40) && cell_at(dn_i, bj) > 0 && !after;
                int e = EDGES[(up << 3) | (lf << 2) | (rt << 1) | dn];
                if (!e)
                    continue;
                g_tile(gx, gy, lines + ((e & 0x3ff) - 15) * 32, edgePal, (e & 0x400 ? T_HF : 0) | (e & 0x800 ? T_VF : 0));
                continue;
            }
            int n = (b - 1) & 0xf;
            if (n == 8) {
                g_tile(gx, gy, clr, boardPal0, 0);
            } else {
                int bank = zone_on() ? 0 : n;
                g_tile(gx, gy, art_block(fskin, n, b >> 4), bank ? P_BG[bank] : boardPal0, 0);
            }
        }
    }
    // the clear animation (clearDirection 0: from the sides in)
    if (save->settings.clearEffect == 3 && !zone_on())
        return;
    if (!game->clearLock)
        return;
    const Pal& cp = P_BG[light];
    for (auto it = game->linesToClear.begin(); it != game->linesToClear.end(); ++it) {
        int line = *it;
        int rows = big ? 2 : 1;
        for (int r = 0; r < rows; r++) {
            int y = big ? line * 2 - 20 + V.peek * 2 + r : line - 20 + V.peek;
            int gy = FY + y * 8 + oy;
            if (y < 0 || y >= 20 || SY(gy + 8) <= y0 || SY(gy) >= y1)
                continue;
            for (int j = 0; j < 10; j++) {
                int lim = j < 5 ? V.maxClearTimer - 10 + j * 2 : V.maxClearTimer - 10 + (9 - j) * 2;
                if (V.clearTimer < lim)
                    g_tile(FX + j * 8 + ox, gy, clr, cp, 0);
            }
        }
    }
}

static void draw_piece_cells(int gx, int gy, int piece, int rot, const Pal& pal, int shadow) {
    const bool big = game->pawn.big;
    const uint16_t* shape = getShape(piece, rot, game->rotationSystem);
    const int s = big ? 16 : 8;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            int n = shape[i * 4 + j];
            if (!n)
                continue;
            const uint8_t* t;
            if (shadow < 0) {
                t = art_block(fskin, piece, n >> 4);
            } else {
                bool bl;
                t = art_shadow(shadow, fskin, piece, n >> 4, bl);
                if (!t)
                    return;
            }
            cell_tile(gx + j * s, gy + i * s, t, pal, 0, big);
        }
}

static void draw_pawn(int ox, int oy) {
    if (game->clearLock || game->activePiece == -1)
        return;
    const int s = game->pawn.big ? 16 : 8;
    const int py = game->pawn.y;
    if (game->pawn.big ? (py + V.peek) * 2 < 14 : py + V.peek < 16)
        return;
    const Settings& st = save->settings;
    // ghost
    if (!(game->gameMode == CLASSIC || (game->gameMode == MASTER && game->level >= 100)) && st.shadow != 4) {
        int gy = FY + (game->lowest() - game->boardOffset + V.peek) * s + oy;
        draw_piece_cells(FX + game->pawn.x * s + ox, gy, game->activePiece, game->pawn.rotation, shadowPal,
                         st.shadow);
    }
    int gy = FY + (py - game->boardOffset + V.peek) * s + oy;
    draw_piece_cells(FX + game->pawn.x * s + ox, gy, game->activePiece, game->pawn.rotation, pawnPal, -1);
}

static void draw_spawn(int ox, int oy) {
    if (!save->settings.spawnPreview || game->queue.size() == 0)
        return;
    const bool big = game->pawn.big;
    if (game->lengthY - game->stackHeight < 17 / (1 + big))
        return;
    int piece = game->queue.front();
    const int rs = game->rotationSystem;
    const uint16_t* b = getShape(piece, 0, rs);
    int add = rs == ARS || rs == NRS || rs == BARS || rs == SDRS;
    Cell c = game->getSpawnPosition();
    int y = c.y + add;
    const int s = big ? 16 : 8;
    int gx = FX + c.x * s + ox;
    int gy = FY + (y - game->boardOffset + V.peek) * s + oy - s * ((rs == BARS && piece != PIECE_I) || rs == SDRS);
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 4; j++)
            if (b[(i + add) * 4 + j])
                cell_tile(gx + j * s, gy + i * s, res(R_SPRITE52), P_TEXT, 0, big);
}

static void draw_goal_line(int ox, int oy) {
    const Settings& st = save->settings;
    if (!st.goalLine)
        return;
    const int gm = game->gameMode;
    int done;
    if (gm == DIG)
        done = game->garbageCleared;
    else if (gm == SPRINT && game->subMode)
        done = game->linesSent;
    else if ((gm == MARATHON || gm == ZEN) && game->subMode == 2)
        done = game->towerScrollCount;
    else if (gm != SURVIVAL)
        done = game->linesCleared;
    else
        return;
    int remaining = game->goal - done;
    if (game->pawn.big)
        remaining *= 2;
    if (!(remaining < 20 && remaining > 0))
        return;
    if (!game->clearLock)
        V.goalLineHeight = 20 - remaining;
    int gy = FY + V.goalLineHeight * 8 - 1 + oy + V.peek * 8;
    uint16_t c = P_FRAMEOBJ.c[3];
    for (int x = 0; x < 80; x++)
        if (st.goalLine == 2 || ((x & 7) >= 2 && (x & 7) <= 5))
            g_fill(FX + x + ox, gy, 1, 1, c);
}

static void draw_frame(int push) {
    if (!show_frame())
        return;
    const uint8_t* ft = res(R_SPRITE5);
    const bool battle = game->gameMode == BATTLE;
    const bool bar = !battle && game->goal != 0 && !(game->gameMode == ZEN && game->subMode == 2);
    for (int i = 0; i < 20; i++) {
        if (!battle)
            g_tile(FX - 8 + push, FY + i * 8, ft, P_FRAMEOBJ, 0);
        if (!bar)
            g_tile(FX + 80 + push, FY + i * 8, ft, P_FRAMEOBJ, T_HF);
    }
    if (battle)
        g_tiles(FX - 8 + push, FY, barCol, 1, 20, P_FRAMEOBJ, 0);
    if (bar)
        g_tiles(FX + 80 + push, FY, barCol, 1, 20, P_FRAMEOBJ, T_HF);
}

static void draw_mini(int gx, int gy, int piece, const Pal& pal) {
    const uint8_t* m = art_mini(fskin);
    if (!m)
        return;
    const int rs = game->rotationSystem;
    int add = rs == NRS || rs == ARS || rs == BARS || rs == SDRS;
    const uint16_t* p = getShape(piece, 0, rs);
    for (int y = 0; y < 2; y++)
        for (int x = 0; x < 4; x++)
            if (p[(y + add) * 4 + x])
                g_tile_part(gx + x * 6, gy + y * 6, m, 6, 6, pal, 0);
}

static void draw_scaled(int gx, int gy, const uint8_t* piece, const Pal& pal) {
    int size = fskin < 9 ? 357 : 349;
    g_affine(gx, gy, piece, 4, 32, 32, pal, 0, size, 0, 0, size, false);
}

static void draw_hold(int push) {
    const int pushL = push < 0 ? push : 0;
    if (game->gameMode != CLASSIC && !zone_on()) {
        g_tiles(HX - 1 + pushL, HY - 10, holdBox, 4, 4, P_FRAMEOBJ, T_BLEND);
        g_tiles(HX - 1 + pushL, HY - 10, res(R_SPRITE6), 4, 4, P_FRAMEOBJ, 0);
    }
    if (game->held < 0 || V.paused)
        return;
    const int h = game->held;
    const int add = !(h == 0 || h == 3);
    const Pal& pal = zone_on() ? pawnPal : P_BG[game->canHold ? h : 7];
    const int skin = fskin, rs = game->rotationSystem;
    const int yoff = -(7 * (rs != SRS && (skin >= 7 && !(skin == 9 || skin == 10)) && skin < 1000));
    const int ars = rs == ARS || rs == BARS;
    int gx = HX + add * 3 + 3 + pushL;
    int gy = HY - 3 * (h == PIECE_I && !ars) + yoff + 3 * (ars && h == PIECE_I);
    if (mini_skin(skin))
        draw_mini(gx, gy, h, pal);
    else
        draw_scaled(gx - 4, gy - 4, pieceBig[0], pal);
}

static void draw_queue(int push) {
    const int pushR = push > 0 ? push : 0;
    const int m = queueMax;
    if (!zone_on()) {
        if (m > 1) {
            const int L = QUEUE_LEN[m - 1];
            g_tiles(QX + pushR, QY, queueBox, 4, 12, P_FRAMEOBJ, T_BLEND);
            const uint8_t* f = res(R_SPRITE6);
            g_tiles(QX + pushR, QY, f, 4, 1, P_FRAMEOBJ, 0);
            for (int y = QY + 8; y < QY + L - 8; y += 8)
                g_tiles(QX + pushR, y, f + 4 * 32, 4, 1, P_FRAMEOBJ, 0);
            g_tiles(QX + pushR, QY + L - 16, f + 4 * 32, 4, 1, P_FRAMEOBJ, 0);
            g_tiles(QX + pushR, QY + L - 8, f + 12 * 32, 4, 1, P_FRAMEOBJ, 0);
        } else {
            g_tiles(QX + pushR, QY, holdBox, 4, 4, P_FRAMEOBJ, T_BLEND);
            g_tiles(QX + pushR, QY, res(R_SPRITE6), 4, 4, P_FRAMEOBJ, 0);
        }
    }
    if (V.paused)
        return;
    const int skin = fskin, rs = game->rotationSystem;
    const int startX = QX + 4;
    const int yoffset = QY + 4 * (m == 1) - (6 * (rs != SRS && (skin >= 7 && !(skin == 9 || skin == 10)) && skin < 1000));
    for (int k = 0; k < m && k < game->queue.size(); k++) {
        int n = game->queue.array[k];
        int add = !(n == 0 || n == 3);
        const Pal& pal = zone_on() ? pawnPal : P_BG[n];
        if (mini_skin(skin)) {
            draw_mini(startX + add * 3 + pushR, (1 + k * 3) * 6 - 3 * (n == PIECE_I) + yoffset +
                                                    8 * ((rs == ARS || rs == BARS) && n == PIECE_I),
                      n, pal);
        } else {
            draw_scaled(startX + add * 3 + pushR - 4,
                        (1 + k * 3) * 6 - 3 * (rs != ARS && n == PIECE_I) - 4 + yoffset + 8 * (rs == BARS && n == PIECE_I),
                        pieceBig[1 + k], pal);
        }
    }
}

static void draw_place(int ox, int oy) {
    const int rsys = game->rotationSystem;
    for (int k = 0; k < V.nplace; k++) {
        const PlaceFx& it = V.place[k];
        bool flip = false;
        int xo = 0, yo = 0, r = it.rotation;
        int n = 2 - (it.timer - 1) / 4;
        if (n < 0)
            n = 0;
        int base = 0;
        switch (it.piece) {
        case 0:
            base = 0;
            if (rsys == NRS || rsys == SDRS)
                r = r % 2 == 1 ? 1 : 2;
            else if (rsys == ARS)
                r = r % 2 == 1 ? 1 : 0;
            break;
        case 1:
        case 2:
        case 5:
            base = it.piece == 5 ? 12 : 3;
            flip = it.piece == 2;
            xo = yo = -4;
            if ((rsys == ARS && r == 2) || ((rsys == SDRS || rsys == BARS) && r == 0))
                yo += 8;
            if (rsys == NRS || rsys == ARS)
                r = (r + 2) % 4;
            break;
        case 3:
            base = 6;
            yo = -4 + (rsys == NRS || rsys == ARS || rsys == SDRS) * 8;
            r = 0;
            break;
        case 4:
        case 6:
            base = 9;
            flip = it.piece == 6;
            xo = yo = -4;
            if (rsys == NRS || rsys == ARS) {
                if (r % 2 == 1)
                    r = 1 + 2 * (rsys == ARS && it.piece == 4);
                else
                    r = 2;
            }
            if ((rsys == SDRS || rsys == BARS) && r == 0)
                yo += 8;
            break;
        }
        if (!flip) {
            if (r == 1 || r == 2)
                xo -= 1;
            if (r > 1)
                yo -= 1;
        } else {
            if (r == 1 || r == 2)
                yo -= 1;
            if (r < 2)
                xo -= 1;
        }
        int spin = 0, x = it.x, y = it.y;
        if (it.timer > 5 && it.piece != 3) {
            spin = 0x4000 * it.rotating * (it.timer - 6) / 12;
            if (it.dx || it.dy) {
                int mix = 255 * (6 - it.timer / 2) / 6;
                x = (it.x - it.dx * 2) + ((it.dx * 2) * mix >> 8);
                y = (it.y - it.dy * 2) + ((it.dy * 2) * mix >> 8);
            }
        }
        const bool dbl = it.piece == PIECE_I && (spin != 0 || r != 0);
        x += xo + ox + !dbl * 32;
        y += yo + oy + V.peek * 8 + 16 * !dbl;
        int pa, pb, pc, pd;
        rotscale(flip ? -256 : 256, 256, -0x4000 * r + spin, pa, pb, pc, pd);
        uint8_t tiles[32 * 32];
        memcpy(tiles, res(R_EFFECT1 + base + n), 24 * 32);
        memset(tiles + 24 * 32, 0, 8 * 32);
        const Pal& pal = zone_on() ? pawnPal : P_BG[it.piece];
        g_affine(x, y, tiles, 8, 64, 32, pal, 0, pa, pb, pc, pd, dbl);
    }
}

static void draw_enemy() {
    if (game->gameMode != BATTLE || !botGame || game->won || game->lost)
        return;
    Pal fr = {};
    fr.c[3] = V.attackAnim > 0 ? P_TEXT.c[3] : P_SUB.c[3];
    fr.c[14] = V.attackAnim > 0 ? c565(0x001f) : P_BG[8].c[2];
    g_affine(41, 18, res(R_SPRITE59), 2, 16, 32, fr, 0, 128, 0, 0, 128, true);
    const Pal& p12 = P_BG[12];
    for (int i = 0; i < 20; i++)
        for (int j = 0; j < 10; j++) {
            int c = V.enemy[i][j];
            if (!c)
                continue;
            int entry = c == 9 ? 14 : c + 5;
            uint16_t col = entry < 16 ? p12.c[entry] : 0xffff;
            g_fill(43 + 2 * j, 20 + 2 * i, 2, 2, col);
        }
}

static void draw_zone_meter() {
    if (!((game->gameMode == MARATHON && game->subMode == 1) || (game->gameMode == ZEN && game->subMode == 1)))
        return;
    int n;
    if (!game->zoneTimer)
        n = game->zoneCharge / 8 * 3 + (game->zoneCharge % 8) / 3;
    else
        n = game->zoneTimer / 100 + !(game->zoneTimer == 1);
    Pal p = P_BG[12];
    p.c[2] = c565(0x7fff);
    for (int i = 0; i < 12; i++) {
        uint16_t c;
        if (i < n && n <= 2 && !game->zoneTimer)
            c = 0x5294;
        else if (i < n)
            c = 0x7fff;
        else
            c = 0x0c63;
        p.c[4 + i] = c565(c);
    }
    int frame = 0;
    if (game->zoneCharge == 32 && V.fullMeterTimer < 15)
        frame = 1 + (2 - V.fullMeterTimer / 5);
    if (frame > 3)
        frame = 3;
    g_tiles(13, 74, res(R_METER1 + frame), 4, 4, p, 0);
}

static void draw_speed_meter(int fill) {
    fill *= 2;
    if (fill > 20)
        fill = 20;
    const int x = 9 * 8 - 22, y = 139;
    for (int i = 0; i < 21; i++) {
        if (i < 20)
            g_pixel(x + i, y, c565(i < fill ? 0x03e0 : 0x001f));
        if (i > 0)
            g_pixel(x + i, y + 1, c565(0x4a52));
    }
}

// ---- text ----
static void label(int row, const char* s) { t_right(9 * 8, row * 8, s, P_TEXT); }
static void label_num(int row, long v) {
    char b[16];
    put_int(b, v);
    label(row, b);
}

static void draw_floats();

void draw_game_text() {
    if (V.ended) {
        draw_floats();
        return;
    }
    const int gm = game->gameMode;
    char b[32];
    if (zone_on()) {
        if (game->zonedLines) {
            char* p = put_int(b, game->zonedLines);
            strcpy(p, game->zonedLines > 1 ? " lines" : " line");
            int height = (game->lengthY - game->zonedLines) / 2;
            if (game->pawn.big)
                height *= 2;
            Pal zp = P_TEXT;
            zp.c[2] = c565(0x5294);
            zp.c[3] = c565(save->settings.lightMode ? 0x318c : 0x0421);
            t_mono((FX / 8 + 5 - (int)strlen(b) / 2) * 8, (FY / 8 + height) * 8, b, zp);
        }
    } else {
        if (gm == MARATHON || gm == ULTRA || gm == BLITZ || gm == CLASSIC || gm == ZEN) {
            if (gm == ZEN && game->subMode == 2) {
                label(3, "Height");
                label_num(5, game->towerScrollCount + (game->lengthY - game->stackHeight));
            } else {
                label(3, "Score");
                {
                    // 4:3 (aspectRatio 1): a big score shortened, 1000k, 1000m
                    long sc = (long)game->score;
                    int u = 0;
                    while (sc >= 1000000 && u < 3) {
                        sc /= 1000;
                        u++;
                    }
                    char* q = put_int(b, sc);
                    if (u)
                        *q++ = "kmb"[u - 1];
                    *q = 0;
                    label(5, b);
                }
                if (gm != ULTRA && gm != ZEN) {
                    label(14, "Level");
                    label_num(15, game->level);
                }
            }
        } else if (gm == TRAINING) {
            label(1, "Training"); // (x 8 is off a 4:3 screen)
        } else if (gm == DIG && game->subMode) {
            label(14, "Pieces");
            label_num(15, game->pieceCounter);
        } else if (gm == MASTER || gm == DEATH) {
            label(3, "Grade");
            const char* g;
            if (gm == MASTER) {
                int k = game->grade + game->coolCount;
                g = GameInfo::masterGrades[k < 0 ? 0 : k > 32 ? 32 : k];
            } else {
                int k = game->level / 100 - game->regretCount;
                g = GameInfo::deathGrades[k < 0 ? 0 : k > 13 ? 13 : k];
            }
            while (*g == ' ')
                g++;
            label(5, g);
            label(14, "Level");
            label_num(16, game->level);
            draw_speed_meter((int)game->speed);
            int n = ((game->level / 100) + 1) * 100;
            if (n == 1000 && gm == MASTER)
                n = 999;
            else if (n == 1400 && gm == DEATH)
                n = 1300;
            label_num(18, n);
        }
        if (gm != BATTLE && gm != BLITZ && gm != ZEN && !(gm == SPRINT && game->subMode == 1) &&
            !(gm == MASTER || gm == DEATH)) {
            label(17, gm == MARATHON && game->subMode == 2 ? "Height" : "Lines");
            int n;
            if (gm == DIG)
                n = game->garbageCleared;
            else if (gm == MARATHON && game->subMode == 2)
                n = game->towerScrollCount + (game->lengthY - game->stackHeight);
            else
                n = game->linesCleared;
            label_num(18, n);
        } else if (gm == BLITZ) {
            label(17, "Lines");
            char* p;
            if (game->level > 1)
                p = put_int(b, game->linesCleared - GameInfo::blitzLevels[game->level - 2]);
            else
                p = put_int(b, game->linesCleared);
            strcpy(p, " / ");
            p += 3;
            if (game->level > 1)
                put_int(p, GameInfo::blitzLevels[game->level - 1] - GameInfo::blitzLevels[game->level - 2]);
            else
                strcpy(p, "3");
            label(18, b);
        } else if (gm == BATTLE || (gm == SPRINT && game->subMode == 1)) {
            label(17, "Attack");
            label_num(18, game->linesSent);
        } else if (gm == ZEN && (game->subMode == 0 || game->subMode == 1)) {
            label(14, "Lines");
            label_num(15, game->linesCleared);
            label(17, "Total");
            label_num(18, game->linesCleared + (long)save->boards.zenLines);
        }
    }
    // timer
    if (!(gm == TRAINING || gm == ZEN || V.demo)) {
        time_string(b, V.gameSeconds, true); // 4:3: minutes and seconds
        t_mono((9 - (int)strlen(b)) * 8, 8, b, P_TEXT);
    }
    if (game->trainingMode) {
        label(14, "Finesse");
        label_num(15, game->finesseFaults);
    }
    if (V.demo && (V.gameSeconds % 60) < 30)
        t_mono(3 * 8, 8, "DEMO", P_TEXT);
    if (proMode) {
        // pps (showPPS)
        int t = V.gameSeconds + game->eventTimer;
        long pps100 = t > 0 ? (long)game->pieceCounter * 6000 / t : 0;
        char* p = put_int(b, pps100 / 100);
        *p++ = '.';
        put2(p, (int)(pps100 % 100));
        t_small(SX(31), SY(63), "PPS:", P_TEXT.c[2], P_TEXT.c[2]);
        t_small(SX(31 + 25), SY(63), b, P_TEXT.c[2], P_TEXT.c[2]);
        if (game->rotationSystem == SRS && game->finesseStreak >= 3) {
            b[0] = 'x';
            put_int(b + 1, game->finesseStreak);
            t_small(SX(72 - 4 * (int)strlen(b)), SY(104), b, P_TEXT.c[2], P_TEXT.c[2]);
        }
    }
    // combo and streak
    if (save->settings.clearText && gm != CLASSIC && !zone_on()) {
        if (game->comboCounter > 0) {
            t_var(21 * 8 + 4, 14 * 8, "Combo", P_TEXT);
            b[0] = 'x';
            put_int(b + 1, game->comboCounter);
            t_var(21 * 8 + 4, 15 * 8, b, P_TEXT);
        }
        if (game->b2bCounter > 0) {
            t_var(21 * 8 + 4, 17 * 8, "Streak", P_TEXT);
            b[0] = 'x';
            put_int(b + 1, game->b2bCounter);
            t_var(21 * 8 + 4, 18 * 8, b, P_TEXT);
        }
    }
    draw_floats();
}

// the clear texts floating up the board
static void draw_floats() {
    if (!(zone_on() && !game->lost)) {
        for (int k = 0; k < V.nfloats; k++) {
            const FloatText& f = V.floats[k];
            int t = f.timer;
            int height = t < 66 ? 5 * t * 3 / 200 : 30 * t / 100 - 15;
            int len = (int)strlen(f.text);
            if (len <= 10) {
                t_mono((15 - len / 2) * 8, (15 - height) * 8, f.text, P_TEXT);
            } else {
                const char* sp = strchr(f.text, ' ');
                if (sp) {
                    char a[20];
                    int la = (int)(sp - f.text);
                    memcpy(a, f.text, la);
                    a[la] = 0;
                    int lb = len - la - 1;
                    if (15 - height - 1 > 0)
                        t_mono((15 - la / 2) * 8, (15 - height - 1) * 8, a, P_TEXT);
                    t_mono((15 - lb / 2) * 8, (15 - height) * 8, sp + 1, P_TEXT);
                } else {
                    t_mono((15 - len / 2) * 8, (15 - height) * 8, f.text, P_TEXT);
                }
            }
        }
    }
}

// the board, its frame and the pieces; pieces false: the pause and results show the board empty
__attribute__((optimize("O2"))) void draw_backdrop_board(bool board, bool pieces) {
    if (g_strip_y0() == 0)
        prepare();
    const int shk = save->settings.shake ? V.shake : 0;
    const int push = save->settings.shake ? V.push : 0;
    const int ox = push, oy = shk + V.peekShift;
    g_backdrop();
    draw_grid(ox, oy);
    if (!board) {
        // the pause and the results: the board empty, all under a dark veil (tile 34 on BG3, blended)
        draw_hold(push);
        draw_queue(push);
        draw_frame(push);
        g_fill_blend(0, 0, 240, 160, c565(save->settings.lightMode ? 0x5ad6 : 0x0c63));
        return;
    }
    draw_hold(push);
    draw_queue(push);
    if (pieces) {
        draw_spawn(ox, oy);
        draw_pawn(ox, oy);
    }
    draw_goal_line(ox, oy);
    draw_frame(push);
    draw_board(ox, oy);
    if (pieces)
        draw_place(ox, oy);
    draw_enemy();
    draw_zone_meter();
    if (game->towerClearingPhase && !V.paused && !V.ended)
        g_tiles(19, 77, res(R_SPRITE61), 2, 2, P_TEXT, 0);
    // the graphics settings: the game under the menus' veil
    if (V.veil)
        g_fill_blend(0, 0, 240, 160, c565(save->settings.lightMode ? 0x5ad6 : 0x0c63));
}

void game_draw() {
    draw_backdrop_board(true, true);
    draw_game_text();
    if (V.flashTimer)
        g_whiten(V.flashTimer * 31 / 16);
    if (!V.counted && !V.demo) {
        // READY? and GO (countdown)
        const char* t = V.countdown > 40 ? "READY?" : "  GO  ";
        t_mono((FX / 8 + 2) * 8, (FY / 8 + 10) * 8, t, P_TEXT);
    }
}
