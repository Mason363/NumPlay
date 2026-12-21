#include "../src/app.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static color_t picture[320*240];
static struct {uint32_t pre[8];color_t pixels[320*STRIP_H];uint32_t post[8];} guarded;
void *np_alloc(uint32_t n){(void)n;assert(!"Unexpected heap allocation");return NULL;}
void np_push(int x,int y,int w,int h,const color_t *p){assert(x==0&&w==320&&y>=0&&y+h<=240);memcpy(picture+y*320,p,(size_t)w*h*sizeof *p);for(unsigned i=0;i<8;i++)assert(guarded.pre[i]==0x1234abcd&&guarded.post[i]==0x1234abcd);}
static void bounds(const np_font_t *f,int x,int y,const char *s){for(unsigned j=0;s[j];j++){unsigned c=(unsigned char)s[j];assert(c>=f->first&&c<f->first+f->count);const np_glyph_t *g=&f->glyphs[c-f->first];if(g->w&&(x+g->x<0||x+g->x+g->w>320||y+g->y<0||y+g->y+g->h>240)){fprintf(stderr,"Clipped '%s' glyph=%c x=%d y=%d\n",s,c,x,y);assert(0);}x+=g->advance;}}
int sh_checked_text(const np_font_t *f,int x,int y,const char *s,color_t c,int a){bounds(f,x,y,s);return gfx_text(f,x,y,s,c,a);}
void sh_checked_center(const np_font_t *f,int x,int y,const char *s,color_t c,int a){bounds(f,x-gfx_text_width(f,s)/2,y,s);gfx_text_center(f,x,y,s,c,a);}
void sh_checked_right(const np_font_t *f,int x,int y,const char *s,color_t c,int a){bounds(f,x-gfx_text_width(f,s),y,s);gfx_text_right(f,x,y,s,c,a);}
static void draw(SHApp *a,const char *name){sh_prepare(a);assert(a->poly_count<SH_POLYS);gfx_render(sh_draw,a,0,240);if(name){FILE *f=fopen(name,"wb");assert(f);fprintf(f,"P6\n320 240\n255\n");for(unsigned i=0;i<320*240;i++){unsigned c=picture[i];fputc(((c>>11)&31)*255/31,f);fputc(((c>>5)&63)*255/63,f);fputc((c&31)*255/31,f);}fclose(f);}}
static unsigned pilot(const SHRun *g){int closest=INT32_MAX;uint16_t target=g->angle;for(unsigned i=0;i<g->row_count;i++){const SHRow *r=&g->rows[i];if(r->radius+r->thickness>=28*SH_Q&&r->radius<closest){closest=r->radius;target=r->target;}}int d=(int16_t)(target-g->angle);return d>280?SH_RIGHT:d< -280?SH_LEFT:0;}
int main(void){
 for(unsigned i=0;i<8;i++)guarded.pre[i]=guarded.post[i]=0x1234abcd;gfx_buf=guarded.pixels;SHApp a={0};sh_defaults(&a.profile);sh_start(&a.run,&a.profile,0,123);
 draw(&a,"menu.ppm");for(int screen=0;screen<=SH_UI_SAVE_ERROR;screen++){a.screen=screen;for(int sel=0;sel<(screen==SH_UI_LEVELS?6:5);sel++){a.selected=sel;for(int cf=1;cf<=2;cf++){a.confirm=cf;draw(&a,NULL);}}}
 for(unsigned mode=0;mode<6;mode++){a.screen=SH_UI_LEVELS;a.selected=(int)mode;char name[40];snprintf(name,sizeof name,"mode-%u.ppm",mode);draw(&a,name);a.profile.unlocked=63;sh_start(&a.run,&a.profile,mode,9191);a.screen=SH_UI_GAME;
  for(unsigned i=0;i<120*12;i++){sh_step(&a.run,&a.profile,pilot(&a.run));if(i%60==0)draw(&a,NULL);}snprintf(name,sizeof name,"play-%u.ppm",mode);draw(&a,name);
  a.run.phase=SH_DEAD;draw(&a,"death.ppm");a.run.phase=SH_TRANSITION;for(unsigned next=3;next<=6;next++){a.run.next_mode=next;draw(&a,NULL);}
 }
 a.screen=SH_UI_HELP;draw(&a,"help.ppm");a.screen=SH_UI_PAUSE;draw(&a,"pause.ppm");a.screen=SH_UI_CREDITS;draw(&a,"credits.ppm");
 a.screen=SH_UI_GAME;sh_start(&a.run,&a.profile,0,42);FILE *f=fopen("motion.raw","wb");assert(f);for(unsigned i=0;i<120*12;i++){sh_step(&a.run,&a.profile,pilot(&a.run));if(i%4==0){draw(&a,NULL);fwrite(picture,sizeof picture,1,f);}}fclose(f);
 puts("All UI states/modes, bounded glyphs and guarded strip RAM passed; real engine motion captured.");return 0;
}
