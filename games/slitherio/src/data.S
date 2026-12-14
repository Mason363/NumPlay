#ifndef DATA_BIN
#define DATA_BIN "src/data.bin"
#endif
#ifdef __APPLE__
.section __DATA,__const
.balign 4
.globl _slither_data_bin
_slither_data_bin:
.incbin DATA_BIN
#else
.section .rodata
.balign 4
.global slither_data_bin
slither_data_bin:
.incbin DATA_BIN
#endif
