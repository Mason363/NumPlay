/* data.bin (tools/pack.py, packed) in read-only flash: apo_data, apo_data_size bytes */
#ifdef __APPLE__
  .const_data
  .p2align 2
  .globl _apo_data
_apo_data:
  .incbin DATA_BIN
apo_end:
  .p2align 2
  .globl _apo_data_size
_apo_data_size:
  .long apo_end - _apo_data
#else
  .section .rodata.apo_data,"a"
  .balign 4
  .global apo_data
apo_data:
  .incbin DATA_BIN
apo_end:
  .balign 4
  .global apo_data_size
apo_data_size:
  .word apo_end - apo_data
#endif
#ifdef __ELF__
  .section .note.GNU-stack,"",%progbits
#endif
