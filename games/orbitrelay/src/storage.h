#ifndef SH_STORAGE_H
#define SH_STORAGE_H
#define SH_BACKUP_PREFIX "# Orbit Relay save\n# ORL1:"
static bool sh_storage_load(SHProfile *p){
 uint32_t size=0;const uint8_t *b=ef_read("orl.sav",&size);if(sh_decode(p,b,size))return true;
 b=ef_read("orl_save.py",&size);unsigned prefix=sizeof(SH_BACKUP_PREFIX)-1;
 if(!b||size!=prefix+SH_SAVE_BYTES*2+1||memcmp(b,SH_BACKUP_PREFIX,prefix)||b[size-1]!='\n')return false;
 uint8_t raw[SH_SAVE_BYTES];for(unsigned i=0;i<SH_SAVE_BYTES;i++){unsigned v=0;for(unsigned k=0;k<2;k++){unsigned c=b[prefix+i*2+k];if(c>='0'&&c<='9')c-='0';else if(c>='a'&&c<='f')c=c-'a'+10;else return false;v=v*16+c;}raw[i]=(uint8_t)v;}return sh_decode(p,raw,sizeof raw);
}
static bool sh_storage_save(const SHProfile *p){
 uint8_t raw[SH_SAVE_BYTES];sh_encode(p,raw);if(!ef_write("orl.sav",raw,sizeof raw))return false;
 static const char hex[]="0123456789abcdef";char backup[sizeof(SH_BACKUP_PREFIX)-1+SH_SAVE_BYTES*2+1];unsigned at=sizeof(SH_BACKUP_PREFIX)-1;memcpy(backup,SH_BACKUP_PREFIX,at);
 for(unsigned i=0;i<sizeof raw;i++){backup[at++]=hex[raw[i]>>4];backup[at++]=hex[raw[i]&15];}backup[at++]='\n';return ef_write("orl_save.py",backup,at);
}
#endif
