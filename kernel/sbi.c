// Minimal wrappers around SBI (Supervisor Binary Interface)
// functions provided by the firmware.

#define SBI_EXT_CONSOLE_PUTCHAR 0x01

static long sbi_console_putchar(int ch) {
  register long a0 __asm__("a0") = ch;
  register long a7 __asm__("a7") = SBI_EXT_CONSOLE_PUTCHAR;
  __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory");
  return a0;
}

// Output hook required by mpaland/printf.
void _putchar(char c) { sbi_console_putchar((unsigned char)c); }
