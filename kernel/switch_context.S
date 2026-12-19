.section .text
.globl switch_context
switch_context:
  // Switches the current execution context to a new one
  // Arguments:
  //   a0: location to save the current stack pointer (old context)
  //   a1: location from which to load the new stack pointer (new context)
  // The assumption is that a1 is a pointer to a previous stack saved by
  // this function, so that we load the proper return address from the stack.

  // Push all callee-saved registers onto the stack
  addi sp, sp, -13 * 8
  sd ra, 0 * 8(sp)
  sd s0, 1 * 8(sp)
  sd s1, 2 * 8(sp)
  sd s2, 3 * 8(sp)
  sd s3, 4 * 8(sp)
  sd s4, 5 * 8(sp)
  sd s5, 6 * 8(sp)
  sd s6, 7 * 8(sp)
  sd s7, 8 * 8(sp)
  sd s8, 9 * 8(sp)
  sd s9, 10 * 8(sp)
  sd s10, 11 * 8(sp)
  sd s11, 12 * 8(sp)

  // Switch the stack pointer
  sd sp, 0(a0) // Save the current stack pointer to the old context
  mv tp, a1    // Move the new context pointer to fp (frame pointer)
  ld sp, 0(a1) // Load the new stack pointer from the new context

  // Load all callee-saved registers from the new stack
  ld ra, 0 * 8(sp)
  ld s0, 1 * 8(sp)
  ld s1, 2 * 8(sp)
  ld s2, 3 * 8(sp)
  ld s3, 4 * 8(sp)
  ld s4, 5 * 8(sp)
  ld s5, 6 * 8(sp)
  ld s6, 7 * 8(sp)
  ld s7, 8 * 8(sp)
  ld s8, 9 * 8(sp)
  ld s9, 10 * 8(sp)
  ld s10, 11 * 8(sp)
  ld s11, 12 * 8(sp)
  addi sp, sp, 13 * 8
  ret // return to loaded from previous context
