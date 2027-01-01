#ifndef _TRAP_FRAME_H
#define _TRAP_FRAME_H

#include "../include/ctypes.h"
#include "../logger/logger.h"

/*
   The Stack Layout (Low to High Address)

   For new process
   - c_frame_t: (Lowest Address) edi, esi, ebx, ebp, and the eip pointing to fork_ret.
   - Return Address: The address of your assembly exit logic (the "stub").
   - interrupt_frame_t: (Highest Address) The registers, cs, eip, eflags, esp, and ss for Ring 3.

   For blocked processes (especially through kernel)
   - c_frame_t: (Lowest Address) edi, esi, ebx, ebp, and the eip pointing to fork_ret.
   - Various C frames e.g. sys_call(), and vfs_read(), and dev_tty_read()
   - interrupt_frame_t: (Highest Address) The registers, cs, eip, eflags, esp, and ss for Ring 3.

   This sandwich allows for blocking & restoring mid C function in kernel (e.g. block on read)
*/



typedef struct interrupt_frame {

   // pushed by our isr stub, before calling C func
   u32 gs;
   u32 fs;
   u32 es;
   u32 ds;

   u32 edi;
   u32 esi;
   u32 ebp;
   u32 esp_dummy; // this is because of pusha, ignore
   u32 ebx;
   u32 edx;
   u32 ecx;
   u32 eax; // Pushed by pushad.
   
   // pushed by our assembly macros
   u32 int_no;
   u32 err_code;  // Interrupt number and error code (if applicable)
   
   // pushed by CPU before jumping to interrupt entry.
   // eip, cs, flags pushed always. esp+ss crossing ring3 -> ring0
   u32 eip;
   u32 cs;
   u32 eflags;
   u32 user_esp; // points inside user_stack, not a trapframe, when interrupt occured. only meaningful in user processes
   u32 ss;

} __attribute__((packed)) interrupt_frame_t;



typedef struct c_frame {
   // pushed/popped by our c_switcher
   u32 edi;
   u32 esi;
   u32 ebx;
   u32 ebp;

   // pushed before calling switch, popped by 'ret'
   u32 eip;
} __attribute__((packed)) c_frame_t; 




void interrupt_frame_log_formatter(log_write_stream_t *stream, va_list args);
void c_frame_log_formatter(log_write_stream_t *stream, va_list args);




#endif
