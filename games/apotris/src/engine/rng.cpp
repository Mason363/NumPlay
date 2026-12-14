// xoshiro128++ 1.0 by David Blackman and Sebastiano Vigna (public domain), the two generators Apotris keeps
#include "apo_base.h"

static inline uint32_t rotl(const uint32_t x, int k) { return (x << k) | (x >> (32 - k)); }

static uint32_t state[4] = {0x0, 0x0, 0x0, 0x1};
static uint32_t state2[4] = {0x0, 0x0, 0x0, 0x1};

static uint32_t next(uint32_t* s) {
    const uint32_t result = rotl(s[0] + s[3], 7) + s[0];
    const uint32_t t = s[1] << 9;
    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= t;
    s[3] = rotl(s[3], 11);
    return result;
}

static void full(uint32_t* s, uint32_t seed) {
    s[0] = seed;
    s[1] = 0x0;
    s[2] = 0x0;
    s[3] = 0x1;
}

void randSetSeed(uint32_t seed) { state[0] = seed; }
uint32_t randNext() { return next(state); }
void randSetFullState(uint32_t seed) { full(state, seed); }
void randSetSeed2(uint32_t seed) { state2[0] = seed; }
uint32_t randNext2() { return next(state2); }
void randSetFullState2(uint32_t seed) { full(state2, seed); }
