#ifndef DATA_BIN
#define DATA_BIN "src/data.bin"
#endif
#ifdef __APPLE__
.section __DATA,__const
.balign 4
.globl _bstar_data_bin
_bstar_data_bin:
.incbin DATA_BIN
#else
.section .rodata
.balign 4
.global bstar_data_bin
bstar_data_bin:
.incbin DATA_BIN
#endif
