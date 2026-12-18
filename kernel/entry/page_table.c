#include <memory.h>
#include <panic.h>
// Early page table used to switch to virtual memory after kernel is loaded
// into physical memory.

static struct page_table EARLY_PAGE_TABLE;

static struct page_table KERNEL_SRC_EARLY_PAGE_TABLE;

extern char __kernel_start[] __attribute__((visibility("hidden")));
extern char __kernel_end[] __attribute__((visibility("hidden")));

void init_early_page_table() {
  // Identity map the first half of the address space
  for (size_t i = 0; i < PT_ENTRIES / 2; i++) {
    phys_addr_t addr = i * GIGA_PAGE_SIZE;
    ppn_t ppn = paddr_to_ppn(addr);
    EARLY_PAGE_TABLE.entries[i] = (ppn << PTE_PPN_SHIFT) | PTE_R | PTE_W | PTE_X | PTE_V;
  }

  printf("Mapping physical addresses to kernel space starting at %p", (void *)PHYS_TO_VADDR_OFFSET);
  // Map the first 64 GiB of physical memory to the kernel virtual address space
  for (size_t i = 0; i < 64; i++) {
    phys_addr_t addr = i * GIGA_PAGE_SIZE;
    ppn_t ppn = paddr_to_ppn(addr);
    EARLY_PAGE_TABLE.entries[i + PT_ENTRIES/2] = (ppn << PTE_PPN_SHIFT) | PTE_R | PTE_W | PTE_G | PTE_V;
  }

  size_t i = PT_ENTRIES - 2;
  phys_addr_t src_page_table_addr = (phys_addr_t)&KERNEL_SRC_EARLY_PAGE_TABLE;
  ppn_t src_pt_ppn = paddr_to_ppn(src_page_table_addr);
  // No permission bits -> link to next level page table
  EARLY_PAGE_TABLE.entries[i] = (src_pt_ppn << PTE_PPN_SHIFT) | PTE_G | PTE_V;

  // The kernel loaded to a gigapage aligned address, so we need
  // to use megapages to map it
  phys_addr_t kernel_start_addr = (phys_addr_t)&__kernel_start;
  phys_addr_t kernel_end_addr = (phys_addr_t)&__kernel_end;
  size_t kernel_size = kernel_end_addr - kernel_start_addr;
  if (!is_aligned(kernel_start_addr, MEGA_PAGE_SIZE)) {
    PANIC("Kernel start address is not aligned to megapage boundary");
  } else if (kernel_size > GIGA_PAGE_SIZE) {
    PANIC("Kernel size exceeds Gigapage size");
  }

  printf("Mapping kernel from physical address %p to virtual address %p\n", (void *)kernel_start_addr, (void *)KERNEL_VADDR_START);
  for (i = 0; i * MEGA_PAGE_SIZE < kernel_size; i++) {
    phys_addr_t base_addr = kernel_start_addr + i * MEGA_PAGE_SIZE;
    ppn_t base_ppn = paddr_to_ppn(base_addr);
    KERNEL_SRC_EARLY_PAGE_TABLE.entries[i] = (base_ppn << PTE_PPN_SHIFT) | PTE_G | PTE_R | PTE_W | PTE_X | PTE_V;
  }
}

void apply_early_page_table() {
  set_satp((phys_addr_t)&EARLY_PAGE_TABLE);
}
