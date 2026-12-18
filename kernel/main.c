#include <printf.h>
#include <libfdt.h>
#include <panic.h>
#include <stdint.h>
#include <proc.h>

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

void startup_task(void);

// Entry point for the kernel on the initial hart. Called after
// setting up the initial page table.
[[noreturn]] void kernel_main() {
  size_t hartid = boot_hartid;
  void *fdt = (void *)phys_addr_to_virt_addr(fdt_phys_addr);
  printf("Starting kernel on hart %lu with fdt at %p\n", hartid, fdt);
  virt_addr_t pc = read_pc();
  printf("Current PC: %p\n", (void *)pc);

  // Validate the FDT and discover device memory.
  // Setup the page allocator
  int fdt_ok = fdt_check_header(fdt);
  if (fdt_ok != 0) {
    PANIC("invalid FDT: %s\n", fdt_strerror(fdt_ok));
  }
  discover_memory(fdt);
  dump_memory_info();

  // Create the initial process and switch to it.
  struct proc *proc = create_process((virt_addr_t)startup_task);

  printf("Switching to process %zu at pc 0x%lx\n", proc->pid, (uintptr_t)startup_task);

  become_process(proc);
}

void startup_task(void) {
  printf("Startup task running on hart %zu\n", boot_hartid);

  while (1) {
    __asm__ volatile("wfi");
  }
}

