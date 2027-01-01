#include "game.h"
#include <string.h>
#include <stdio.h>
#include <limits.h>

/* Simulation units: Q8 pixels, unsigned turns; the camera never enters physics. */
const SHMode sh_modes[6]={
 {"BEACON","TRAINING",68,460,0,96, {0x61e7d6,0x101f2b,0x07121b}},
 {"RELAY","CRUISE",88,450,18,108, {0xf6c382,0x251a26,0x170e19}},
 {"DRIFT","TURBULENCE",98,500,40,120, {0x93bdff,0x162941,0x0b1628}},
 {"COMET","HIGH SPEED",123,490,28,133, {0xfc947f,0x38212a,0x21121c}},
 {"PULSAR","CROSSFIRE",144,540,54,149, {0xceafff,0x291e3c,0x1b1129}},
 {"ECLIPSE","FINAL APPROACH",162,575,68,168, {0xe4f58d,0x203134,0x0e1e22}}
};
const uint8_t sh_goal_seconds[6]={30,45,50,45,55,60};
int sh_sin(uint16_t a){unsigned i=a>>6,f=a&63;return sh_sine[i]+((sh_sine[i+1]-sh_sine[i])*(int)f)/64;}
int sh_cos(uint16_t a){return sh_sin((uint16_t)(a+16384));}
uint32_t sh_random(SHRun *g){uint32_t x=g->seed;x^=x<<13;x^=x>>17;x^=x<<5;g->seed=x?x:0xa572ce41;return g->seed;}
void sh_defaults(SHProfile *p){memset(p,0,sizeof *p);p->unlocked=7;p->effects=1;p->seed=0x71498bad;}
bool sh_unlocked(const SHProfile *p,unsigned m){return m<6&&(p->unlocked&(1u<<m));}
static unsigned mi(const SHRun *g){return SH_MIN(g->mode,5);}
static void setup(SHRun *g,unsigned mode){g->mode=(uint8_t)mode;g->sides=mode==0?4:mode==1?5:6;g->row_count=0;g->spawn_radius=182*SH_Q;g->next_flip=240+(sh_random(g)%360);g->direction=1;g->last_pattern=255;g->spin=0;}
void sh_start(SHRun *g,SHProfile *p,unsigned mode,uint32_t seed){
 if(mode>=6||!sh_unlocked(p,mode))mode=0;memset(g,0,sizeof *g);g->seed=seed?seed:1;g->origin=(uint8_t)mode;g->phase=SH_READY;g->transition=72;g->angle=49152;setup(g,mode);p->selected=(uint8_t)mode;if(p->attempts[mode]!=UINT32_MAX)p->attempts[mode]++;p->seed=sh_random(g);
}
static int delta(uint16_t a,uint16_t b){return (int16_t)(b-a);}
static void row(SHRun *g,unsigned sides,unsigned hole,unsigned mask,uint16_t angle,int *last){
 uint16_t target=(uint16_t)(angle+((hole*2+1)*65536u)/(sides*2));
 if(*last>=0){unsigned travel=(unsigned)(delta((uint16_t)*last,target)<0?-delta((uint16_t)*last,target):delta((uint16_t)*last,target));
  /* Enough radial space to clear the entire cursor before the next turn. */
  unsigned speed=sh_modes[mi(g)].wall_speed,cursor=sh_modes[mi(g)].cursor_speed;
  unsigned gap=18*SH_Q+(uint64_t)speed*SH_Q*(travel+4200u)*360u/(cursor*65536u);
  g->spawn_radius+=gap;
 }
 if(g->row_count>=SH_ROWS){g->overflow=1;return;}
 SHRow *r=&g->rows[g->row_count++];r->radius=g->spawn_radius;r->thickness=8*SH_Q;r->angle=angle;r->target=target;r->sides=(uint8_t)sides;r->mask=(uint8_t)(mask&((1u<<sides)-1));*last=target;
}
void sh_build_pattern(SHRun *g,unsigned pattern,unsigned sides){
 if(sides<4||sides>6)sides=6;pattern%=SH_PATTERN_COUNT;unsigned h=sh_random(g)%sides;int d=(sh_random(g)&1)?1:-1,last=-1;
 uint16_t a=0;unsigned n=1,holes[8]={0};unsigned full=(1u<<sides)-1;
 switch(pattern){
 case SH_SOLO:n=1;break;
 case SH_TRIPLE:n=3;holes[1]=sides/2;break;
 case SH_SPIRAL:n=5;for(unsigned i=0;i<n;i++)holes[i]=i;break;
 case SH_BAT:n=4;holes[1]=1;holes[2]=sides-1;holes[3]=sides/2;break;
 case SH_LADDER:n=5;for(unsigned i=0;i<n;i++)holes[i]=i&1;break;
 case SH_STAIR:{n=6;unsigned v[]={0,3,4,1,2,5};memcpy(holes,v,sizeof v);break;}
 case SH_THREETWOONE:n=4;holes[1]=3;holes[2]=5;holes[3]=6;break;
 case SH_MULTIC:n=4;for(unsigned i=0;i<n;i++)holes[i]=i*2;break;
 case SH_DOUBLESPIRAL:n=6;for(unsigned i=0;i<n;i++)holes[i]=i<3?i:5-i;break;
 case SH_TWOSPIN:n=4;for(unsigned i=0;i<n;i++)holes[i]=(i&1)*2;break;
 case SH_FOURSPIN:n=5;for(unsigned i=0;i<n;i++)holes[i]=i*4;break;
 case SH_RAIN:n=5;for(unsigned i=0;i<n;i++)holes[i]=i&1;break;
 case SH_THREESPIN:n=4;for(unsigned i=0;i<n;i++)holes[i]=i*3;break;
 case SH_STAIR2:{n=6;unsigned v[]={0,1,2,1,0,5};memcpy(holes,v,sizeof v);break;}
 case SH_CAP:n=3;holes[1]=sides/2;holes[2]=sides/2+1;break;
 }
 for(unsigned i=0;i<n;i++){
  unsigned gap=(unsigned)((int)h+d*(int)holes[i]+48*(int)sides)%sides;
  unsigned mask=full^(1u<<gap);
  if(pattern==SH_SOLO||pattern==SH_BAT)mask&=~(1u<<((gap+1)%sides));
  if(pattern==SH_SPIRAL||pattern==SH_DOUBLESPIRAL)mask=(1u<<((gap+sides-2)%sides))|(1u<<((gap+sides-1)%sides));
  if(pattern==SH_RAIN){mask=0;for(unsigned k=0;k<sides;k++)if((k&1)!=(gap&1))mask|=1u<<k;mask&=~(1u<<gap);}
  row(g,sides,gap,mask,a,&last);
 }
 unsigned speed=sh_modes[mi(g)].wall_speed,cursor=sh_modes[mi(g)].cursor_speed;
 unsigned separation=24*SH_Q+speed*SH_Q*180/cursor+speed*SH_Q*65/1000;
 g->spawn_radius+=SH_MAX(76*SH_Q,separation);g->last_pattern=(uint8_t)pattern;g->spawn_count++;g->pattern_seen|=(uint16_t)(1u<<pattern);
}
typedef struct {int32_t x,y;} V;
static V polar(int32_t r,uint16_t a){return (V){r*sh_cos(a)/16384,r*sh_sin(a)/16384};}
static bool separated(const V *p,unsigned pn,const V *q,unsigned qn){
 for(unsigned i=0;i<pn;i++){V u=p[i],v=p[(i+1)%pn];int32_t ax=-(v.y-u.y),ay=v.x-u.x;int64_t lo=INT64_MAX,hi=INT64_MIN,lq=INT64_MAX,hq=INT64_MIN;
  for(unsigned j=0;j<pn;j++){int64_t t=(int64_t)ax*p[j].x+(int64_t)ay*p[j].y;if(t<lo)lo=t;if(t>hi)hi=t;}
  for(unsigned j=0;j<qn;j++){int64_t t=(int64_t)ax*q[j].x+(int64_t)ay*q[j].y;if(t<lq)lq=t;if(t>hq)hq=t;}
  if(hi<lq||hq<lo)return true;
 }return false;
}
bool sh_collision(const SHRun *g,uint16_t angle){
 V tip=polar(36*SH_Q,angle),b=polar(29*SH_Q,angle),w=polar(3*SH_Q,(uint16_t)(angle+16384));V tri[3]={tip,{b.x+w.x,b.y+w.y},{b.x-w.x,b.y-w.y}};
 for(unsigned i=0;i<g->row_count;i++){const SHRow *r=&g->rows[i];if(r->radius+r->thickness<28*SH_Q||r->radius>55*SH_Q)continue;
  for(unsigned j=0;j<r->sides;j++)if(r->mask&(1u<<j)){
   uint16_t a=(uint16_t)(r->angle+j*65536u/r->sides),z=(uint16_t)(r->angle+(j+1)*65536u/r->sides);int outer=r->radius+r->thickness;
   V q[4]={polar(r->radius,a),polar(outer,a),polar(outer,z),polar(r->radius,z)};
   if(!separated(tri,3,q,4)&&!separated(q,4,tri,3))return true;
  }
 }return false;
}
static unsigned nextpattern(SHRun *g){
 static const uint8_t pools[7][10]={
  {0,0,3,4,3,2,0,2,4,2},{2,3,8,11,4,8,11,3,2,4},{0,8,5,11,13,14,8,3,11,13},
  {3,4,6,11,14,5,6,8,5,14},{5,8,9,11,13,7,8,9,11,13},{7,5,10,11,12,13,14,8,13,14},
  {5,6,7,8,9,10,11,12,13,14}};
 unsigned p;do{p=pools[SH_MIN(g->mode,6)][sh_random(g)%10];}while(p==g->last_pattern);return p;
}
static unsigned record(SHRun *g,SHProfile *p){if(g->ticks>p->best[g->origin]){p->best[g->origin]=g->ticks;return SH_EVENT_RECORD;}return 0;}
unsigned sh_step(SHRun *g,SHProfile *p,unsigned input){
 if(g->phase==SH_DEAD){if(g->dead_ticks<65535)g->dead_ticks++;return 0;}
 g->fx_ticks++;if(g->notice)g->notice--;
 int step=(int)sh_modes[mi(g)].cursor_speed*65536/(360*SH_HZ);int move=((input&SH_RIGHT)!=0)-((input&SH_LEFT)!=0);move*=step;
 if(g->phase==SH_READY||g->phase==SH_TRANSITION){g->angle=(uint16_t)(g->angle+move);if(g->transition)--g->transition;else{if(g->phase==SH_TRANSITION){setup(g,g->next_mode);g->stage_ticks=0;}g->phase=SH_LIVE;}return 0;}
 g->ticks++;g->stage_ticks++;unsigned event=record(g,p);
 if(g->mode<6&&g->stage_ticks==sh_goal_seconds[g->mode]*SH_HZ){
  if(g->mode<6){unsigned bit=1u<<g->mode;p->cleared|=bit;g->cleared|=bit;event|=SH_EVENT_COMPLETE;g->notice=240;}
  if(g->mode<3||g->mode==5){g->next_mode=g->mode<3?g->mode+3:6;g->phase=SH_TRANSITION;g->transition=90;g->row_count=0;p->unlocked|=(g->next_mode<6?1u<<g->next_mode:0);return event|SH_EVENT_MODE;}
 }
 if((g->mode==3||g->mode==4)&&g->stage_ticks==90*SH_HZ){g->next_mode=g->mode+1;p->unlocked|=1u<<g->next_mode;g->phase=SH_TRANSITION;g->transition=90;g->row_count=0;return event|SH_EVENT_MODE;}
 unsigned speed=sh_modes[mi(g)].wall_speed;int dr=(int)(speed*SH_Q/SH_HZ);g->spawn_radius-=dr;
 for(unsigned i=0;i<g->row_count;){g->rows[i].radius-=dr;if(g->rows[i].radius+g->rows[i].thickness<22*SH_Q)g->rows[i]=g->rows[--g->row_count];else i++;}
 if(sh_collision(g,g->angle)){g->phase=SH_DEAD;g->dead_ticks=0;p->last[g->origin]=g->ticks;return event|SH_EVENT_DEATH;}
 if(move){uint16_t goal=(uint16_t)(g->angle+move);if(!sh_collision(g,goal))g->angle=goal;else{int lo=0,hi=256;for(int i=0;i<8;i++){int m=(lo+hi+1)/2;if(sh_collision(g,(uint16_t)(g->angle+move*m/256)))hi=m-1;else lo=m;}g->angle=(uint16_t)(g->angle+move*lo/256);}}
 if(g->spawn_radius<245*SH_Q){if((g->mode==2||g->mode==4)&&g->stage_ticks>=20*SH_HZ){unsigned cycle=(g->stage_ticks/(10*SH_HZ))%4;g->sides=cycle==2?5:cycle==3?4:6;}sh_build_pattern(g,nextpattern(g),g->sides);}
 if(--g->next_flip==0){g->direction=-g->direction;g->next_flip=(uint16_t)(240+sh_random(g)%420);if(g->mode==2||g->mode==6)g->spin=50;}
 int rot=(int)sh_modes[mi(g)].rotation_speed*65536/(360*SH_HZ);if(g->mode==6)rot=0;if(g->spin){rot+=600;g->spin--;}g->rotation=(uint16_t)(g->rotation+rot*g->direction);
 return event;
}
void sh_time(char out[16],uint32_t t){uint32_t sec=t/SH_HZ;if(sec>99999)sec=99999;snprintf(out,16,"%lu:%02lu",(unsigned long)sec,(unsigned long)((t%SH_HZ)*100/SH_HZ));}
