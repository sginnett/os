// Stand-ins for the symbols kernel/entry (libentry) references but does not
// define:
// __kernel_start/__kernel_end/__bss_start/__bss_end/__stack_top
// normally come from kernel.ld.
//
// _kernel_main is the entry point in kernel/main.S.

char __kernel_start[1];
char __kernel_end[1];
char __bss_start[1];
char __bss_end[1];
char __stack_top[1];

void _kernel_main(void) {
  while (1) {
  }
}
