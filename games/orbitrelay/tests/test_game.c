#include "../src/game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
static unsigned pilot(const SHRun *g){int closest=INT32_MAX;uint16_t target=g->angle;for(unsigned i=0;i<g->row_count;i++){const SHRow *r=&g->rows[i];if(r->radius+r->thickness>=28*SH_Q&&r->radius<closest){closest=r->radius;target=r->target;}}int d=(int16_t)(target-g->angle);return d>280?SH_RIGHT:d< -280?SH_LEFT:0;}
int main(void){
 for(unsigned a=0;a<65536;a+=17){assert(abs(sh_sin((uint16_t)a)-(int)lround(sin(a*6.283185307179586/65536)*16384))<=2);assert(sh_cos((uint16_t)a)==sh_sin((uint16_t)(a+16384)));}
 SHProfile p,q;sh_defaults(&p);assert(p.unlocked==7);for(unsigned m=0;m<6;m++)assert(sh_unlocked(&p,m)==(m<3));
 for(unsigned m=0;m<6;m++){p.best[m]=12345+m;p.last[m]=7654+m;p.attempts[m]=223+m;}p.unlocked=63;p.cleared=63;p.selected=5;
 uint8_t b[96];sh_encode(&p,b);assert(sh_decode(&q,b,96)&&!memcmp(&p,&q,sizeof p));for(unsigned i=0;i<96;i++){b[i]^=1;assert(!sh_decode(&q,b,96));b[i]^=1;}assert(!sh_decode(&q,NULL,96)&&!sh_decode(&q,b,95));
 /* Every pattern in every supported polygon has an independently steered route. */
 for(unsigned mode=0;mode<6;mode++)for(unsigned sides=4;sides<=6;sides++)for(unsigned pat=0;pat<SH_PATTERN_COUNT;pat++)for(unsigned seed=1;seed<=8;seed++){
  SHRun g;sh_defaults(&p);p.unlocked=63;sh_start(&g,&p,mode,seed*991);g.phase=SH_LIVE;g.spawn_radius=200*SH_Q;g.sides=(uint8_t)sides;sh_build_pattern(&g,pat,sides);g.spawn_radius=2000000;
  for(unsigned t=0;t<SH_HZ*35&&g.row_count;t++){sh_step(&g,&p,pilot(&g));if(g.phase==SH_DEAD){fprintf(stderr,"No witness mode=%u sides=%u pattern=%u seed=%u t=%u radius=%d angle=%u\n",mode,sides,pat,seed,t,g.rows[0].radius,g.angle);return 1;}}assert(!g.row_count&&!g.overflow);
 }
 /* Full-length games use the normal generator and geometrical collisions. */
 for(unsigned mode=0;mode<6;mode++)for(unsigned seed=1;seed<=5;seed++){
  SHRun g;sh_defaults(&p);p.unlocked=63;sh_start(&g,&p,mode,seed*991);unsigned events=0;
  for(unsigned t=0;t<SH_HZ*390;t++){events|=sh_step(&g,&p,pilot(&g));if(g.phase==SH_DEAD){fprintf(stderr,"Endurance collision mode=%u seed=%u t=%u pattern=%u angle=%u\n",mode,seed,t,g.last_pattern,g.angle);return 1;}assert(g.row_count<=SH_ROWS&&!g.overflow);}
  assert(events&SH_EVENT_COMPLETE);assert(p.best[mode]>380*SH_HZ);assert(g.mode==6);assert(p.cleared&(1u<<mode));
 }
 /* Frontal collision kills; pushing a wall's side only stops rotation. */
 SHRun g;sh_defaults(&p);sh_start(&g,&p,0,123);g.phase=SH_LIVE;g.spawn_radius=2000000;g.row_count=1;g.rows[0]=(SHRow){35*SH_Q,8*SH_Q,0,0,6,63};assert(sh_collision(&g,5000));assert(sh_step(&g,&p,0)&SH_EVENT_DEATH);uint32_t t=g.ticks;for(int i=0;i<100;i++)sh_step(&g,&p,3);assert(g.ticks==t);
 /* Across the turn seam and along a side: movement is clamped, not fatal. */
 sh_start(&g,&p,0,123);g.phase=SH_LIVE;g.spawn_radius=2000000;g.angle=5300;g.row_count=1;g.rows[0]=(SHRow){30*SH_Q,8*SH_Q,0,0,6,62};assert(!sh_collision(&g,g.angle));
 for(int i=0;i<8;i++){uint16_t old=g.angle;unsigned e=sh_step(&g,&p,SH_RIGHT);assert(!(e&SH_EVENT_DEATH));assert(!sh_collision(&g,g.angle));if(g.angle==old)break;}
 puts("Sine accuracy, 2160 pattern/shape/mode routes, 30 full 390s runs through endless, unlocks, transitions, collision and all-byte save corruption: passed.");return 0;
}
