#include <libfdt.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <printf.h>

#include "memory.h"

// Decodes a big-endian multi-cell value (e.g. a reg entry's address or size).
static uint64_t read_cells_value(const fdt32_t *cells, int ncells) {
  uint64_t value = 0;
  for (int i = 0; i < ncells; i++) {
    value = (value << 32) | fdt32_to_cpu(cells[i]);
  }
  return value;
}

// Prints each entry of a node's reg property, decoded with the given cell
// sizes.
static void dump_reg_entries(const void *fdt, int node, int address_cells, int size_cells,
                              const char *label, const char *suffix) {
  int len;
  const fdt32_t *reg = fdt_getprop(fdt, node, "reg", &len);
  if (!reg) {
    return;
  }

  int entry_cells = address_cells + size_cells;
  int nentries = len / (entry_cells * (int)sizeof(fdt32_t));
  for (int i = 0; i < nentries; i++) {
    const fdt32_t *entry = reg + i * entry_cells;
    uint64_t base = read_cells_value(entry, address_cells);
    uint64_t size = read_cells_value(entry + address_cells, size_cells);
    printf("%s %s: base=0x%llx size=0x%llx%s\n", label, fdt_get_name(fdt, node, NULL),
           (unsigned long long)base, (unsigned long long)size, suffix);
  }
}

// Modern firmware describes its own reservations via
// a /reserved-memory container node rather than the legacy mem_rsvmap - see
// the devicetree.org "reserved-memory" binding.
static void dump_reserved_memory(const void *fdt) {
  int parent = fdt_path_offset(fdt, "/reserved-memory");
  if (parent < 0) {
    return;
  }

  int address_cells = fdt_address_cells(fdt, parent);
  int size_cells = fdt_size_cells(fdt, parent);
  if (address_cells < 0 || size_cells < 0) {
    printf("invalid #address-cells/#size-cells on /reserved-memory\n");
    return;
  }

  int node;
  fdt_for_each_subnode(node, fdt, parent) {
    bool no_map = fdt_getprop(fdt, node, "no-map", NULL) != NULL;
    dump_reg_entries(fdt, node, address_cells, size_cells, "reserved-memory node",
                      no_map ? " (no-map)" : "");
  }
}

void dump_memory_info(const void *fdt) {
  int nrsv = fdt_num_mem_rsv(fdt);
  printf("FDT memory reservations: %d\n", nrsv);
  for (int i = 0; i < nrsv; i++) {
    uint64_t addr, size;
    if (fdt_get_mem_rsv(fdt, i, &addr, &size) == 0) {
      printf("  [%d] addr=0x%llx size=0x%llx\n", i, (unsigned long long)addr,
             (unsigned long long)size);
    }
  }

  int address_cells = fdt_address_cells(fdt, 0);
  int size_cells = fdt_size_cells(fdt, 0);
  if (address_cells < 0 || size_cells < 0) {
    printf("invalid #address-cells/#size-cells on root node\n");
    return;
  }

  int node = -1;
  while ((node = fdt_node_offset_by_prop_value(fdt, node, "device_type", "memory",
                                                sizeof("memory"))) >= 0) {
    dump_reg_entries(fdt, node, address_cells, size_cells, "memory node", "");
  }

  dump_reserved_memory(fdt);
}
