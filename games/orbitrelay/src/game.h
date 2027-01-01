#ifndef ORBIT_RELAY_H
#define ORBIT_RELAY_H
#include <stdint.h>
#include <stdbool.h>
#define SH_HZ 120
#define SH_Q 256
#define SH_ROWS 96
#define SH_MODES 6
#define SH_SAVE_BYTES 96
#define SH_ORBIT (32*SH_Q)
#define SH_MIN(a,b) ((a)<(b)?(a):(b))
#define SH_MAX(a,b) ((a)>(b)?(a):(b))
#define SH_CLAMP(v,a,b) SH_MIN(SH_MAX(v,a),b)
enum { SH_LEFT=1,SH_RIGHT=2 };
enum { SH_READY,SH_LIVE,SH_DEAD,SH_TRANSITION };
enum { SH_EVENT_RECORD=1,SH_EVENT_DEATH=2,SH_EVENT_COMPLETE=4,SH_EVENT_MODE=8 };
enum { SH_SOLO,SH_TRIPLE,SH_SPIRAL,SH_BAT,SH_LADDER,SH_STAIR,SH_THREETWOONE,SH_MULTIC,SH_DOUBLESPIRAL,SH_TWOSPIN,SH_FOURSPIN,SH_RAIN,SH_THREESPIN,SH_STAIR2,SH_CAP,SH_PATTERN_COUNT };
typedef struct { int32_t radius;uint16_t thickness,angle,target;uint8_t sides,mask; } SHRow;
typedef struct {
 uint32_t seed,ticks,stage_ticks,fx_ticks;
 int32_t spawn_radius;
 SHRow rows[SH_ROWS];
 uint16_t angle,rotation,next_flip,transition,dead_ticks,notice,spawn_count,pattern_seen;
 int16_t rotation_speed,spin;
 uint8_t phase,origin,mode,next_mode,sides,last_pattern,row_count,cleared,overflow;
 int8_t direction;
} SHRun;
typedef struct {
 uint32_t best[6],last[6],attempts[6],seed;
 uint8_t unlocked,cleared,selected,effects;
} SHProfile;
typedef struct {
 const char *name,*difficulty;
 uint16_t wall_speed,cursor_speed,rotation_speed,bpm;
 uint32_t colors[3];
} SHMode;
extern const SHMode sh_modes[6];
extern const uint8_t sh_goal_seconds[6];
extern const int16_t sh_sine[1025];
int sh_sin(uint16_t a);
int sh_cos(uint16_t a);
uint32_t sh_random(SHRun *g);
void sh_defaults(SHProfile *p);
bool sh_unlocked(const SHProfile *p,unsigned mode);
void sh_start(SHRun *g,SHProfile *p,unsigned mode,uint32_t seed);
void sh_build_pattern(SHRun *g,unsigned pattern,unsigned sides);
unsigned sh_step(SHRun *g,SHProfile *p,unsigned input);
bool sh_collision(const SHRun *g,uint16_t angle);
void sh_encode(const SHProfile *p,uint8_t b[SH_SAVE_BYTES]);
bool sh_decode(SHProfile *p,const uint8_t *b,unsigned n);
void sh_time(char out[16],uint32_t ticks);
#endif
