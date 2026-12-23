#ifndef _SYSCALL_H
#define _SYSCALL_H

#include "../arch/stack_frames.h"

int isr_syscall(interrupt_frame_t *regs);


#endif
