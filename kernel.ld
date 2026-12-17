ENTRY(_start)

SECTIONS {
  /* QEMU -machine virt OpenSBI entrypoint */
  . = 0x80200000;
  __kernel_start = .;

  .text : {
    KEEP(*(.text.start))
    *(.text .text.*)
  }

  .rodata : {
    *(.rodata .rodata.*)
  }

  .data : {
    *(.data .data.*)
  }

  .bss : ALIGN(8) {
    __bss_start = .;
    *(.bss .bss.*)
    . = ALIGN(8);
    __bss_end = .;
  }

  /* RISCV requires stack to be aligned to 16 bytes */
  . = ALIGN(16);
  __stack_bottom = .;
  __stack_top = . + 16K;
  __kernel_end = .;
}
