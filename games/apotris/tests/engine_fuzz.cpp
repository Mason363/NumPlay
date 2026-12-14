// Apotris's engine on a computer: every mode played with random keys, and CPU battles bot against bot.
// c++ -std=gnu++11 -fsanitize=address,undefined -Isrc/engine tests/engine_fuzz.cpp src/engine/*.cpp
#include "blockEngine.hpp"
#include <stdio.h>
#include <stdlib.h>

using namespace BlockEngine;

Game* game;
bool proMode;
extern int botThinkingSpeed, botSleepDuration, botStepMax;
void acknowledgeGarbage(Game*, Garbage) {}

static unsigned rs = 12345;
static unsigned rnd() {
    rs = rs * 1103515245u + 12345u;
    return rs >> 8;
}

struct ModeCase {
    Modes mode;
    int subMode, goal, level;
};

static const ModeCase CASES[] = {
    {MARATHON, 0, 150, 1},  {MARATHON, 1, 150, 5},  {MARATHON, 2, 150, 1},  {MARATHON, 3, 0, 10},
    {SPRINT, 0, 40, 1},     {SPRINT, 1, 20, 1},     {DIG, 0, 10, 1},        {DIG, 1, 100, 1},
    {ULTRA, 0, 3 * 3600, 1}, {BLITZ, 0, 2 * 3600, 1}, {COMBO, 0, 0, 1},      {SURVIVAL, 0, 3, 1},
    {CLASSIC, 0, 0, 18},    {CLASSIC, 1, 0, 9},     {MASTER, 0, 0, 0},      {MASTER, 1, 0, 0},
    {DEATH, 0, 0, 0},       {DEATH, 1, 0, 0},       {ZEN, 0, 0, 1},         {ZEN, 1, 0, 1},
    {ZEN, 2, 0, 1},         {ZEN, 3, 0, 1},         {TRAINING, 0, 0, 5},
};

typedef void (Game::*Key)(int);
static const Key KEYS[] = {&Game::keyLeft, &Game::keyRight, &Game::keyDown, &Game::keyDrop,
                           &Game::rotateCW, &Game::rotateCCW, &Game::rotateTwice, &Game::hold};

static long totalFrames;

static int play(const ModeCase& c, int seed, int frames, bool bot) {
    Options o;
    o.mode = c.mode;
    o.goal = c.goal;
    o.level = c.level;
    o.subMode = c.subMode;
    o.bTypeHeight = c.mode == CLASSIC ? (int)(rnd() % 6) : 0;
    o.rotationSystem = c.mode == CLASSIC ? NRS : (int)(rnd() % 6);
    o.randomizer = c.mode == CLASSIC ? RANDOM : (int)(rnd() % 3);
    o.trainingMode = c.mode == TRAINING && (rnd() & 1);
    Game* g = new Game(o.mode, seed, (rnd() % 8) == 0);
    if (getenv("FUZZ_V"))
        fprintf(stderr, "mode %d sub %d rs %d rand %d bot %d\n", c.mode, c.subMode, o.rotationSystem, o.randomizer, bot);
    g->setOptions(o);
    game = g;
    bool held[8] = {false};
    int clearTimer = 0, f = 0;
    Bot* b = bot ? new Bot(g) : nullptr;
    if (bot) {
        botThinkingSpeed = 12;
        botSleepDuration = 1;
    }
    for (; f < frames && !g->lost && !g->won; f++) {
        if (b) {
            if (!g->clearLock)
                b->run();
        } else if (rnd() % 3 == 0) {
            int k = (int)(rnd() % 8);
            held[k] = !held[k];
            (g->*KEYS[k])(held[k]);
        }
        if ((c.mode == MARATHON || c.mode == ZEN) && c.subMode == 1 && rnd() % 600 == 0 && !g->zoneTimer)
            g->activateZone(1);
        if (!g->eventLock)
            g->update();
        if (g->eventLock && rnd() % 120 == 0)
            g->removeEventLock();
        g->getDrop();
        g->toDisappear.clear();
        if (g->clearLock && ++clearTimer >= g->maxClearDelay) {
            g->removeClearLock();
            clearTimer = 0;
        }
    }
    int r = g->linesCleared;
    totalFrames += f;
    delete b;
    delete g;
    return r;
}

static void battle(int seed, int sleep) {
    Options o;
    o.mode = BATTLE;
    o.goal = 250;
    Game* a = new Game(BATTLE, seed, false);
    Game* b = new Game(BATTLE, seed, false);
    a->setOptions(o);
    b->setOptions(o);
    b->setGoal(100);
    b->setLevel(1);
    a->maxClearDelay = b->maxClearDelay = 20;
    botThinkingSpeed = 12;
    botSleepDuration = sleep;
    Bot* ba = new Bot(a);
    Bot* bb = new Bot(b);
    int ta = 0, tb = 0, f;
    for (f = 0; f < 60 * 60 * 3 && !a->lost && !b->lost; f++) {
        game = a;
        if (!a->clearLock) {
            ba->run();
            a->update();
        }
        if (!b->clearLock) {
            bb->run();
            b->update();
        }
        if (!b->attackQueue.empty()) {
            Garbage g = b->attackQueue.front();
            a->addToGarbageQueue(g.id, g.amount);
            b->clearAttack(g.id);
        }
        if (!a->attackQueue.empty()) {
            Garbage g = a->attackQueue.front();
            b->addToGarbageQueue(g.id, g.amount);
            a->clearAttack(g.id);
        }
        a->getDrop();
        b->getDrop();
        if (a->clearLock && ++ta > a->maxClearDelay) {
            ta = 0;
            a->removeClearLock();
        }
        if (b->clearLock && ++tb > b->maxClearDelay) {
            tb = 0;
            b->removeClearLock();
        }
    }
    printf("battle sleep %d: %d frames, lines %d/%d, %s\n", sleep, f, a->linesCleared, b->linesCleared,
           a->lost ? "b wins" : (b->lost ? "a wins" : "draw"));
    delete ba;
    delete bb;
    delete a;
    delete b;
}

int main(int argc, char** argv) {
    int rounds = argc > 1 ? atoi(argv[1]) : 3;
    int n = (int)(sizeof CASES / sizeof CASES[0]);
    long lines = 0;
    for (int r = 0; r < rounds; r++)
        for (int i = 0; i < n; i++)
            lines += play(CASES[i], (int)rnd(), 60 * 60 * 2, r & 1);
    printf("%d games, %ld lines, %ld frames\n", rounds * n, lines, totalFrames);
    int sleeps[] = {100, 40, 15, 6, 0};
    for (int i = 0; i < 5; i++)
        battle((int)rnd(), sleeps[i]);
    printf("sizeof Game %d, Bot %d\n", (int)sizeof(Game), (int)sizeof(Bot));
    return 0;
}
