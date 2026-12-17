#pragma once

#include <stdint.h>
#include <stddef.h>

typedef uintptr_t phys_addr_t;
typedef uintptr_t virt_addr_t;

/// A contiguous region of physical memory.
struct phy_memory_region {
  phys_addr_t start_phys_addr;
  size_t size;
};

/// Discover the system's available memory by parsing the FDT
void discover_memory(const void *fdt);

// Dumps the FDT's memory reservation map and /memory node(s) to the console.
void dump_memory_info();
