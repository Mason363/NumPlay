#include "game.h"
#include <string.h>
static void put(uint8_t *b,uint32_t v){for(unsigned k=0;k<4;k++)b[k]=(uint8_t)(v>>(k*8));}
static uint32_t get(const uint8_t *b){return b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
static uint32_t crc(const uint8_t *b,unsigned n){uint32_t c=~0u;while(n--){c^=*b++;for(unsigned k=0;k<8;k++)c=(c>>1)^(0xedb88320u&-(c&1));}return ~c;}
void sh_encode(const SHProfile *p,uint8_t b[SH_SAVE_BYTES]){memset(b,0,SH_SAVE_BYTES);memcpy(b,"ORL1",4);for(unsigned i=0;i<6;i++){put(b+4+i*4,p->best[i]);put(b+28+i*4,p->last[i]);put(b+52+i*4,p->attempts[i]);}put(b+76,p->seed);b[80]=p->unlocked;b[81]=p->cleared;b[82]=p->selected;b[83]=p->effects;put(b+92,crc(b,92));}
bool sh_decode(SHProfile *p,const uint8_t *b,unsigned n){
 if(!b||n!=SH_SAVE_BYTES||memcmp(b,"ORL1",4)||get(b+92)!=crc(b,92)||b[80]>63||(b[80]&7)!=7||b[81]>63||b[82]>5||b[83]>1||!(b[80]&(1u<<b[82])))return false;
 SHProfile t;sh_defaults(&t);for(unsigned i=0;i<6;i++){t.best[i]=get(b+4+i*4);t.last[i]=get(b+28+i*4);t.attempts[i]=get(b+52+i*4);}t.seed=get(b+76);t.unlocked=b[80];t.cleared=b[81];t.selected=b[82];t.effects=b[83];*p=t;return true;
}
