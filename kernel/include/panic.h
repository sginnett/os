#pragma once

#include <printf.h>

[[noreturn]] void panic_exit();

#define PANIC(fmt_str, ...) \
  do { \
    printf("PANIC: %s:%d: " fmt_str "\n", __FILE__, __LINE__, ##__VA_ARGS__); \
    panic_exit(); \
    while (true) { __asm__ volatile("wfi"); } \
  } while (0)
