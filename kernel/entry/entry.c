#include <memory.h>
#include <printf.h>
#include <panic.h>

extern char __kernel_start[] __attribute__((visibility("hidden")));
extern char __kernel_end[] __attribute__((visibility("hidden")));

phys_addr_t kernel_phys_addr_start;
phys_addr_t kernel_phys_addr_end;
phys_addr_t fdt_phys_addr;
size_t boot_hartid;

static bool first = true;

void goto_high_address(virt_addr_t kernel_vaddr_base);

static inline virt_addr_t read_pc() {
  virt_addr_t ret;
  __asm__ volatile("auipc %0, 0" : "=r"(ret));
  return ret;
}

[[noreturn]] void kernel_entry(size_t hartid, phys_addr_t fdt) {
  if (!first) {
    PANIC("kernel_entry called more than once");
  }
  first = false;
  printf("Starting kernel on hart %lu with fdt at %p\n", hartid, (void *)fdt);
  virt_addr_t pc = read_pc();
  printf("Current PC: %p\n", (void *)pc);

  if (pc < 0) {
    PANIC("Expected kernel to be loaded at low memory address");
  }

  kernel_phys_addr_start = (uintptr_t)&__kernel_start;
  kernel_phys_addr_end = (uintptr_t)&__kernel_end;
  boot_hartid = hartid;
  fdt_phys_addr = fdt;
  init_early_page_table();
  apply_early_page_table();

  printf("Jumping to kernel in high virtual address space at base %p\n", (void *)KERNEL_VADDR_START);
  goto_high_address(KERNEL_VADDR_START);

  PANIC("Failed to jump to kernel_main\n");
}
