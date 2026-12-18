#pragma once
#include <stdint.h>
#include <stdalign.h>
#include <memory.h>

#define PROC_STATE_NONE    0
#define PROC_STATE_READY   1
#define PROC_STATE_RUNNING 2

typedef size_t pid_t;

struct proc {
  pid_t pid;
  virt_addr_t sp;
  int state;

  struct page *stack;
};


struct proc *create_process(virt_addr_t pc);

// Abandon the current execution stack and become
// the given process. Should only be called once
// by each hart during startup.
[[noreturn]] void become_process(struct proc *proc);
