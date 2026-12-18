#include <printf.h>
#include <libfdt.h>
#include <panic.h>

#include "memory.h"

[[noreturn]] void kernel_entry(unsigned long hartid, void *fdt) {
  printf("Starting kernel on hart %lu with fdt at %p\n", hartid, fdt);

  init_early_page_table();
  apply_early_page_table();

  int fdt_ok = fdt_check_header(fdt);
  if (fdt_ok != 0) {
    PANIC("invalid FDT: %s\n", fdt_strerror(fdt_ok));
  }
  discover_memory(fdt);
  dump_memory_info();
  struct page *page1 = alloc_page();
  struct page *page2 = alloc_page();
  struct page *page3 = alloc_page();
  printf("Allocated page1 at %p, page2 at %p page 3 at %p\n", page1, page2, page3);
  dump_memory_info();

  free_page(page1);
  printf("Freed page1 at %p\n", page1);
  dump_memory_info();

  free_page(page2);
  printf("Freed page2 at %p\n", page2);
  dump_memory_info();

  free_page(page3);
  printf("Freed page2 at %p\n", page2);
  dump_memory_info();

  // Initialize the kernel and enter the main loop
  while (1) {
    __asm__ volatile("wfi");
  }
}
