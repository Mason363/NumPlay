#ifndef DATA_BIN
#define DATA_BIN "src/data.bin"
#endif
#ifdef __APPLE__
.section __DATA,__const
.balign 4
.globl _snakeio_data_bin
_snakeio_data_bin:
.incbin DATA_BIN
#else
.section .rodata
.balign 4
.global snakeio_data_bin
snakeio_data_bin:
.incbin DATA_BIN
#endif
