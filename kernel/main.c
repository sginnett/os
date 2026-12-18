#include <printf.h>
#include <libfdt.h>
#include <panic.h>
#include <stdint.h>

#include "memory.h"

static inline virt_addr_t read_pc() {
  virt_addr_t ret;
  __asm__ volatile("auipc %0, 0" : "=r"(ret));
  return ret;
}

extern char __kernel_start[];
extern char __kernel_end[];

extern phys_addr_t kernel_phys_addr_start;
extern phys_addr_t kernel_phys_addr_end;

extern phys_addr_t fdt_phys_addr;
extern size_t boot_hartid;

// demonstrate that code isn't fully position independent by using a global
// variable holding pointers
char *test[] = {"some", "strings", "are", "here"};

[[noreturn]] void kernel_main() {
  size_t hartid = boot_hartid;
  void *fdt = (void *)phys_addr_to_virt_addr(fdt_phys_addr);
  printf("Starting kernel on hart %lu with fdt at %p\n", hartid, fdt);
  virt_addr_t pc = read_pc();
  printf("Current PC: %p\n", (void *)pc);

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

  free_page(page1);
  printf("Freed page1 at %p\n", page1);

  free_page(page2);
  printf("Freed page2 at %p\n", page2);

  free_page(page3);
  printf("Freed page2 at %p\n", page2);
  dump_memory_info();

  pc = read_pc();
  printf("Current PC: %p\n", (void *)pc);

  // Yay!!
  printf("addr of strings[1]: %p\n", (void *)test[1]);

  // Initialize the kernel and enter the main loop
  while (1) {
    __asm__ volatile("wfi");
  }
}
