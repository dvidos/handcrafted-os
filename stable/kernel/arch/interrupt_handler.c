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
#include "../proc/process/process.h"
#include "../proc/procman/scheduler.h"


MODULE("ISR", LOG_LEVEL_DEBUG);


void handle_page_access_error(interrupt_frame_t *frame);

int erroneous_interrupts = 0;
#define ASSUMED_KERNEL_PAGE_DIR   0x00100000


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
    // static int page_fault_num = 0;
    // page_fault_num++;
    // if (page_fault_num > 3)
    //     panic("Too many page faults");

    uint32_t error_code = frame->err_code;
    uint32_t eip = frame->eip;
    process_t *curr = running_process();
    bool is_protection_error = (error_code & 0x01); // else non-present
    bool is_write_attempt = (error_code & 0x02); // else reading
    bool is_user_code = (error_code & 0x04); // else supervisor (<3) code
    bool is_kernel_code = (eip < 0x08000000); // where we load elf segments

    uint32_t fault_addr = 0;
    __asm__ __volatile__("mov %%cr2, %0" : "=r"(fault_addr));

    page_dir_t cr3 = 0;
    __asm__ __volatile__("mov %%cr3, %0" : "=r"(cr3));

    char actor[64];
    sprintfn(actor, sizeof(actor), is_kernel_code ? "Kernel" : (curr ? curr->name : "Somebody"));
    
    char failure_description[96];
    char *operation = is_write_attempt ? "writing" : "reading";
    char *fail_reason = is_protection_error ? "protected" : "missing";
    char *ring_name = is_user_code ? "user (ring3)" : "priviledged";
    if (fault_addr == 0)
        sprintfn(failure_description, sizeof(failure_description), "%s tried %s using a null pointer", actor, operation);
    else if (fault_addr <= 64)
        sprintfn(failure_description, sizeof(failure_description), "%s tried %s a struct member, using a null pointer (offset %d)", actor, operation, fault_addr);
    else
        sprintfn(failure_description, sizeof(failure_description), "%s tried %s at address 0x%x, in a %s page, using %s code", actor, operation, fault_addr, fail_reason, ring_name);
    
    char elf_filename[64];
    if (is_kernel_code) {
        sprintfn(elf_filename, sizeof(elf_filename), "%s", "./kernel/kernel.elf");
    } else if (curr != NULL) {
        char *name = curr->name;
        if (memcmp(name, "/bin/", 5) == 0) name += 5;
        sprintfn(elf_filename, sizeof(elf_filename), "./userapps/%s/%s", name, name);
    } else {
        strcpy(elf_filename, "???");
    }
    char addr2line_cmd[96];
    sprintfn(addr2line_cmd, sizeof(addr2line_cmd), "addr2line -f -e %s 0x%x", elf_filename, eip);

    char *cs_comment;
    uint16_t base_seg = frame->cs & ~0x0003; // filter out the RPL bits (Requestor Privilege Level)
    if      (base_seg == 0x08) cs_comment = "kernel code selector";
    else if (base_seg == 0x18) cs_comment = "user code selector";
    else                       cs_comment = "unknown code selector";

    char *cr3_comment;
    if (curr != NULL && cr3 == curr->memory.page_dir) { cr3_comment = "matches the PD of current process"; }
    else if (cr3 == ASSUMED_KERNEL_PAGE_DIR)          { cr3_comment = "matches PD of kernel"; }
    else                                              { cr3_comment = "unrecognizable"; }

    log_critical("Memory Fault: %s", failure_description);
    log_critical("------------------------------------------------------");
    log_critical("Current process: %s (pid %d)", curr ? curr->name : "(none)", curr ? curr->pid : 0);
    log_critical("EAX 0x%08x  EBX 0x%08x  ECX 0x%08x  EDX 0x%08x  ", frame->eax, frame->ebx, frame->ecx, frame->edx);
    log_critical("EBP 0x%08x  ESP 0x%08x  ESI 0x%08x  EDI 0x%08x  ", frame->ebp, frame->user_esp, frame->esi, frame->edi);
    log_critical("CR2      0x%08x - attempted operation memory address", fault_addr);
    log_critical("CR3      0x%08x - %s", cr3, cr3_comment);
    log_critical("CS             0x%02x - %s", frame->cs, cs_comment);
    log_critical("EIP      0x%08x - %s", eip, addr2line_cmd);
    log_critical("Err code 0x%08x - bit0=%d (0=miss/1=prot), bit1=%d (0=read/1=write), bit2=%d (0=super/1=user)", error_code, (error_code & 0x1)>>0, (error_code & 0x2)>>1, (error_code & 0x4)>>2);

    panic("Memory fault - stopping");
}
