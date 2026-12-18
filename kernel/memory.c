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

extern phys_addr_t kernel_phys_addr_start;
extern phys_addr_t kernel_phys_addr_end;

size_t memory_device_count = 0;
size_t memory_reservation_count = 0;
size_t free_memory_region_count = 0;

struct free_page {
  size_t count;
  struct free_page *next;
};

struct free_page *free_pages_head = nullptr;
size_t free_page_count = 0;

void insert_into_free_page_list(struct free_page *pages, struct free_page **list) {
  uintptr_t pages_start = (uintptr_t)pages;
  uintptr_t pages_end = pages_start + pages->count * PAGE_SIZE;
  if (*list == nullptr || pages_end < (uintptr_t)*list) {
    // new entry goes at start of list
    pages->next = *list;
    *list = pages;
    return;
  }

  uintptr_t list_start = (uintptr_t)*list;
  uintptr_t list_end = list_start + (*list)->count * PAGE_SIZE;

  if (pages_start > list_end) {
    // new entry goes after current list entry, recurse to next
    [[clang::musttail]] return insert_into_free_page_list(pages, &(*list)->next);
  } else if (pages_end == list_start) {
    // new entry ends exactly where current list entry starts, merge them
    pages->count += (*list)->count;
    pages->next = (*list)->next;
    *list = pages;
  } else if (pages_start == list_end) {
    // new entry starts exactly where current list entry ends, merge them,
    // and possibly also merge with the next entry in the current list if
    // the new entry perfectly fills the gap
    (*list)->count += pages->count;
    if ((*list)->next && list_start + (*list)->count * PAGE_SIZE == (uintptr_t)(*list)->next) {
      (*list)->count += (*list)->next->count;
      (*list)->next = (*list)->next->next;
    }
  } else {
    printf("ERROR: free page list is corrupted, cannot insert new free pages\n");
    printf("  pages: 0x%lx-0x%lx\n", (uintptr_t)pages, (uintptr_t)pages + pages->count * PAGE_SIZE);
    printf("  list: 0x%lx-0x%lx\n", (uintptr_t)(*list), (uintptr_t)(*list) + (*list)->count * PAGE_SIZE);
    PANIC("cannot insert new free pages\n");
  }
}

void free_pages(struct free_page *pages) {
  if (pages) {
    free_page_count += pages->count;
    insert_into_free_page_list(pages, &free_pages_head);
  }
}

struct page *alloc_pages(size_t count) {
  if (count == 0) {
    return nullptr;
  }

  struct free_page *prev = nullptr;
  struct free_page *current = free_pages_head;

  while (current) {
    if (current->count >= count) {
      struct page *result = (struct page *)current;
      current->count -= count;

      if (current->count == 0) {
        if (prev) {
          prev->next = current->next;
        } else {
          free_pages_head = current->next;
        }
      } else {
        result = (struct page *)((uintptr_t)current + current->count * PAGE_SIZE);
      }

      memset(result, 0, count * PAGE_SIZE);
      free_page_count -= count;
      return result;
    }

    prev = current;
    current = current->next;
  }

  PANIC("out of physical memory, cannot allocate %zu pages\n", count);
}

struct page *alloc_page() {
  return alloc_pages(1);
}


void free_page(struct page *page) {
  if (page) {
    struct free_page *free_page = (struct free_page *)page;
    free_page->count = 1;
    free_page->next = nullptr;
    free_pages(free_page);
  }
}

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
  printf("Initial Free Physical Memory regions:\n");
  for (size_t i = 0; i < free_memory_region_count; i++) {
    struct phy_memory_region *region = &free_memory_regions[i];
    printf("  [%zu] 0x%lx - 0x%lx (size: %zu)\n", i, region->start_phys_addr, region->start_phys_addr + region->size, region->size);
  }
  printf("Current free pages %zu\n", free_page_count);
  struct free_page *pages = free_pages_head;
  while (pages) {
    printf("  Free page block 0x%lx-0x%lx with %zu pages\n", (uintptr_t)pages, (uintptr_t)pages + pages->count * PAGE_SIZE, pages->count);
    pages = pages->next;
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

  uintptr_t kernel_start = kernel_phys_addr_start;
  uintptr_t kernel_end = kernel_phys_addr_end;
  size_t kernel_size = kernel_end - kernel_start;
  printf("Kernel occupies physical memory range 0x%lx - 0x%lx size: %zu \n", kernel_start, kernel_end, kernel_size);
  add_memory_reservation(kernel_start, kernel_size);

  uintptr_t device_tree_start = virt_addr_to_phys_addr((virt_addr_t)fdt);
  size_t device_tree_size = fdt_totalsize(fdt);
  printf("Device tree occupies physical memory range 0x%lx - 0x%lx size: %zu \n", device_tree_start, device_tree_start + device_tree_size, device_tree_size);

  add_memory_reservation(device_tree_start, device_tree_size);

  sort_memory_regions(memory_devices, memory_device_count);
  sort_memory_regions(memory_reservations, memory_reservation_count);
  validate_memory_regions(memory_devices, memory_device_count);
  validate_memory_regions(memory_devices, memory_device_count);
  compute_free_memory_regions();

  if (free_memory_region_count == 0) {
    PANIC("No free memory regions discovered, cannot continue\n");
  }

  for (size_t i = 0; i < free_memory_region_count; i++) {
    struct phy_memory_region *region = &free_memory_regions[i];

    phys_addr_t region_start = region->start_phys_addr;
    phys_addr_t region_end = region->start_phys_addr + region->size;

    // Shrink the free memory region to be page-aligned, since we can only allocate whole pages.
    region_start = align_up(region_start, PAGE_SIZE);
    region_end = align_down(region_end, PAGE_SIZE);

    if (region_start >= region_end) {
      printf("Free memory region %zu is too small after page alignment, skipping\n", i);
      continue;
    }

    size_t page_count = (region_end - region_start) / PAGE_SIZE;
    struct free_page *pages = (struct free_page *)phys_addr_to_virt_addr(region_start);
    pages->next = nullptr;
    pages->count = page_count;
    free_pages(pages);
  }
}
