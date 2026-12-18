// First instructions executed by the CPU after firmware is done.
// Firmware passes kernel parameters in argument registers, so
// we must preserve them here.
.section .text.start
.globl _start
.global _restart
.global _high_addr_start
_start:
// Clear the .bss section
  la t0, __bss_start
  la t1, __bss_end
bss_clear_loop:
  bgeu t0, t1, bss_clear_done
  sd zero, 0(t0)
  addi t0, t0, 8
  j bss_clear_loop
bss_clear_done:
_high_addr_start:
  la sp, __stack_top
  call kernel_entry
loop:
  wfi
  j loop

_restart:
  jr a2
