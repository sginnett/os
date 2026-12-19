#include <memory.h>
#include <proc.h>
#include <printf.h>
#include <panic.h>

// TODO: for now statically allocate the process table.
#define PROC_MAX 64
#define PROC_STACK_PAGES 4

struct proc proc_table[PROC_MAX];
size_t next_proc_id = 0;

void switch_context(struct proc* old_proc, struct proc *new_proc);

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
  struct proc dummy_proc;
  proc->state = PROC_STATE_RUNNING;
  switch_context(&dummy_proc, proc);
  PANIC("Returned from become_process");
}

void yield(void) {
  pid_t current_pid = pid();

  struct proc *next = nullptr;

  for (size_t i = 1; i < PROC_MAX; i++) {
    pid_t next_pid = (current_pid + i) % PROC_MAX;
    struct proc *candidate = &proc_table[next_pid];
    if (candidate->state == PROC_STATE_READY) {
      next = candidate;
      break;
    }
  }

  if (!next) {
    // No other process is ready to run
    return;
  }

  if (next->pid == current_pid) {
    // probably fine but shouldn't happen
    PANIC("Yielding to self");
  }

  struct proc *current = current_proc();
  current->state = PROC_STATE_READY;
  next->state = PROC_STATE_RUNNING;
  // Switch to the next process
  switch_context(current_proc(), next);

  // The next time this process is scheduled, it will resume here.
  // return to the caller of yield()
  return;
}
