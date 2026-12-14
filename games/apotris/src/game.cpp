// Apotris's game scene (game.cpp, menus.cpp): the rules run by the engine, the countdown, pause and results
#include <new>
#include <string.h>
#include "ui.h"

using namespace BlockEngine;

Game* game = nullptr;
Game* botGame = nullptr;
Bot* testBot = nullptr;
bool proMode = false;
View V;

alignas(8) static unsigned char gameMem[sizeof(Game)];
alignas(8) static unsigned char botGameMem[sizeof(Game)];
alignas(8) static unsigned char botMem[sizeof(Bot)];
static Options prevOptions;
static int frameCounter;

const char* mode_name(int gm) {
    static const char* const names[] = {"Marathon", "Sprint", "Dig",    "Battle",   "Ultra", "Blitz", "Combo",
                                        "Survival", "Classic", "Master", "Training", "Zen",   "Death"};
    return gm >= 1 && gm <= 13 ? names[gm - 1] : "";
}

void acknowledgeGarbage(Game* sourceGame, Garbage garbage) {
    if (sourceGame == botGame)
        V.attackAnim = 15 * garbage.amount;
}

static Tuning tuning() {
    const Settings& s = save->settings;
    Tuning t;
    t.das = s.das;
    t.arr = s.arr;
    t.sfr = s.sfr;
    t.dropProtection = s.dropProtection;
    t.directionalDas = s.directionalDas;
    t.delaySoftDrop = s.delaySoftDrop;
    t.ihs = s.ihs;
    t.irs = s.irs;
    t.initialType = s.initialType;
    t.sonicDrop = s.sonicDrop;
    return t;
}

static void free_games() {
    if (testBot) {
        testBot->~Bot();
        testBot = nullptr;
    }
    if (botGame) {
        botGame->~Game();
        botGame = nullptr;
    }
    if (game) {
        game->~Game();
        game = nullptr;
    }
}

static void start_bot_game(int seed) {
#ifdef APO_POISON
    memset(botGameMem, APO_POISON, sizeof botGameMem);
#endif
    botGame = new (botGameMem) Game(BATTLE, seed & ((1 << 15) - 1), false);
    botGame->setOptions(prevOptions);
    botGame->setGoal(100);
    botGame->setLevel(1);
    botGame->maxClearDelay = 20;
#ifdef APO_POISON
    memset(botMem, APO_POISON, sizeof botMem);
#endif
    testBot = new (botMem) Bot(botGame);
}

void game_start(const Options& o, int seed, int mode) {
    free_games();
    prevOptions = o;
#ifdef APO_POISON
    memset(gameMem, APO_POISON, sizeof gameMem);
#endif
    game = new (gameMem) Game(o.mode, seed, o.bigMode);
    game->setOptions(o);
    game->setTuning(tuning());
    if (!V.demo)
        save->stats.gamesStarted++;
    if (V.demo) {
#ifdef APO_POISON
        memset(botMem, APO_POISON, sizeof botMem);
#endif
        testBot = new (botMem) Bot(game);
    } else if (o.mode == BATTLE) {
        start_bot_game(seed);
    }
    if (o.mode == ZEN) {
        if (game->subMode == 2) {
            game->score = save->boards.zenTower;
            game->towerScrollCount = save->boards.zenTower;
        } else if (game->subMode == 1) {
            game->score = save->boards.zenZone;
        } else {
            game->score = save->boards.zen;
        }
    }
    const bool demo = V.demo;
    view_reset();
    V.demo = demo;
    V.mode = mode;
    V.initialLevel = o.level;
    V.maxClearTimer = 20;
    if (o.mode == MASTER || o.mode == DEATH)
        V.maxClearTimer = game->maxClearDelay;
    if (proMode)
        V.maxClearTimer = 1;
    V.countdown = 120;
    frameCounter = 1;
    apply_palettes();
}

void game_restart() {
    add_game_stats();
    game_start(prevOptions, (int)randNext(), V.mode);
}

void add_game_stats() {
    if (!game || V.demo)
        return;
    TotalStats& st = save->stats;
    st.timePlayed += frameCounter;
    frameCounter = 1;
    for (int i = 0; i < 4; i++)
        st.clears[i] += game->statTracker.clears[i];
    st.tspins += game->statTracker.tspins;
    st.perfectClears += game->statTracker.perfectClears;
    st.holds += game->statTracker.holds;
    if (game->statTracker.maxStreak > st.maxStreak)
        st.maxStreak = game->statTracker.maxStreak;
    if (game->statTracker.maxCombo > st.maxCombo)
        st.maxCombo = game->statTracker.maxCombo;
    if (game->statTracker.maxZonedLines > st.maxZoned)
        st.maxZoned = game->statTracker.maxZonedLines;
    if (game->statTracker.maxCascade > st.maxCascade)
        st.maxCascade = game->statTracker.maxCascade;
    if (game->statTracker.secretGrade > st.secretGrade)
        st.secretGrade = game->statTracker.secretGrade;
    st.totalLines += game->linesCleared;
    if (game->gameMode == MARATHON && game->level > st.maxLevel)
        st.maxLevel = game->level;
    if (game->gameMode == ZEN) {
        Boards& b = save->boards;
        if (game->subMode == 2) {
            int height = game->towerScrollCount + (game->lengthY - game->stackHeight);
            if (height > (int)b.zenTower)
                b.zenTower = height;
        } else if (game->subMode == 3) {
            b.zenCascade = game->score;
            b.zenLines += game->linesCleared;
        } else if (game->subMode == 1) {
            if (game->score > b.zenZone)
                b.zenZone = game->score;
            b.zenLines += game->linesCleared;
        } else {
            b.zen = game->score;
            b.zenLines += game->linesCleared;
        }
    }
}

void game_quit_save() {
    if (game && (scene == SC_GAME || scene == SC_PAUSE)) {
        add_game_stats();
        save->stats.gamesCompleted++;
    }
    save_write(*save);
}

// ---- keys (GameScene::control) ----
static void control() {
    if (hit(K_BACK) && !V.eventPauseTimer && !V.flashTimer) {
        V.paused = true;
        V.timesPaused++;
        scene_go(SC_PAUSE);
        return;
    }
    const uint32_t cw = K_OK | K_CW;
    if (hit(K_HOLD))
        game->hold(1);
    if (released(K_HOLD))
        game->hold(0);
    if (hit(K_LEFT))
        game->keyLeft(1);
    if (hit(K_RIGHT))
        game->keyRight(1);
    if (hit(K_UP))
        game->keyDrop(1);
    if (hit(K_DOWN))
        game->keyDown(1);
    if (hit(cw))
        game->rotateCW(1);
    if (hit(K_CCW))
        game->rotateCCW(1);
    if (hit(K_180))
        game->rotateTwice(1);
    if (released(cw) && !held(cw))
        game->rotateCW(0);
    if (released(K_CCW))
        game->rotateCCW(0);
    if (released(K_180))
        game->rotateTwice(0);
    if (released(K_UP))
        game->keyDrop(0);
    if (released(K_DOWN))
        game->keyDown(0);
    if (released(K_LEFT))
        game->keyLeft(0);
    if (released(K_RIGHT))
        game->keyRight(0);
    if (hit(K_ZONE) && ((game->gameMode == MARATHON && game->subMode == 1) || (game->gameMode == ZEN && game->subMode == 1)) &&
        !game->zoneTimer)
        game->activateZone(1);
}

// the keys held through the countdown act as it ends (initial rotation and hold)
static void countdown_end() {
    game->update();
    if (held(K_HOLD))
        game->hold(1);
    if (held(K_OK | K_CW))
        game->rotateCW(1);
    if (held(K_CCW))
        game->rotateCCW(1);
    if (held(K_180))
        game->rotateTwice(1);
    if (held(K_UP))
        game->keyDrop(1);
    if (held(K_DOWN))
        game->keyDown(1);
    if (held(K_LEFT))
        game->keyLeft(1);
    if (held(K_RIGHT))
        game->keyRight(1);
}

// the bot's game in a CPU battle (handleBotGame)
static void handle_bot_game() {
    if (!botGame->attackQueue.empty()) {
        Garbage atck = botGame->attackQueue.front();
        game->addToGarbageQueue(atck.id, atck.amount);
        botGame->clearAttack(atck.id);
    }
    if (!game->attackQueue.empty()) {
        Garbage atck = game->attackQueue.front();
        botGame->addToGarbageQueue(atck.id, atck.amount);
        game->clearAttack(atck.id);
    }
    for (int i = 0; i < 20; i++) {
        bool clearing = botGame->lineClearArray[i + 20];
        for (int j = 0; j < 10; j++) {
            int val = botGame->board[i + 20][j];
            V.enemy[i][j] = clearing ? 9 : (val <= 0 ? 0 : ((val - 1) & 0xf) + 1);
        }
    }
    static int botClearTimer;
    if (botGame->clearLock) {
        if (++botClearTimer > botGame->maxClearDelay) {
            botClearTimer = 0;
            botGame->removeClearLock();
        }
    }
    if (botGame->lost)
        game->won = true;
}

static int record_place;
static int end_selection;
static int quit_hold, quit_action;

static int onRecord();

static void end_setup() {
    if (!V.demo) {
        save->stats.gamesCompleted++;
        if (game->lost)
            save->stats.gamesLost++;
        add_game_stats();
    }
    record_place = -1;
    end_selection = 0;
    if (!V.demo)
        record_place = onRecord();
    if (record_place >= 0) {
        scene_go(SC_NAME);
        return;
    }
    save_write(*save);
    scene_go(SC_END);
}

// the sounds' flags become floating texts and effects (checkSounds)
static void check_sounds() {
    SoundFlags& s = game->sounds;
    const Settings& st = save->settings;
    if (s.place)
        V.shake = (10 * st.shake / 4) / 2;
    if (s.clear) {
        const char* t = "";
        const Score& pc = game->previousClear;
        if (game->zoneTimer) {
        } else if (pc.isPerfectClear == 1) {
            if ((game->gameMode == MARATHON && game->subMode == 2) || (game->gameMode == ZEN && game->subMode == 2))
                t = "perfect scroll";
            else
                t = "perfect clear";
            if (V.neffects < 4)
                V.effects[V.neffects++] = Effect{0, 12 * 3, 0, 0, 0};
        } else if (pc.isTSpin == 2) {
            if (pc.linesCleared == 1)
                t = "t-spin single";
            else if (pc.linesCleared == 2)
                t = "t-spin double";
            else if (pc.linesCleared == 3)
                t = "t-spin triple";
        } else if (pc.isTSpin == 1) {
            t = "t-spin mini";
        } else if (pc.linesCleared > 4) {
            int n = pc.linesCleared;
            t = n < 8 ? "quad" : n < 12 ? "octo" : n < 16 ? "dodeca" : n < 18 ? "decahexa" : n < 20 ? "perfectus" : "ultimus";
        } else if (pc.linesCleared == 4) {
            t = "quad";
        } else if (pc.linesCleared == 3) {
            t = "triple";
        } else if (pc.linesCleared == 2) {
            t = "double";
        }
        if (st.clearText == 2 && *t)
            float_add(t);
    } else if (s.tspin != 0) {
        if (st.clearText == 2)
            float_add(s.tspin == 1 ? "t-spin mini" : "t-spin");
    }
    if (s.cascade) {
        if (st.clearText == 2) {
            char b[20];
            strcpy(b, "cascade x");
            int n = s.cascade, l = (int)strlen(b);
            if (n >= 10)
                b[l++] = (char)('0' + n / 10 % 10);
            b[l++] = (char)('0' + n % 10);
            b[l] = 0;
            float_add(b);
        }
        s.cascade = 0;
    }
    if (s.levelUp) {
        if (game->gameMode == MASTER || game->gameMode == DEATH)
            V.maxClearTimer = game->maxClearDelay;
        if (st.colors == 3)
            apply_palettes();
    }
    if (s.section == -1 && st.clearText == 2)
        float_add("regret!!");
    else if (s.section == 1 && st.clearText == 2)
        float_add("cool!!");
    if (s.zone == 1) {
        V.flashTimer = 16;
        apply_palettes();
    } else if (s.zone == 2) {
        apply_palettes();
    } else if (s.zone == -1) {
        apply_palettes();
        V.flashTimer = 16;
        V.eventPauseTimer = 16 + 2;
    }
    if (s.meter)
        V.fullMeterTimer = 20;
    if (s.bone > 0) {
        V.boneSkin = 1000 + s.bone;
    } else if (s.bone == -1) {
        V.boneSkin = 0;
    }
    if (s.towerScroll && st.clearText == 2)
        float_add("Tower Scroll");
    game->resetSounds();
}

void game_tick() {
    frameCounter++;
    if (V.ended) {
        if (++V.endAnim < 40)
            V.endOff = V.endAnim / 2;
        else if (V.nfloats == 0 || V.endAnim > 160) {
            V.endOff = 20;
            end_setup();
            return;
        }
        view_board_tick();
        return;
    }
    if (!V.counted) {
        // the countdown (GameScene::countdown): READY? then GO, 2 seconds
        if (hit(K_BACK)) {
            V.timesPaused++;
            scene_go(SC_PAUSE);
            return;
        }
        if (V.demo && keys.hit) {
            V.demo = false;
            free_games();
            scene_go(SC_TITLE);
            return;
        }
        if (--V.countdown <= 0) {
            V.counted = true;
            countdown_end();
        }
        return;
    }
    if (V.demo) {
        if (keys.hit || game->timer > 60 * 60 * 3) {
            V.demo = false;
            free_games();
            scene_go(SC_TITLE);
            return;
        }
    }

    // GameScene::update
    if (!game->lost && !game->eventLock)
        game->update();
    if (game->gameMode == BATTLE && botGame) {
        if (!botGame->clearLock) {
            testBot->run();
            botGame->update();
        }
        handle_bot_game();
    } else if (V.demo && testBot) {
        testBot->run();
    }
    V.gameSeconds = game->timer;
    if (game->clearLock && !(game->eventLock && !(game->gameMode == MASTER || game->gameMode == DEATH)))
        V.clearTimer++;
    if (game->eventLock) {
        if (V.eventPauseTimer == 0) {
            V.eventPauseTimer = 60;
            if (game->gameMode == MASTER || game->gameMode == DEATH)
                V.flashTimer = 16;
        } else if (--V.eventPauseTimer == 0) {
            game->removeEventLock();
        }
    }
    Drop d = game->getDrop();
    if (d.on) {
        glow_drop(d);
        place_add(d);
    }
    if (V.clearTimer >= V.maxClearTimer || V.maxClearTimer <= 0) {
        if (game->clearLock)
            V.shake = 10 * save->settings.shake / 4;
        game->removeClearLock();
        V.clearTimer = 0;
    }
    if ((game->won || game->lost) && !(V.flashTimer || V.eventPauseTimer)) {
        if (V.demo) {
            V.demo = false;
            free_games();
            scene_go(SC_TITLE);
            return;
        }
        // endAnimation: the stack slides down, the floating texts finish
        V.ended = true;
        V.endAnim = 0;
        V.shake = V.push = 0;
        V.nplace = 0;
        return;
    }
    if (V.flashTimer)
        V.flashTimer--;

    // GameScene::draw: the keys, then the sounds and effects
    if (!V.demo)
        control();
    if (scene != SC_GAME)
        return;
    check_sounds();
    view_board_tick();
}

// ---- the game behind the graphics settings (GraphicsScene::init: its fumen board and garbage) ----
void preview_start() {
    free_games();
#ifdef APO_POISON
    memset(gameMem, APO_POISON, sizeof gameMem);
#endif
    game = new (gameMem) Game(NO_MODE, (int)randNext(), save->settings.big);
    game->previewBoard();
    game->demoGarbage();
    game->setGoal(0);
    game->setLevel(1);
    game->rotationSystem = SRS;
    game->setRandomizer(BAG_7);
    game->update();
    game->pawn.y += 1;
    const bool demo = V.demo;
    view_reset();
    V.demo = demo;
    V.counted = true;
    apply_palettes();
}

void preview_end() { free_games(); }

// ---- pause (GameScene::pauseMenu) ----
static int pause_sel;

void pause_tick() {
    const bool training = game->gameMode == TRAINING;
    const int max = 3;
    (void)training;
    if (quit_action >= 0 && quit_hold > 0) {
        if (held(K_OK)) {
            if (++quit_hold >= 60) {
                quit_hold = 0;
                if (quit_action == 1) {
                    game_restart();
                    scene_go(SC_GAME);
                } else {
                    add_game_stats();
                    save->stats.gamesCompleted++;
                    save_write(*save);
                    free_games();
                    scene_go(SC_MENU);
                }
                quit_action = -1;
            }
            return;
        }
        quit_hold = 0;
        quit_action = -1;
    }
    if (hit(K_BACK)) {
        pause_sel = 0;
        V.paused = false;
        scene_go(SC_GAME);
        return;
    }
    if (hit(K_UP))
        pause_sel = (pause_sel + max - 1) % max;
    if (hit(K_DOWN))
        pause_sel = (pause_sel + 1) % max;
    if (hit(K_OK)) {
        const bool shortGame = V.gameSeconds < 5 * 60 * 60;
        if (pause_sel == 0) {
            V.paused = false;
            scene_go(SC_GAME);
        } else if (pause_sel == 1) {
            if (shortGame) {
                game_restart();
                pause_sel = 0;
                scene_go(SC_GAME);
            } else {
                quit_action = 1;
                quit_hold = 1;
            }
        } else {
            // Quit asks first: hold OK while the meter fills
            quit_action = 2;
            quit_hold = 1;
        }
    }
}

int pause_selection() { return pause_sel; }
int pause_hold() { return quit_hold; }
void pause_reset() {
    pause_sel = 0;
    quit_hold = 0;
    quit_action = -1;
}

// ---- results (GameScene::endScreen) ----
int end_record() { return record_place; }
int end_sel() { return end_selection; }

void end_tick() {
    if (hit(K_UP))
        end_selection = (end_selection + 2) % 3;
    if (hit(K_DOWN))
        end_selection = (end_selection + 1) % 3;
    if (hit(K_OK)) {
        if (end_selection == 0) {
            game_start(prevOptions, (int)randNext(), V.mode);
            scene_go(SC_GAME);
        } else if (end_selection == 1) {
            free_games();
            scene_go(SC_OPTIONS);
        } else {
            free_games();
            scene_go(SC_MENU);
        }
    }
    if (hit(K_BACK)) {
        free_games();
        scene_go(SC_MENU);
    }
}

// ---- leaderboards (onRecord, saveRecord) ----
static Board* pending_board;
static int pending_place;
static Entry pending_entry;

static int save_record(Board& board, int value, int dir) {
    for (int i = 0; i < 5; i++) {
        if (value * dir > board.e[i].value * dir && !(dir == 1 && board.e[i].value == 0))
            continue;
        pending_board = &board;
        pending_place = i;
        memset(&pending_entry, 0, sizeof pending_entry);
        pending_entry.value = value;
        pending_entry.pro = proMode;
        return i;
    }
    return -1;
}

static int clamp_index(int v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : v; }

static int onRecord() {
    if (game->pawn.big)
        return -1;
    const int sub = game->subMode;
    const int m = V.mode;
    Boards& B = save->boards;
    pending_board = nullptr;
    switch (game->gameMode) {
    case MARATHON:
        if (sub == 0)
            return save_record(B.marathon[clamp_index(m, 4)], game->score, -1);
        if (sub == 1)
            return save_record(B.zone[clamp_index(m, 4)], game->score, -1);
        if (sub == 2)
            return save_record(B.tower[clamp_index(m, 4)], game->score, -1);
        return save_record(B.cascade[clamp_index(m, 4)], game->score, -1);
    case SPRINT:
        if (game->won != 1)
            return -1;
        return save_record(sub == 0 ? B.sprint[clamp_index(m, 3)] : B.sprintAttack[clamp_index(m, 3)], V.gameSeconds, 1);
    case DIG:
        if (game->won != 1)
            return -1;
        if (sub == 0)
            return save_record(B.dig[clamp_index(m, 3)], V.gameSeconds, 1);
        return save_record(B.digEfficiency[clamp_index(m, 3)], game->pieceCounter, 1);
    case ULTRA:
        return save_record(B.ultra[clamp_index(m, 3)], game->score, -1);
    case BLITZ:
        return save_record(B.blitz[0], game->score, -1);
    case COMBO:
        return save_record(B.combo, game->statTracker.maxCombo, -1);
    case SURVIVAL:
        return save_record(B.survival[clamp_index(m, 3)], V.gameSeconds, -1);
    case CLASSIC:
        return save_record(B.classic[clamp_index(sub, 2)], game->score, -1);
    case MASTER: {
        int grade = game->grade + game->coolCount + (int)game->creditGrade;
        if (grade > 32)
            grade = 32;
        Board& board = B.master[clamp_index(sub, 2)];
        for (int i = 0; i < 5; i++) {
            if (grade < board.e[i].grade ||
                (grade == board.e[i].grade && (V.gameSeconds > board.e[i].value && board.e[i].value != 0)))
                continue;
            pending_board = &board;
            pending_place = i;
            memset(&pending_entry, 0, sizeof pending_entry);
            pending_entry.value = V.gameSeconds;
            pending_entry.grade = (int16_t)grade;
            return i;
        }
        return -1;
    }
    case DEATH: {
        int g = (game->level / 100) - game->regretCount;
        g = g < 0 ? 0 : g > 13 ? 13 : g;
        int lv = game->level < 0 ? 0 : game->level > 1300 ? 1300 : game->level;
        const int16_t packed = (int16_t)(((lv + 1) << 4) | g);
        Board& board = B.death[clamp_index(sub, 2)];
        for (int i = 0; i < 5; i++) {
            const Entry& prev = board.e[i];
            bool ok;
            if (prev.value == 0) {
                ok = true;
            } else {
                int pg = prev.grade & 0xf;
                int plv = prev.grade >= 16 ? ((prev.grade >> 4) - 1 > 1300 ? 1300 : (prev.grade >> 4) - 1) : pg * 100;
                int mlv = (packed >> 4) - 1;
                if (g != pg)
                    ok = g > pg;
                else if (mlv != plv)
                    ok = mlv > plv;
                else
                    ok = V.gameSeconds <= prev.value;
            }
            if (!ok)
                continue;
            pending_board = &board;
            pending_place = i;
            memset(&pending_entry, 0, sizeof pending_entry);
            pending_entry.value = V.gameSeconds;
            pending_entry.grade = packed;
            return i;
        }
        return -1;
    }
    default:
        return -1;
    }
}

// ---- name entry (nameInput): A to Z and space, up and down change the letter, then DONE ----
static char name_buf[9];
static int name_cursor;
static bool name_done;
static int name_das, name_arr, name_timer;

void name_begin() {
    memcpy(name_buf, save->latestName, 8);
    name_buf[8] = 0;
    for (int i = 0; i < 8; i++)
        if (!((name_buf[i] >= 'A' && name_buf[i] <= 'Z') || name_buf[i] == ' '))
            name_buf[i] = ' ';
    name_cursor = 0;
    for (int i = 0; i < 8; i++)
        if (name_buf[i] == ' ') {
            name_cursor = i;
            break;
        }
    name_done = false;
    name_das = name_arr = name_timer = 0;
}

const char* name_text() { return name_buf; }
int name_pos() { return name_cursor; }
bool name_on_done() { return name_done; }
bool name_blink() { return name_timer < 10; }

static void name_commit() {
    memcpy(save->latestName, name_buf, 8);
    save->latestName[8] = 0;
    if (pending_board) {
        for (int j = 3; j >= pending_place; j--)
            pending_board->e[j + 1] = pending_board->e[j];
        pending_entry.pro = proMode;
        memcpy(pending_entry.name, name_buf, 8);
        pending_entry.name[8] = 0;
        pending_board->e[pending_place] = pending_entry;
    }
    save_write(*save);
    scene_go(SC_END);
}

static void letter(int dir) {
    char& c = name_buf[name_cursor];
    if (dir < 0)
        c = c == 'A' ? ' ' : c == ' ' ? 'Z' : (char)(c - 1);
    else
        c = c == 'Z' ? ' ' : c == ' ' ? 'A' : (char)(c + 1);
}

void name_tick() {
    if (name_done) {
        if (hit(K_OK))
            name_commit();
        else if (hit(K_BACK))
            name_done = false;
        return;
    }
    if (hit(K_OK) || hit(K_RIGHT)) {
        if (++name_cursor > 7) {
            name_done = true;
            name_cursor = 7;
        }
    }
    if (hit(K_BACK)) {
        name_buf[name_cursor] = ' ';
        if (name_cursor > 0)
            name_cursor--;
    }
    if (hit(K_LEFT) && name_cursor > 0)
        name_cursor--;
    if (hit(K_UP)) {
        letter(-1);
    } else if (hit(K_DOWN)) {
        letter(1);
    } else if (held(K_UP) || held(K_DOWN)) {
        if (name_das < 12) {
            name_das++;
        } else if (name_arr++ > 5) {
            name_arr = 0;
            letter(held(K_UP) ? -1 : 1);
        }
    } else {
        name_das = 0;
        if (name_timer++ > 19)
            name_timer = 0;
    }
}
