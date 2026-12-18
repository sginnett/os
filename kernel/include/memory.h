#pragma once

#include <stdint.h>
#include <stddef.h>

typedef uintptr_t phys_addr_t;
typedef uintptr_t virt_addr_t;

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

// frees a single page of physical memory,
// returning it to the free page pool.
void free_page(struct page *page);
