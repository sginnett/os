#include <printf.h>

[[noreturn]] void kernel_entry(unsigned long hartid, void *fdt) {
  printf("Starting kernel on hart %lu with fdt at %p\n", hartid, fdt);
  // Initialize the kernel and enter the main loop
  while (1) {
    __asm__ volatile("wfi");
  }
}
