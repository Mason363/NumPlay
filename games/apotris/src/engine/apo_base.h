// What Apotris's engine takes from its platform layer (liba_*.h, def.h, prng.h), for NumPlay's port.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8;
typedef uint16_t u16, COLOR;
typedef uint32_t u32;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int FIXED;

#define INLINE static inline
#define ALIGN(n) __attribute__((aligned(n)))
#define IWRAM_CODE
// a release build: activateZone() leaves the meter alone
#define NO_DIAGNOSE 1

#define CASCADE_DELAY 4
#define CASCADE_INSTANT 0
#define REPLAY_BUF_SIZE 16384
#define REPLAY_MAX_MOVES 8192

INLINE void memcpy16(void* dst, const void* src, int count) { memcpy(dst, src, count * 2); }
INLINE void memcpy32(void* dst, const void* src, int count) { memcpy(dst, src, count * 4); }
INLINE void memset16(void* dst, u16 n, int count) {
    u16* d = (u16*)dst;
    while (count--)
        *d++ = n;
}
INLINE void memset32(void* dst, u32 n, int count) {
    u32* d = (u32*)dst;
    while (count--)
        *d++ = n;
}
INLINE void memcpy16_fast(void* dest, const void* src, int hwCount) { memcpy16(dest, src, hwCount); }
INLINE void memcpy32_fast(void* dest, const void* src, int wCount) { memcpy32(dest, src, wCount); }
INLINE void memset32_fast(void* dest, int word, int wCount) { memset32(dest, (u32)word, wCount); }

INLINE int min(int a, int b) { return (a < b) ? a : b; }
INLINE int max(int a, int b) { return (a > b) ? a : b; }
INLINE int clamp(int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }

extern const u8 bitcount[256];
INLINE int countBits(u16 n) { return bitcount[n & 0xff] + bitcount[(n >> 8) & 0xff]; }

// xoshiro128++ (David Blackman and Sebastiano Vigna, public domain), as Apotris seeds it
void randSetFullState(uint32_t seed);
void randSetSeed(uint32_t seed);
uint32_t randNext();
void randSetFullState2(uint32_t seed);
void randSetSeed2(uint32_t seed);
uint32_t randNext2();

// the engine's debug log and rumble: nothing on a calculator
#define APO_LOG(...) ((void)0)
#define rumblePattern(...) ((void)0)

extern bool proMode;
