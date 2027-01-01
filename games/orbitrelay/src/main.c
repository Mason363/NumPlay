#include <eadk.h>
#include <string.h>
#include "app.h"
#include "../../common/epsilon_app.h"
#include "../../common/epsilon_files.h"
#include "storage.h"
const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name")))="Orbit Relay";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level")))=0;
void np_push(int x,int y,int w,int h,const color_t *p){eadk_display_push_rect((eadk_rect_t){x,y,w,h},p);}
static color_t strip[320*STRIP_H];
static SHApp app;
uint32_t perf_frames,perf_max,perf_play_max;
#define KEY(k) (UINT64_C(1)<<(k))
static bool save(void){if(!app.dirty)return true;if(!sh_storage_save(&app.profile))return false;app.dirty=false;return true;}
static void failed(bool exit){app.save_return=app.screen;app.exit_after_save=exit;app.screen=SH_UI_SAVE_ERROR;app.selected=0;}
static void start(uint32_t now){unsigned mode=app.profile.selected;sh_start(&app.run,&app.profile,mode,app.profile.seed^now);app.screen=SH_UI_GAME;app.dirty=true;}
static void ask(int kind){app.confirm=kind;app.return_to=app.screen;app.screen=SH_UI_CONFIRM;app.selected=1;}
int main(void){
 np_app_begin();color_t *old=gfx_buf;gfx_buf=strip;memset(&app,0,sizeof app);sh_defaults(&app.profile);sh_storage_load(&app.profile);
 uint64_t stale=eadk_keyboard_scan(),previous=0,repeating=0;uint32_t now=eadk_timing_millis(),last=now,draw_at=now,accum=0,ui_accum=0,repeat_at=0;unsigned period=epsilon_slow_model()?33:16;
 while(!app.quit){
  now=eadk_timing_millis();unsigned elapsed=SH_MIN(now-last,100u);last=now;ui_accum+=elapsed*SH_HZ;app.ui_time+=ui_accum/1000;ui_accum%=1000;
  uint64_t raw=eadk_keyboard_scan();stale&=raw;uint64_t keys=raw&~stale,hit=keys&~previous;previous=keys;
  uint64_t arrows=keys&(KEY(eadk_key_left)|KEY(eadk_key_right)|KEY(eadk_key_up)|KEY(eadk_key_down));
  if(arrows!=repeating){repeating=arrows;repeat_at=now+340;}else if(app.screen!=SH_UI_GAME&&arrows&&(int32_t)(now-repeat_at)>=0){hit|=arrows;repeat_at=now+125;}
  bool ok=hit&(KEY(eadk_key_ok)|KEY(eadk_key_exe)),back=hit&KEY(eadk_key_back);int dx=!!(hit&KEY(eadk_key_right))-!!(hit&KEY(eadk_key_left)),dy=!!(hit&KEY(eadk_key_down))-!!(hit&KEY(eadk_key_up));int before=app.screen;
  if(app.screen!=SH_UI_SAVE_ERROR&&(raw&(KEY(eadk_key_home)|KEY(eadk_key_on_off)))){if(save()){app.quit=true;continue;}failed(true);ok=back=false;dx=dy=0;}
  switch(app.screen){
  case SH_UI_TITLE:
   if(dx||dy)app.selected=(app.selected+dx+dy+5)%5;
   if(back)ask(2);else if(ok){if(app.selected==0){app.screen=SH_UI_LEVELS;app.selected=app.profile.selected;}else if(app.selected==1)app.screen=SH_UI_RECORDS;else if(app.selected==2){app.return_to=SH_UI_TITLE;app.screen=SH_UI_HELP;}else if(app.selected==3){app.profile.effects^=1;app.dirty=true;}else app.screen=SH_UI_CREDITS;}
   break;
  case SH_UI_LEVELS:
   if(dx||dy)app.selected=(app.selected+dx+dy+6)%6;
   if(back){app.screen=SH_UI_TITLE;app.selected=0;}else if(ok&&sh_unlocked(&app.profile,app.selected)){app.profile.selected=(uint8_t)app.selected;start(now);}break;
  case SH_UI_GAME:
   if(back){if(app.run.phase==SH_DEAD){app.screen=SH_UI_LEVELS;app.selected=app.profile.selected;}else{app.screen=SH_UI_PAUSE;app.selected=0;}if(!save())failed(false);}
   else if(app.run.phase==SH_DEAD){if(ok&&app.run.dead_ticks>15)start(now);else if(dx){int m=app.profile.selected;do{m=(m+dx+6)%6;}while(!sh_unlocked(&app.profile,m));app.profile.selected=(uint8_t)m;app.screen=SH_UI_LEVELS;app.selected=m;app.dirty=true;}else{accum+=elapsed*SH_HZ;while(accum>=1000){sh_step(&app.run,&app.profile,0);accum-=1000;}}}
   else{unsigned in=0;if(keys&KEY(eadk_key_left))in|=SH_LEFT;if(keys&KEY(eadk_key_right))in|=SH_RIGHT;accum+=elapsed*SH_HZ;unsigned events=0;while(accum>=1000){events|=sh_step(&app.run,&app.profile,in);accum-=1000;}if(events)app.dirty=true;if(events&(SH_EVENT_DEATH|SH_EVENT_COMPLETE|SH_EVENT_MODE))if(!save())failed(false);}
   break;
  case SH_UI_PAUSE:
   if(dy||dx)app.selected=(app.selected+dy+dx+5)%5;
   if(back||(ok&&app.selected==0))app.screen=SH_UI_GAME;
   else if(ok){if(app.selected==1)start(now);else if(app.selected==2){app.return_to=SH_UI_PAUSE;app.screen=SH_UI_HELP;}else if(app.selected==3){app.screen=SH_UI_LEVELS;app.selected=app.profile.selected;}else ask(2);}break;
  case SH_UI_RECORDS:if(back){app.screen=SH_UI_TITLE;app.selected=1;}else if(hit&KEY(eadk_key_exe))ask(1);break;
  case SH_UI_HELP:if(back||ok){app.screen=app.return_to;app.selected=app.screen==SH_UI_PAUSE?2:2;}break;
  case SH_UI_CREDITS:if(back||ok){app.screen=SH_UI_TITLE;app.selected=4;}break;
  case SH_UI_CONFIRM:
   if(dx||dy)app.selected^=1;
   if(back||(ok&&app.selected==1)){app.screen=app.return_to;app.selected=0;}
   else if(ok){if(app.confirm==1){uint8_t effects=app.profile.effects;sh_defaults(&app.profile);app.profile.effects=effects;app.dirty=true;app.screen=SH_UI_RECORDS;if(!save())failed(false);}else if(save())app.quit=true;else failed(true);}break;
  case SH_UI_SAVE_ERROR:
   if(dy||dx)app.selected=(app.selected+dy+dx+3)%3;
   if(back||(ok&&app.selected==1)){app.screen=app.save_return;app.exit_after_save=false;}
   else if(ok&&app.selected==2)app.quit=true;
   else if(ok&&save()){if(app.exit_after_save)app.quit=true;else app.screen=app.save_return;}break;
  }
  if(before!=app.screen){accum=0;stale|=keys;previous=0;}
  if((int32_t)(now-draw_at)>=0){uint32_t started=eadk_timing_millis();sh_prepare(&app);eadk_display_wait_for_vblank();gfx_render(sh_draw,&app,0,240);uint32_t work=eadk_timing_millis()-started;perf_frames++;perf_max=SH_MAX(perf_max,work);if(app.screen==SH_UI_GAME&&app.run.phase==SH_LIVE)perf_play_max=SH_MAX(perf_play_max,work);draw_at=now+period;}
  eadk_timing_msleep(1);
 }
 gfx_buf=old;return np_app_end();
}
