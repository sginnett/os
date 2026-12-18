// First instructions executed by the CPU after firmware is done.
// Firmware passes kernel parameters in argument registers, so
// we must preserve them here.
.section .text.start
.globl _start  // visible to other statically linked .o objects
.hidden _start // Not visible across dynamic linker (.so) boundaries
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
  la sp, __stack_top
  call kernel_entry
loop:
  wfi
  j loop

.global goto_high_address
.hidden goto_high_address
goto_high_address:
  // Arguments:
  // a0: base address of kernel in virtual memory
  la t0, _start
  la t1, _kernel_main
  sub t1, t1, t0
  add a0, a0, t1
  jr a0
