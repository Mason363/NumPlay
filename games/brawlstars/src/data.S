/* data.bin (tools/pack.py) in the app's read-only data */
#ifndef DATA_BIN
#define DATA_BIN "src/data.bin"
#endif
#ifdef __APPLE__
  .const_data
  .p2align 2
  .globl _bs_data_bin
_bs_data_bin:
  .incbin DATA_BIN
  .globl _bs_data_bin_end
_bs_data_bin_end:
  .p2align 2
#else
  .section .rodata.bs_data,"a"
  .balign 4
  .global bs_data_bin
bs_data_bin:
  .incbin DATA_BIN
  .global bs_data_bin_end
bs_data_bin_end:
  .balign 4
#endif
#ifdef __ELF__
  .section .note.GNU-stack,"",%progbits
#endif
