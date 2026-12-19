MAKEFLAGS += --no-builtin-rules --no-builtin-variables

CC = clang

# TODO: eventually these will be variables
ARCH = riscv64
MARCH = rv64gc
MABI = lp64
MCMODEL = medany
TARGET_TRIPLE = $(ARCH)-unknown-elf

# Base configuration
CFLAGS = -std=c23 -Wall -Wextra -Og -g -Werror
# Emit per-object header dependency files (build/*.d), included below.
CFLAGS += -MMD -MP
# Target architecture
CFLAGS += -target $(TARGET_TRIPLE) -march=$(MARCH) -mabi=$(MABI) -mcmodel=$(MCMODEL)
CFLAGS += -ffreestanding -nostdlib -fno-stack-protector

# github:mpaland/printf -- implementation of printf for embedded environments (see flake.nix)
CFLAGS += -I$(MPALAND_PRINTF_DIR)

# github:dgibson/dtc -- libfdt (flattened device tree).
# kernel/include holds our freestanding string.h (see flake.nix).
CFLAGS += -Ikernel/include -I$(LIBFDT_DIR)

# We don't need float support for printf in the kernel
PRINTF_CFLAGS = -DPRINTF_DISABLE_SUPPORT_FLOAT -DPRINTF_DISABLE_SUPPORT_EXPONENTIAL

LDFLAGS = -fuse-ld=lld -fno-pie

BUILD_DIR=build
KERNEL_DIR=kernel

# Generate list of kernel source files and corresponding object files.
KERNEL_SRCS = $(wildcard $(KERNEL_DIR)/*.c) $(wildcard $(KERNEL_DIR)/*.S)
KERNEL_OBJS = $(addprefix $(BUILD_DIR)/,$(addsuffix .o,$(notdir $(KERNEL_SRCS))))

# Pseudo-library libentry (files in kernel/entry + printf) is the only code
# allowed to run before the kernel installs its first page table
# See kernel/entry/entry.S and kernel/main.S.
#
# Compile code that runs before installing the kernel's page table with
# -fPIC to ensure it doesn't rely on absolute addresses.
LIBENTRY_CFLAGS = -fPIC -fvisibility=hidden


LIBENTRY_SRCS = $(wildcard $(KERNEL_DIR)/entry/*.c) $(wildcard $(KERNEL_DIR)/entry/*.S)
LIBENTRY_OBJS = $(addprefix $(BUILD_DIR)/libentry-,$(addsuffix .o,$(notdir $(LIBENTRY_SRCS))))
LIBENTRY_OBJS += $(BUILD_DIR)/printf.o
KERNEL_OBJS += $(LIBENTRY_OBJS)

# Pull in the whole vendored libfdt (see CFLAGS above).
LIBFDT_SRCS = $(notdir $(wildcard $(LIBFDT_DIR)/*.c))
KERNEL_OBJS += $(addprefix $(BUILD_DIR)/libfdt-,$(addsuffix .o,$(basename $(LIBFDT_SRCS))))

$(info Kernel sources: $(KERNEL_SRCS))
$(info Building kernel objects: $(KERNEL_OBJS))

$(BUILD_DIR)/kernel.elf: check-entry-pic $(KERNEL_OBJS) kernel.ld compile_flags.txt
	$(CC) $(CFLAGS) $(LDFLAGS) $(KERNEL_OBJS) -T kernel.ld -o $@

$(BUILD_DIR)/%.c.o: $(KERNEL_DIR)/%.c Makefile | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.S.o: $(KERNEL_DIR)/%.S Makefile | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/printf.o: $(MPALAND_PRINTF_DIR)/printf.c Makefile | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(LIBENTRY_CFLAGS) $(PRINTF_CFLAGS) -c $< -o $@

$(BUILD_DIR)/libfdt-%.o: $(LIBFDT_DIR)/%.c Makefile | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/libentry-%.c.o: $(KERNEL_DIR)/entry/%.c Makefile | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(LIBENTRY_CFLAGS) -c $< -o $@

$(BUILD_DIR)/libentry-%.S.o: $(KERNEL_DIR)/entry/%.S Makefile | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Pull in compiler-generated header dependencies
-include $(KERNEL_OBJS:.o=.d)

$(BUILD_DIR):
	mkdir -p $@

# Regenerate clangd's flag list from CFLAGS whenever the Makefile changes.
compile_flags.txt: Makefile
	@for flag in $(CFLAGS); do echo "$$flag"; done | grep -v '^-M' > $@

clean:
	rm -rf $(BUILD_DIR)

run: $(BUILD_DIR)/kernel.elf
	qemu-system-riscv64 -machine virt -nographic -bios default -kernel $<

run_monitor: $(BUILD_DIR)/kernel.elf
	qemu-system-riscv64 -machine virt -monitor stdio -bios default -kernel $<

run_debugger: $(BUILD_DIR)/kernel.elf
	qemu-system-riscv64 -machine virt -monitor stdio -bios default -kernel $< -S -s

.PHONY: clean run run_monitor run_debugger

# --- libentry PIC relocation check --------------------------------------
# Check early entry code doesn't require runtime relocations
# (i.e. it doesn't rely on absolute addresses that aren't yet available)
# by linking it into a standalone shared image and demanding zero relocations
TEST_DIR = test

$(BUILD_DIR)/libentry_pic_stub.c.o: $(TEST_DIR)/libentry_pic_stub.c Makefile | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(LIBENTRY_CFLAGS) -c $< -o $@

$(BUILD_DIR)/libentry_pic_test.so: $(LIBENTRY_OBJS) $(BUILD_DIR)/libentry_pic_stub.c.o
	ld.lld -shared -nostdlib $^ -o $@

.PHONY: check-entry-pic
check-entry-pic: $(BUILD_DIR)/libentry_pic_test.so
	@relocs="$$(objdump -R $< | tail -n +3)"; \
	if [ -n "$$relocs" ]; then \
		echo "error: libentry (+printf) requires runtime relocation(s) -- unsafe to execute before the page table is installed:"; \
		echo "$$relocs"; \
		exit 1; \
	fi
	@echo "check-entry-pic: no relocations required, libentry is safe to run pre-page-table"

