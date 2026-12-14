/* data.bin (tools/pack.py) in read-only flash */
#ifdef __APPLE__
  .const_data
  .p2align 2
  .globl _zt_data
_zt_data:
  .incbin DATA_BIN
  .p2align 2
#else
  .section .rodata.zt_data,"a"
  .balign 4
  .global zt_data
zt_data:
  .incbin DATA_BIN
  .balign 4
#endif
#ifdef __ELF__
  .section .note.GNU-stack,"",%progbits
#endif
