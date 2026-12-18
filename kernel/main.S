.section .text
.globl _kernel_main
_kernel_main:
  la sp, __stack_top
  j kernel_main
