#include "app.h"
#include <math.h>
#include <stdio.h>
static color_t white,black;
static void project(SHApp *a,float x,float y,int16_t *ox,int16_t *oy){
 float c=sh_cos(a->view_rotation)/16384.f,s=sh_sin(a->view_rotation)/16384.f;
 float xx=x*c-y*s,yy=x*s+y*c,depth=480.f+yy*a->tilt;
 *ox=(int16_t)(160+xx*a->zoom*480.f/depth);*oy=(int16_t)(120+yy*(1.f-a->tilt*a->tilt*.5f)*a->zoom*480.f/depth+a->pan);
}
static void poly(SHApp *a,unsigned n,const float *x,const float *y,color_t col){
 if(a->poly_count==SH_POLYS)return;SHPoly *p=&a->polys[a->poly_count++];p->color=col;p->count=(uint8_t)n;for(unsigned k=0;k<n;k++)project(a,x[k],y[k],&p->x[k],&p->y[k]);
}
static void wedge(SHApp *a,unsigned sides,uint16_t angle,unsigned i,float in,float out,color_t col){
 uint16_t u=(uint16_t)(angle+i*65536u/sides),v=(uint16_t)(angle+(i+1)*65536u/sides);float cu=sh_cos(u)/16384.f,su=sh_sin(u)/16384.f,cv=sh_cos(v)/16384.f,sv=sh_sin(v)/16384.f;
 float x[]={in*cu,out*cu,out*cv,in*cv},y[]={in*su,out*su,out*sv,in*sv};poly(a,4,x,y,col);
}
void sh_prepare(SHApp *a){
 unsigned m=a->screen==SH_UI_LEVELS?(unsigned)a->selected:a->run.mode;if(m>6)m=0;const SHMode *mdef=&sh_modes[SH_MIN(m,5)];
 bool playing=a->screen==SH_UI_GAME||a->screen==SH_UI_PAUSE||(a->screen==SH_UI_HELP&&a->return_to==SH_UI_PAUSE);
 uint32_t t=playing?a->run.fx_ticks:a->ui_time;unsigned cycle=(t/(SH_HZ*10))%3;
 uint32_t fg=mdef->colors[0],b1=mdef->colors[1],b2=mdef->colors[2];
 if(cycle==1){fg=gfx_lerp888(fg,0xffffff,65);b1=gfx_lerp888(b1,fg,12);b2=gfx_lerp888(b2,fg,5);}else if(cycle==2){b1=gfx_lerp888(b1,0x030609,60);b2=gfx_lerp888(b2,0x030609,60);}
 if(m==6){fg=0xacf1ff;b1=0x152d37;b2=0x061117;}else if(m==4&&a->run.stage_ticks>=60*SH_HZ&&playing){fg=0xd7d5ff;b1=0x565699;b2=0x3e3e77;}
 white=gfx_rgb(0xffffff);black=gfx_rgb(0x080a10);a->fg=gfx_rgb(fg);a->bg1=gfx_rgb(b1);a->bg2=gfx_rgb(b2);a->poly_count=0;
 unsigned beat=(t*mdef->bpm)%7200;float pulse=a->profile.effects?(1.f-beat/7200.f)*.035f:0;
 a->zoom=1.35f+pulse;a->tilt=playing&&a->profile.effects?sh_sin((uint16_t)(t*13))*.000012f:0;a->pan=0;
 a->view_rotation=playing?a->run.rotation:(uint16_t)(t*53);
 if(playing&&a->run.phase==SH_DEAD&&a->profile.effects){float dt=SH_MIN(a->run.dead_ticks,90)/90.f;a->zoom+=dt*.22f;}
 unsigned sides=playing?a->run.sides:6;if(sides<4||sides>6)sides=6;

 if(playing){
  for(unsigned i=0;i<a->run.row_count;i++){const SHRow *r=&a->run.rows[i];float rad=r->radius/256.f;if(rad>250||rad<0)continue;for(unsigned j=0;j<r->sides;j++)if(r->mask&(1u<<j))wedge(a,r->sides,r->angle,j,rad,rad+r->thickness/256.f,a->fg);}
 }else{for(unsigned i=0;i<6;i++){if(i!=1)wedge(a,6,10000,i,76,81,gfx_mix(a->bg1,a->fg,11));if(i!=4)wedge(a,6,0,i,136,141,gfx_mix(a->bg1,a->fg,6));}}
 for(unsigned i=0;i<6;i++)wedge(a,6,0,i,30,31,gfx_mix(a->bg2,a->fg,10));
 uint16_t angle=playing?a->run.angle:49152;float c=sh_cos(angle)/16384.f,s=sh_sin(angle)/16384.f;
 float x[]={36*c,29*c-3*s,29*c+3*s},y[]={36*s,29*s+3*c,29*s-3*c};poly(a,3,x,y,white);
}
/* Convex polygons rasterized directly into a 16-row strip. No framebuffer. */
static void paint(const SHPoly *p){
 int top=240,bottom=-1;for(unsigned k=0;k<p->count;k++){top=SH_MIN(top,p->y[k]);bottom=SH_MAX(bottom,p->y[k]);}top=SH_MAX(top,gfx_y0);bottom=SH_MIN(bottom,gfx_y1-1);
 for(int y=top;y<=bottom;y++){int lo=INT32_MAX,hi=INT32_MIN;for(unsigned k=0;k<p->count;k++){unsigned j=(k+1)%p->count;int y1=p->y[k],y2=p->y[j];if(y1==y2)continue;if((2*y+1>=2*y1&&2*y+1<2*y2)||(2*y+1>=2*y2&&2*y+1<2*y1)){
    int x=p->x[k]*256+(p->x[j]-p->x[k])*(2*y+1-2*y1)*128/(y2-y1);lo=SH_MIN(lo,x);hi=SH_MAX(hi,x);
   }}if(lo<=hi){int x0=(lo+255)/256,x1=hi/256;x0=SH_MAX(0,x0);x1=SH_MIN(319,x1);if(x0<=x1)gfx_fill(x0,y,x1-x0+1,1,p->color);}
 }
}
static void center(const np_font_t *f,int y,const char *s,color_t c){if(gfx_text_width(f,s)>304)f=&sh_font_body;if(gfx_text_width(f,s)>304)f=&sh_font_small;gfx_text_center(f,160,y,s,c,256);}
static void foot(const char *s){center(&sh_font_small,228,s,white);}
static void heading(const char *s){gfx_fill_alpha(0,0,320,44,black,210);center(&sh_font_title,31,s,white);}
static void item(int y,const char *s,bool selected){if(selected){gfx_fill(38,y-14,244,22,white);center(&sh_font_body,y+2,s,black);}else center(&sh_font_body,y+2,s,white);}
static void dim(void){gfx_fill_alpha(0,0,320,240,black,218);}
void sh_draw(void *ctx){
 SHApp *a=ctx;gfx_fill(0,0,320,240,a->bg2);
 for(int x=0;x<320;x+=16) for(int y=0;y<240;y+=16) gfx_fill(x,y,1,1,a->bg1);
 for(unsigned i=0;i<a->poly_count;i++)paint(&a->polys[i]);char time[16],s[64];
 switch(a->screen){
 case SH_UI_TITLE:
  gfx_fill_alpha(0,0,320,240,black,100);gfx_fill(20,25,4,42,a->fg);gfx_text(&sh_font_big,34,55,"ORBIT RELAY",white,256);gfx_text(&sh_font_small,36,73,"FLIGHT CONTROL",a->fg,256);
  item(104,"PLAY",a->selected==0);item(128,"RECORDS",a->selected==1);item(152,"HOW TO PLAY",a->selected==2);item(176,a->profile.effects?"EFFECTS: FULL":"EFFECTS: REDUCED",a->selected==3);item(200,"CREDITS",a->selected==4);foot("OK SELECT    BACK EXIT");break;
 case SH_UI_LEVELS:{unsigned m=(unsigned)a->selected;bool locked=!sh_unlocked(&a->profile,m);
  center(&sh_font_small,19,"SELECT ROUTE",white);center(&sh_font_title,48,sh_modes[m].name,white);center(&sh_font_body,69,sh_modes[m].difficulty,a->fg);
  for(int k=0;k<13;k++){gfx_fill(30+k,120-k,2,k*2+1,white);gfx_fill(288-k,120-k,2,k*2+1,white);}
  if(locked){center(&sh_font_body,179,"LOCKED",white);snprintf(s,sizeof s,"CLEAR %s TO UNLOCK",sh_modes[m-3].name);center(&sh_font_small,200,s,white);}
  else{sh_time(time,a->profile.best[m]);snprintf(s,sizeof s,"BEST %s",time);center(&sh_font_body,180,s,white);snprintf(s,sizeof s,"TARGET  %us",sh_goal_seconds[m]);center(&sh_font_small,201,(a->profile.cleared&(1u<<m))?"ROUTE CLEARED":s,white);}foot("LEFT / RIGHT    OK PLAY    BACK");break;}
 case SH_UI_GAME:
  gfx_fill_alpha(185,0,135,39,black,170);gfx_text_right(&sh_font_small,310,13,"TIME",white,256);sh_time(time,a->run.ticks);gfx_text_right(&sh_font_title,310,33,time,white,256);
  sh_time(time,a->profile.best[a->run.origin]);snprintf(s,sizeof s,"BEST %s",time);gfx_text(&sh_font_small,8,15,s,white,256);
  if(a->run.phase==SH_DEAD){gfx_fill_alpha(0,45,320,56,black,230);center(&sh_font_title,68,"GAME OVER",white);snprintf(s,sizeof s,"LAST %s",(sh_time(time,a->run.ticks),time));center(&sh_font_body,91,s,a->fg);gfx_fill_alpha(0,182,320,58,black,230);center(&sh_font_body,204,"OK TRY AGAIN",white);foot("LEFT/RIGHT LEVEL   BACK MENU");}
  else if(a->run.phase==SH_READY){center(&sh_font_title,74,"GET READY",white);foot("LEFT / RIGHT TO ROTATE");}
  else if(a->run.phase==SH_TRANSITION){center(&sh_font_title,74,a->run.next_mode==6?"DEEP SPACE":"ROUTE CLEARED",white);center(&sh_font_body,193,a->run.next_mode==6?"ENDLESS":sh_modes[a->run.next_mode].name,white);}
  else if(a->run.notice)center(&sh_font_body,206,"ROUTE CLEARED",white);
  else{gfx_fill_alpha(0,222,320,18,black,128);center(&sh_font_small,234,a->run.mode==6?"ENDLESS":sh_modes[a->run.mode].name,white);}break;
 case SH_UI_PAUSE:
  dim();heading("PAUSED");item(78,"RESUME",a->selected==0);item(107,"RESTART",a->selected==1);item(136,"HOW TO PLAY",a->selected==2);item(165,"LEVEL SELECT",a->selected==3);item(194,"QUIT",a->selected==4);foot("OK SELECT    BACK RESUME");break;
 case SH_UI_RECORDS:
  dim();heading("RECORDS");for(unsigned m=0;m<6;m++){int y=66+m*24;gfx_text(&sh_font_small,12,y,sh_modes[m].name,white,256);sh_time(time,a->profile.best[m]);gfx_text_right(&sh_font_body,307,y,sh_unlocked(&a->profile,m)?time:"LOCKED",a->fg,256);}foot("EXE CLEAR RECORDS    BACK RETURN");break;
 case SH_UI_HELP:
  dim();heading("HOW TO PLAY");center(&sh_font_body,71,"LEFT / RIGHT",a->fg);center(&sh_font_small,91,"MOVE AROUND THE CENTRE.",white);center(&sh_font_small,109,"PASS THROUGH THE GAPS.",white);center(&sh_font_small,127,"DO NOT LET A WALL REACH YOU.",white);
  center(&sh_font_body,157,"FLIGHT TARGET",a->fg);center(&sh_font_small,177,"CLEAR A ROUTE TO UNLOCK THE NEXT.",white);center(&sh_font_small,195,"BACK PAUSES. HOME SAVES/EXITS.",white);foot("OK / BACK RETURN");break;
 case SH_UI_CREDITS:
  dim();heading("ORBIT RELAY");center(&sh_font_body,77,"By Bobydeluxe",white);center(&sh_font_small,104,"NUMWORKS ARCADE GAME",a->fg);center(&sh_font_small,136,"PROGRAMMING AND DESIGN",white);center(&sh_font_small,155,"SIX FLIGHT ROUTES",white);center(&sh_font_small,180,"SIX MODES. NO AUDIO.",white);foot("OK / BACK RETURN");break;
 case SH_UI_CONFIRM:
  dim();heading(a->confirm==1?"CLEAR RECORDS?":"QUIT GAME?");center(&sh_font_small,87,a->confirm==1?"BEST TIMES AND UNLOCKS RESET.":"YOUR RECORDS WILL BE SAVED.",white);item(135,"YES",a->selected==0);item(170,"CANCEL",a->selected==1);foot("OK SELECT    BACK CANCEL");break;
 case SH_UI_SAVE_ERROR:
  dim();heading("SAVE FAILED");center(&sh_font_small,69,"NOT ENOUGH SPACE, OR STORAGE",white);center(&sh_font_small,86,"IS NOT AVAILABLE.",white);item(120,"RETRY SAVE",a->selected==0);item(150,"RETURN",a->selected==1);item(180,"EXIT WITHOUT SAVING",a->selected==2);foot("OK SELECT    BACK RETURN");break;
 }
}
