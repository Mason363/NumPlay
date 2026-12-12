@ NumPlay Studio's start code for an app installed straight to a NumWorks (install.js), in place of the eadk.o
@ NumWorks' installer links with every .nwa: the same symbols, doing the same, written for NumPlay (GPL-3.0).
@ eadk.o is built from it by tools/eadk.sh; tests/test_install.py checks the two agree.
@
@ What each does is Epsilon's interface for apps (API level 0): a system call (SVC) by number for most
@ (ion/src/device/shared/drivers/svcall.h), its result in r0 (r0 and r1 for 64 bits), and the text drawn through
@ the first entry of the userland's trampoline, which the link script places at _userland_trampoline_address.
@ The newlib stubs and the C runtime's start (.data copied, .bss zeroed, then main) are the usual ones.
@ eadk_keyboard_pop_state keeps the C++ name eadk.o gives it, so an app links the same with either.

  .syntax unified
  .cpu cortex-m7
  .fpu fpv5-sp-d16
  .thumb
  .eabi_attribute Tag_ABI_VFP_args, 1
  .eabi_attribute Tag_ABI_align_needed, 1
  .eabi_attribute Tag_ABI_align_preserved, 1
  .eabi_attribute Tag_ABI_enum_size, 1
  .eabi_attribute Tag_ABI_PCS_wchar_t, 4
  .eabi_attribute Tag_ABI_FP_denormal, 1
  .eabi_attribute Tag_ABI_FP_exceptions, 1
  .eabi_attribute Tag_ABI_FP_number_model, 3

  .macro fn name
  .section .text.\name,"ax",%progbits
  .global \name
  .type \name, %function
  .thumb_func
  .align 1
\name:
  .endm

  @ a system call that returns nothing, or r0 (r0 and r1)
  .macro svc_plain name, n
  fn \name
  svc \n
  bx lr
  .size \name, .-\name
  .endm
  @ ...or a byte, or a halfword
  .macro svc_byte name, n
  fn \name
  svc \n
  uxtb r0, r0
  bx lr
  .size \name, .-\name
  .endm
  .macro svc_half name, n
  fn \name
  svc \n
  uxth r0, r0
  bx lr
  .size \name, .-\name
  .endm

  svc_byte eadk_backlight_brightness, 1
  svc_plain eadk_backlight_set_brightness, 2
  svc_plain eadk_display_pull_rect, 18
  svc_plain eadk_display_push_rect, 19
  svc_plain eadk_display_push_rect_uniform, 20
  svc_byte eadk_display_wait_for_vblank, 21
  svc_half eadk_event_get, 23
  svc_plain _Z23eadk_keyboard_pop_statev, 33
  svc_plain eadk_keyboard_scan, 34
  svc_plain eadk_random, 45
  svc_plain eadk_timing_millis, 48
  svc_plain eadk_timing_msleep, 49
  svc_plain eadk_timing_usleep, 50

  @ (text, point, large font, text color, background color): Epsilon's own, the trampoline's first entry; the
  @ fifth argument, on the stack, made a clean halfword
  fn eadk_display_draw_string
  ldrh ip, [sp]
  str ip, [sp]
  ldr ip, 1f
  ldr ip, [ip]
  bx ip
  .align 2
1:
  .word _userland_trampoline_address
  .size eadk_display_draw_string, .-eadk_display_draw_string

  @ the app's start: its .data from flash to RAM, its .bss zeroed, then main(0, NULL), which returns to Epsilon
  fn _start
  ldr r0, 5f
  ldr r1, 5f+4
  ldr r2, 5f+8
1:
  cmp r0, r1
  bhs 2f
  ldrb r3, [r2], #1
  strb r3, [r0], #1
  b 1b
2:
  ldr r0, 5f+12
  ldr r1, 5f+16
  movs r2, #0
3:
  cmp r0, r1
  bhs 4f
  strb r2, [r0], #1
  b 3b
4:
  movs r0, #0
  movs r1, #0
  b.w main
  .align 2
5:
  .word _data_section_start_ram
  .word _data_section_end_ram
  .word _data_section_start_flash
  .word _bss_section_start_ram
  .word _bss_section_end_ram
  .size _start, .-_start

  @ newlib's: the heap from _heap_start to _heap_end (past it: ENOMEM and -1, the end left where it went)
  fn _sbrk
  ldr r1, 1f
  ldr r2, [r1]
  add r0, r2
  str r0, [r1]
  ldr r1, 1f+4
  cmp r0, r1
  itttt cs
  movcs r2, #12
  ldrcs r3, 1f+8
  strcs r2, [r3]
  movcs r2, #-1
  mov r0, r2
  bx lr
  .align 2
1:
  .word heap_end
  .word _heap_end
  .word errno
  .size _sbrk, .-_sbrk

  .section .data._sbrk_heap_end,"aw",%progbits
  .align 2
heap_end:
  .word _heap_start

  .macro ret name, value
  fn \name
  .if \value < 0
  mov r0, #\value
  .else
  movs r0, #\value
  .endif
  bx lr
  .size \name, .-\name
  .endm
  ret _fstat, 0
  ret _isatty, 1
  ret _open, -1
  ret _read, 0
  ret _lseek, 0
  ret _close, -1

  @ (file, bytes, length): the bytes drawn at the top left, black on white; all of them written
  fn _write
  push {r4, lr}
  sub sp, #8
  mov r4, r2
  mov r0, r1
  movs r1, #0
  movs r2, #0
  movs r3, #0
  movw ip, #0xFFFF
  str ip, [sp]
  bl eadk_display_draw_string
  mov r0, r4
  add sp, #8
  pop {r4, pc}
  .size _write, .-_write

  @ the data installed with the app, if any (nwlink's --external-data)
  .section .data.eadk_external_data,"aw",%progbits
  .global eadk_external_data
  .type eadk_external_data, %object
  .align 2
eadk_external_data:
  .word _eadk_external_data_start
  .size eadk_external_data, 4
  .section .data.eadk_external_data_size,"aw",%progbits
  .global eadk_external_data_size
  .type eadk_external_data_size, %object
  .align 2
eadk_external_data_size:
  .word _eadk_external_data_size
  .size eadk_external_data_size, 4
