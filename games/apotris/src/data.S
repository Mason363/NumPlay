/* data.bin (tools/pack.py, packed) in read-only flash, apo_data to apo_data_end */
#ifdef __APPLE__
  .const_data
  .p2align 2
  .globl _apo_data
  .globl _apo_data_end
_apo_data:
  .incbin DATA_BIN
_apo_data_end:
  .p2align 2
#else
  .section .rodata.apo_data,"a"
  .balign 4
  .global apo_data
  .global apo_data_end
apo_data:
  .incbin DATA_BIN
apo_data_end:
  .balign 4
#endif
#ifdef __ELF__
  .section .note.GNU-stack,"",%progbits
#endif
