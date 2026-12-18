#include <memory.h>
#include <proc.h>
#include <printf.h>
#include <panic.h>

// TODO: for now statically allocate the process table.
#define PROC_MAX 64
#define PROC_STACK_PAGES 4

struct proc proc_table[PROC_MAX];
size_t next_proc_id = 0;

void switch_context(uintptr_t *old_sp, uintptr_t *new_sp);

struct proc *create_process(virt_addr_t pc) {
  if (next_proc_id == PROC_MAX) {
    return nullptr;
  }

  pid_t pid = next_proc_id++;
  struct proc *proc = &proc_table[pid];
  proc->pid = pid;
  printf("Creating process %zu at pc 0x%lx\n", pid, pc);

  // TODO: setup stack protection
  proc->stack = alloc_pages(PROC_STACK_PAGES);
  printf("  process stack: 0x%lx-0x%lx\n", (uintptr_t)proc->stack, (uintptr_t)proc->stack + PROC_STACK_PAGES * PAGE_SIZE);

  // Setup the initial stack frame
  uintptr_t *sp = (uintptr_t *)(proc->stack + PROC_STACK_PAGES);
  sp -= 13;
  *sp = pc;

  proc->sp = (uintptr_t)sp;

  proc->state = PROC_STATE_READY;

  printf("Created process %zu\n", pid);
  return proc;
}

[[noreturn]] void become_process(struct proc *proc) {
  uintptr_t dummy_sp;
  switch_context(&dummy_sp, (uintptr_t *)&proc->sp);
  PANIC("Returned from become_process");
}
