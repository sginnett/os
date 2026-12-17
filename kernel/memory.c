#include <libfdt.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <printf.h>
#include <panic.h>

#include "memory.h"

#define MAX_MEMORY_DEVICES 32
#define MAX_MEMORY_RESERVATIONS 32
#define MAX_FREE_MEMORY_REGIONS (MAX_MEMORY_DEVICES + MAX_MEMORY_RESERVATIONS)

struct phy_memory_region memory_devices[MAX_MEMORY_DEVICES];
struct phy_memory_region memory_reservations[MAX_MEMORY_RESERVATIONS];
struct phy_memory_region free_memory_regions[MAX_FREE_MEMORY_REGIONS];

extern char __kernel_start[];
extern char __kernel_end[];

size_t memory_device_count = 0;
size_t memory_reservation_count = 0;
size_t free_memory_region_count = 0;

// Decodes a big-endian multi-cell value (e.g. a reg entry's address or size).
static uint64_t read_cells_value(const fdt32_t *cells, int ncells) {
  uint64_t value = 0;
  for (int i = 0; i < ncells; i++) {
    value = (value << 32) | fdt32_to_cpu(cells[i]);
  }
  return value;
}

void dump_memory_info() {
  printf("Physical Memory regions:\n");
  for (size_t i = 0; i < memory_device_count; i++) {
    struct phy_memory_region *region = &memory_devices[i];
    printf("  [%zu] 0x%lx - 0x%lx (size: %zu)\n", i, region->start_phys_addr, region->start_phys_addr + region->size, region->size);
  }
  printf("Physical Memory reservations:\n");
  for (size_t i = 0; i < memory_reservation_count; i++) {
    struct phy_memory_region *region = &memory_reservations[i];
    printf("  [%zu] 0x%lx - 0x%lx (size: %zu)\n", i, region->start_phys_addr, region->start_phys_addr + region->size, region->size);
  }
  printf("Free Physical Memory regions:\n");
  for (size_t i = 0; i < free_memory_region_count; i++) {
    struct phy_memory_region *region = &free_memory_regions[i];
    printf("  [%zu] 0x%lx - 0x%lx (size: %zu)\n", i, region->start_phys_addr, region->start_phys_addr + region->size, region->size);
  }
}

static void add_memory_device(phys_addr_t base, size_t size) {
  if (memory_device_count >= MAX_MEMORY_DEVICES) {
    PANIC("too many memory devices, max is %d\n", MAX_MEMORY_DEVICES);
  }
  struct phy_memory_region *device = &memory_devices[memory_device_count++];
  device->start_phys_addr = base;
  device->size = size;
}

static void add_memory_reservation(phys_addr_t base, size_t size) {
  if (memory_reservation_count >= MAX_MEMORY_RESERVATIONS) {
    PANIC("too many memory reservations, max is %d\n", MAX_MEMORY_RESERVATIONS);
  }
  struct phy_memory_region *reservation = &memory_reservations[memory_reservation_count++];
  reservation->start_phys_addr = base;
  reservation->size = size;
}

static void add_free_region(phys_addr_t base, size_t size) {
  if (free_memory_region_count >= MAX_FREE_MEMORY_REGIONS) {
    PANIC("too many free memory regions, max is %d\n", MAX_FREE_MEMORY_REGIONS);
  }
  struct phy_memory_region *free_region = &free_memory_regions[free_memory_region_count++];
  free_region->start_phys_addr = base;
  free_region->size = size;
}

static void fdt_for_each_reg(const void *fdt, int node, int address_cells, int size_cells, void (*entry_callback)(phys_addr_t base, phys_addr_t size)) {
  int len;
  const fdt32_t *reg = fdt_getprop(fdt, node, "reg", &len);
  if (!reg) {
    PANIC("node %s has no reg property\n", fdt_get_name(fdt, node, NULL));
  }
  int entry_cells = address_cells + size_cells;
  int nentries = len / (entry_cells * (int)sizeof(fdt32_t));
  for (int i = 0; i < nentries; i++) {
    const fdt32_t *entry = reg + i * entry_cells;
    uint64_t base = read_cells_value(entry, address_cells);
    uint64_t size = read_cells_value(entry + address_cells, size_cells);
    entry_callback(base, size);
  }
}

static void sort_memory_regions(struct phy_memory_region *regions, size_t count) {
  for (size_t i = 0; i < count; i++) {
    for (size_t j = i + 1; j < count; j++) {
      if (regions[j].start_phys_addr < regions[i].start_phys_addr) {
        struct phy_memory_region tmp = regions[i];
        regions[i] = regions[j];
        regions[j] = tmp;
      }
    }
  }
}

static void validate_memory_regions(struct phy_memory_region *regions, size_t count) {
  for (size_t i = 0; i < count; i++) {
    if (regions[i].size == 0) {
      PANIC("memory region %zu has zero size\n", i);
    }
    if (i > 0 && regions[i].start_phys_addr < regions[i - 1].start_phys_addr + regions[i - 1].size) {
      PANIC("memory region %zu overlaps with previous region\n", i);
    }
  }
}

static void compute_free_memory_regions(void) {
  // Note: assumes that memory_devices and memory_reservations are sorted and validated.
  if (memory_device_count == 0) {
    printf("ERROR: No memory devices discovered, cannot compute free memory regions\n");
    return;
  }

  for (size_t mem_device_index = 0; mem_device_index < memory_device_count; mem_device_index++) {
    struct phy_memory_region *device = &memory_devices[mem_device_index];
    phys_addr_t device_start = device->start_phys_addr;
    phys_addr_t device_end = device_start + device->size;

    phys_addr_t free_start = device_start;

    for (size_t res_index = 0; res_index < memory_reservation_count; res_index++) {
      struct phy_memory_region *reservation = &memory_reservations[res_index];
      phys_addr_t res_start = reservation->start_phys_addr;
      phys_addr_t res_end = res_start + reservation->size;

      if (res_end <= free_start || res_start >= device_end) {
        continue;
      }

      if (res_start > free_start) {
        size_t free_size = res_start - free_start;
        add_free_region(free_start, free_size);
      }

      free_start = res_end > free_start ? res_end : free_start;
    }

    if (free_start < device_end) {
      size_t free_size = device_end - free_start;
      add_free_region(free_start, free_size);
    }
  }
}

void discover_memory(const void *fdt) {
  printf("Discovering memory from FDT...\n");
  int error = fdt_check_header(fdt);
  if (error) {
    PANIC("FDT header is invalid cannot discover memory\n");
  }

  int address_cells = fdt_address_cells(fdt, 0);
  int size_cells = fdt_size_cells(fdt, 0);
  if (address_cells < 0 || size_cells < 0) {
    PANIC("invalid #address-cells/#size-cells on root node\n");
  }

  // Find and record all memory nodes in the FDT
  int memory_node = -1;
  while ((memory_node = fdt_node_offset_by_prop_value(fdt, memory_node, "device_type", "memory", sizeof("memory"))) >= 0) {
    fdt_for_each_reg(fdt, memory_node, address_cells, size_cells, add_memory_device);
  }

  // Check for memory reservations in the legacy mem_rsvmap
  int nrsv = fdt_num_mem_rsv(fdt);
  for (int i = 0; i < nrsv; i++) {
    uint64_t addr, size;
    if (fdt_get_mem_rsv(fdt, i, &addr, &size) == 0) {
      add_memory_reservation(addr, size);
    } else {
      PANIC("  [%d] failed to read memory reservation\n", i);
    }
  }

  // Check for memory reservations in the modern /reserved-memory node
  int reserved_memory = fdt_path_offset(fdt, "/reserved-memory");
  if (reserved_memory > 0) {
    int address_cells = fdt_address_cells(fdt, reserved_memory);
    int size_cells = fdt_size_cells(fdt, reserved_memory);
    if (address_cells < 0 || size_cells < 0) {
      PANIC("invalid #address-cells/#size-cells on /reserved-memory\n");
    }

    int node;
    fdt_for_each_subnode(node, fdt, reserved_memory) {
      fdt_for_each_reg(fdt, node, address_cells, size_cells, add_memory_reservation);
    }
  }

  printf("Discovered %zu memory devices and %zu memory reservations\n",
      memory_device_count, memory_reservation_count);

  uintptr_t kernel_start = (uintptr_t)__kernel_start;
  uintptr_t kernel_end = (uintptr_t)__kernel_end;
  size_t kernel_size = kernel_end - kernel_start;
  printf("Kernel occupies physical memory range 0x%lx - 0x%lx size: %zu \n", kernel_start, kernel_end, kernel_size);
  add_memory_reservation(kernel_start, kernel_size);

  uintptr_t device_tree_start = (uintptr_t)fdt;
  size_t device_tree_size = fdt_totalsize(fdt);
  printf("Device tree occupies physical memory range 0x%lx - 0x%lx size: %zu \n", device_tree_start, device_tree_start + device_tree_size, device_tree_size);

  add_memory_reservation(device_tree_start, device_tree_size);

  sort_memory_regions(memory_devices, memory_device_count);
  sort_memory_regions(memory_reservations, memory_reservation_count);
  validate_memory_regions(memory_devices, memory_device_count);
  validate_memory_regions(memory_devices, memory_device_count);
  compute_free_memory_regions();
}
