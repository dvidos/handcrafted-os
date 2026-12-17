#include "../include/ctypes.h"
#include "idt.h"
#include "../drivers/timer.h"
#include "../drivers/kbd_drv.h"
#include "../drivers/clock.h"
#include "../drivers/serial.h"
#include "pic.h"
#include "../logger/logger.h"
#include "../utils/panic.h"
#include "../include/bits.h"
#include "../proc/multitask.h"
#include "../proc/procman/scheduler.h"


MODULE("ISR", LOG_LEVEL_DEBUG);


void handle_page_access_error(interrupt_frame_t *frame);

int erroneous_interrupts = 0;

void interrupt_handler_c(interrupt_frame_t *frame) {

    // don't forget we have mapped IRQs 0+ to 0x20+
    // to avoid the first 0x1F interrupts that are CPU faults in protected mode
    switch (frame->int_no) {
        case 0x20:
            timer_interrupt_handler(frame);
            multitasking_timer_ticked();
            break;
        case 0x21:
            keyboard_interrupt_handler(frame);
            break;
        case 0x23: // com2
            serial_interrupt_handler(1);
            break;
        case 0x24: // com1
            serial_interrupt_handler(0);
            break;
        case 0x28:
            real_time_clock_interrupt_interrupt_handler(frame);
            break;
        case 0x0E:
            // Page Fault: https://wiki.osdev.org/Exceptions#Page_Fault
            handle_page_access_error(frame);
            break;
        case 0x0D:
            // General Protection Fault, see https://wiki.osdev.org/Exceptions#General_Protection_Fault
            char *tables[] = { "GDT", "IDT", "LDT", "IDT" };
            bool external = frame->err_code & 0x1;
            int table = BIT_RANGE(frame->err_code, 2, 1);
            int entry = BIT_RANGE(frame->err_code, 15, 3);
            log_error("Received General Protection Fault (int 0x%x), error_code=0x%x, is_external=%d, table=%s, index=%d", 
                frame->int_no, 
                frame->err_code,
                external,
                table < 4 ? tables[table] : "?",
                entry
            );
            log_error("Trap frame follows:");
            log_error_fmt(interrupt_frame_log_formatter, "  ", frame);
            // based on EIP (e.g. it was at 0x115A34, therefore kernel text segment)
            // to find out which function had the offending instruction, i did
            // $ `nm -n src/kernel/kernel.bin`
            // to dissassemble the code and find the exact offset, i did
            // $ `objdump -D src/kernel/core/idt_low.o`
            // by calculating offsets
            if (++erroneous_interrupts >= 3)
                panic("Too many erroneous interrupts");
            break;
        case 0x6:
            log_error("Received interrupt %d: Invalid Opcode Exception: The CPU tried to execute an instruction that is not valid", frame->int_no);
            log_error("Trap frame follows:");
            log_error_fmt(interrupt_frame_log_formatter, "  ", frame);
            // we could deduce from where this happens, kernel or process
            // then one could dissassemble the executable and look around the faulting address
            // i686-elf-objdump -d init | less
            if (++erroneous_interrupts >= 3)
                panic("Too many erroneous interrupts");
            break;
        case 0x80:
            extern void isr_syscall(interrupt_frame_t *frame);
            isr_syscall(frame);
            break;
        default:
            log_error("Received interrupt %d (0x%x), error %d", frame->int_no, frame->int_no, frame->err_code);
            log_error("Trap frame follows:");
            log_error_fmt(interrupt_frame_log_formatter, "  ", frame);
            if (++erroneous_interrupts >= 3)
                panic("Too many erroneous interrupts");
    }

    // we need to send end-of-interrupt acknowledgement 
    // to the PIC, to enable subsequent interrupts
    pic_send_eoi(frame->int_no);
}

void handle_page_access_error(interrupt_frame_t *frame) {
    static int page_fault_num = 0;

    page_fault_num++;
    if (page_fault_num >= 3)
        panic("Too many page faults");

    uint32_t error_code = frame->err_code;
    uint32_t eip = frame->eip;

    uint32_t addr = 0;
    __asm__ __volatile__("mov %%cr2, %0" : "=r"(addr));

    page_dir_t cr3 = 0;
    __asm__ __volatile__("mov %%cr3, %0" : "=r"(cr3));

    const char *mem_area = "";

    // TODO: make message of type: "Kernel tried reading null pointer, at EIP = XXXX"
    // or "Process /bin/asdf tried writing to null pointer, at EIP = XXXX"

    log_warn("Page Fault (#%d):", page_fault_num);
    log_warn("  EAX 0x%08x  EBX 0x%08x  ECX 0x%08x  EDX 0x%08x  ", frame->eax, frame->ebp, frame->ecx, frame->edx);
    log_warn("  EBP 0x%08x  ESP 0x%08x  ESI 0x%08x  EDI 0x%08x  ", frame->ebp, frame->user_esp, frame->esi, frame->edi);
    log_warn("   CS 0x%08x (0x%x is kernel, 0x%x is user)", frame->cs, 0x08, 0x18);
    log_warn("  EIP 0x%08x (addr2line -f -e ./kernel/kernel.elf 0x%x)", eip, eip);
    log_warn("  CR3 0x%08x", cr3);
    log_warn("  CR2 0x%08x address space: %s", addr, mem_area);
    log_warn("  err 0x%08x", error_code);
    log_warn("      - P: %s", IS_BIT(error_code, 0) ? "page protection" : "page missing");
    log_warn("      - W: %s", IS_BIT(error_code, 1) ? "write attempt" : "read attempt");
    log_warn("      - U: %s", IS_BIT(error_code, 1) ? "ring 3 (user)" : "ring 0-2 (supervisor)");
}
