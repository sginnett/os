#pragma once
#include <stdint.h>
#include <stdalign.h>
#include <memory.h>

#define PROC_STATE_NONE    0
#define PROC_STATE_READY   1
#define PROC_STATE_RUNNING 2

typedef size_t pid_t;

struct proc {
  virt_addr_t sp;
  pid_t pid;
  int state;

  struct page *stack;
};

// Create a new process with the given initial
// program counter.
struct proc *create_process(virt_addr_t pc);

// Abandon the current execution stack and become
// the given process. Should only be called once
// by each hart during startup.
[[noreturn]] void become_process(struct proc *proc);

// Give control to the next process in the scheduler queue.
void yield(void);

static inline struct proc *current_proc() {
  struct proc *current;
  __asm__ volatile("mv %0, tp" : "=r"(current));
  return current;
}

static inline pid_t pid() {
  return current_proc()->pid;
}
