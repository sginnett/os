#pragma once

#include <stdint.h>
#include <stddef.h>

typedef uintptr_t phys_addr_t;
typedef intptr_t virt_addr_t;

/// Aligns a pointer up to the nearest multiple of alignment.
/// The alignment must be a power of two.
static inline uintptr_t align_up(uintptr_t ptr, size_t alignment) {
    return (ptr + alignment - 1) & ~(alignment - 1);
}

/// Aligns a pointer down to the nearest multiple of alignment.
/// The alignment must be a power of two.
static inline uintptr_t align_down(uintptr_t ptr, size_t alignment) {
  return ptr & ~(alignment - 1);
}

/// Tests whether a pointer is aligned to a given alignment.
/// The alignment must be a power of two.
static inline uintptr_t is_aligned(uintptr_t ptr, size_t alignment) {
  return (ptr & (alignment - 1)) == 0;
}

#define PAGE_SIZE 4096

/// A contiguous region of physical memory.
struct phy_memory_region {
  phys_addr_t start_phys_addr;
  size_t size;
};

/// Discover the system's available memory by parsing the FDT
void discover_memory(const void *fdt);

// Dumps the FDT's memory reservation map and /memory node(s) to the console,
// along with the current free page list.
void dump_memory_info();

// A page of memory, the smallest unit of memory that the hardware is
// capable of providing unique memory translation and/or protection
// for.
struct __attribute__((aligned(PAGE_SIZE))) page {
  uint8_t data[PAGE_SIZE];
};

// Allocates a single page of physical memory and returns a pointer to it.
struct page *alloc_page();

// Allocates a range of pages of physical memory and returns a pointer to it.
struct page *alloc_pages(size_t count);

// frees a single page of physical memory,
// returning it to the free page pool.
void free_page(struct page *page);

typedef uintptr_t ppn_t;
typedef intptr_t vpn_t;

typedef uintptr_t pte_t;

#define PT_ENTRIES (PAGE_SIZE / sizeof(pte_t))
#define PAGE_OFFSET_BITS 12
#define VA_BITS_PER_PT   9
#define PPN_BITS         44
#define PPN_MASK         (((1UL << PPN_BITS) - 1) << PAGE_OFFSET_BITS)

struct __attribute__((aligned(PAGE_SIZE))) page_table {
  pte_t entries[PT_ENTRIES];
};

#define SATP_SV39 (8UL << 60)

#define SUPER_PAGE_SIZE(n) (1 << (PAGE_OFFSET_BITS + VA_BITS_PER_PT * (n)))
#define MEGA_PAGE_SIZE SUPER_PAGE_SIZE(1)
#define GIGA_PAGE_SIZE SUPER_PAGE_SIZE(2)
#define TERA_PAGE_SIZE SUPER_PAGE_SIZE(3)
#define PETA_PAGE_SIZE SUPER_PAGE_SIZE(4)

#define PTE_V 1
#define PTE_R (1 << 1)
#define PTE_W (1 << 2)
#define PTE_X (1 << 3)
#define PTE_U (1 << 4)
#define PTE_G (1 << 5)
#define PTE_A (1 << 6)
#define PTE_D (1 << 7)
#define PTE_N (1UL << 63)
#define PTE_PPN_MASK (((1 << PPN_BITS) -1) << 10)
#define PTE_PPN_SHIFT 10

// Returns the physical page number (PPN) corresponding
// to a given physical address (PA).
static inline ppn_t paddr_to_ppn(phys_addr_t addr) {
  return (addr & PPN_MASK) >> PAGE_OFFSET_BITS;
}

// Sets the page table at the given physical address
// to the current active page table
static inline void set_satp(phys_addr_t page_table_addr) {
  ppn_t ppn = paddr_to_ppn(page_table_addr);
  uint64_t satp_value = SATP_SV39 | ppn;
  __asm__ volatile(
      "csrw satp, %0\n"
      // Clears tlb entries for the current hart
      // TODO: if using ASIDs, not always necessary
      "sfence.vma zero, zero\n"
      :: "r"(satp_value)
      : "memory"
    );
}

#define KERNEL_VADDR_START (-2L * GIGA_PAGE_SIZE)
#define PHYS_TO_VADDR_OFFSET (-1UL << 38)

static inline virt_addr_t phys_addr_to_virt_addr(phys_addr_t phys_addr) {
  return phys_addr + PHYS_TO_VADDR_OFFSET;
}

static inline phys_addr_t virt_addr_to_phys_addr(virt_addr_t virt_addr) {
  return virt_addr - PHYS_TO_VADDR_OFFSET;
}

// Construct the initial early page table for the kernel.
void init_early_page_table();

// Applies the early page table to the current hart
void apply_early_page_table();
