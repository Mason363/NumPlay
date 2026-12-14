#ifndef DATA_BIN
#define DATA_BIN "src/data.bin"
#endif
#ifdef __APPLE__
.section __DATA,__const
.balign 4
.globl _goi_data_bin
_goi_data_bin:
.incbin DATA_BIN
#else
.section .rodata
.balign 4
.global goi_data_bin
goi_data_bin:
.incbin DATA_BIN
#endif
