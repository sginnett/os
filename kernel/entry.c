#include <printf.h>
#include <libfdt.h>

#include "memory.h"

[[noreturn]] void kernel_entry(unsigned long hartid, void *fdt) {
  printf("Starting kernel on hart %lu with fdt at %p\n", hartid, fdt);

  int fdt_ok = fdt_check_header(fdt);
  if (fdt_ok != 0) {
    printf("invalid FDT: %s\n", fdt_strerror(fdt_ok));
  } else {
    discover_memory(fdt);
    dump_memory_info();
  }

  // Initialize the kernel and enter the main loop
  while (1) {
    __asm__ volatile("wfi");
  }
}
