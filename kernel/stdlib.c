#include <stdlib.h>

unsigned long strtoul(const char *nptr, char **endptr, int base) {
  const char *s = nptr;
  while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\v' || *s == '\f' || *s == '\r') {
    s++;
  }

  int neg = 0;
  if (*s == '+' || *s == '-') {
    neg = (*s == '-');
    s++;
  }

  if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
    s += 2;
    base = 16;
  } else if (base == 0) {
    base = (s[0] == '0') ? 8 : 10;
  }

  unsigned long value = 0;
  for (;; s++) {
    int digit;
    if (*s >= '0' && *s <= '9') {
      digit = *s - '0';
    } else if (*s >= 'a' && *s <= 'z') {
      digit = *s - 'a' + 10;
    } else if (*s >= 'A' && *s <= 'Z') {
      digit = *s - 'A' + 10;
    } else {
      break;
    }
    if (digit >= base) {
      break;
    }
    value = value * (unsigned long)base + (unsigned long)digit;
  }

  if (endptr) {
    *endptr = (char *)s;
  }

  return neg ? -value : value;
}
