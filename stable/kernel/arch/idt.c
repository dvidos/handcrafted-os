#include "../klib/string.h"
#include "../logger/logger.h"
#include "idt.h"
#include "stack_frames.h"


// for documentation, see https://wiki.osdev.org/IDT


MODULE("IDT", LOG_LEVEL_WARN);


#define GATE_TYPE_TASK              0x5  // offset value should be zero in this case
#define GATE_TYPE_16BIT_INTERRUPT   0x6
#define GATE_TYPE_16BIT_TRAP        0x7
#define GATE_TYPE_32BIT_INTERRUPT   0xE
#define GATE_TYPE_32BIT_TRAP        0xF

// +----------+----------+----------------------------+----------+----------+----------+----------+----------+
// | byte 7   |  byte 6  |           byte 5           | byte 4   | byte 3   | byte 2   | byte 1   | byte 0   |
// +----------+----------+----+-------+----+----------+----------+----------+----------+----------+----------+
// | 63 .. 56 | 55 .. 48 | 47 | 46 45 | 44 | 43 .. 40 | 39 .. 32 | 31 .. 24 | 23 .. 16 | 15 .. 8  | 7 .. 0   |
// | offset   | offset   | P  | DPL   | 0  | type     | reserved | selector | selector | offset   | offset   |
// | 4th byte | 3rd byte |    |       |    |          |          | 2nd byte | low byte | 2nd byte | low byte |
// +----------+----------+----+-------+----+----------+----------+----------+----------+----------+----------+
// also https://wiki.osdev.org/IDT
struct idt_gate_descriptor32 {
    u16 offset_lo;
    u16 segment_selector;
    u8  reserved;
    u8  gate_type: 4;
    u8  zero: 1;
    u8  privilege_level: 2;
    u8  present: 1;
    u16 offset_hi;
} __attribute__((packed));

struct idt_gate_descriptor64 {
    u16 offset_lo;
    u16 segment_selector;
    u8  ist;
    u8  gate_type: 4;
    u8  zero: 1;
    u8  privilege_level: 2;
    u8  present: 1;
    u16 offset_mid;
    u32 offset_hi;
    u32 reserved;
} __attribute__((packed));

struct idt_descriptor32 {
    u16 size;
    u32 offset;
} __attribute__((packed));

struct idt_descriptor64 {
    u16 size;
    u64 offset;
} __attribute__((packed));

struct idt_descriptor32 idt_descriptor;
struct idt_gate_descriptor32 gates[256];

// these defined in assembly
// defined my macros, they call the isr_common_body(), again in assembly
// it collects registers and calls interrupt_handler_c(), which is in C
extern void isr0();
extern void isr1();
extern void isr2();
extern void isr3();
extern void isr4();
extern void isr5();
extern void isr6();
extern void isr7();
extern void isr8();
extern void isr9();
extern void isr10();
extern void isr11();
extern void isr12();
extern void isr13();
extern void isr14();
extern void isr15();
extern void isr16();
extern void isr17();
extern void isr18();
extern void isr19();
extern void isr20();
extern void isr21();
extern void isr22();
extern void isr23();
extern void isr24();
extern void isr25();
extern void isr26();
extern void isr27();
extern void isr28();
extern void isr29();
extern void isr30();
extern void isr31();

extern void irq32();
extern void irq33();
extern void irq34();
extern void irq35();
extern void irq36();
extern void irq37();
extern void irq38();
extern void irq39();
extern void irq40();
extern void irq41();
extern void irq42();
extern void irq43();
extern void irq44();
extern void irq45();
extern void irq46();
extern void irq47();
extern void irq128();
//extern void isr0x80();

// defined in assembly
extern void load_idt_descriptor(u32);


void set_gate(u8 entry, u32 offset, u16 selector, u8 gate_type, u8 priv_level) {
    gates[entry].offset_lo = (offset & 0xFFFF);
    gates[entry].segment_selector = selector;
    gates[entry].reserved = 0;
    gates[entry].gate_type = gate_type;
    gates[entry].zero = 0;
    gates[entry].privilege_level = priv_level;
    gates[entry].present = 1;
    gates[entry].offset_hi = ((offset >> 16) & 0xFFFF);
}


// prepares and loads the Interrupt Descriptor Table
void init_idt(u16 code_segment_selector) {

    memset((char *)gates, 0, sizeof(gates));

    set_gate( 0, (u32)isr0,  code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate( 1, (u32)isr1,  code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate( 2, (u32)isr2,  code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate( 3, (u32)isr3,  code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate( 4, (u32)isr4,  code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate( 5, (u32)isr5,  code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate( 6, (u32)isr6,  code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate( 7, (u32)isr7,  code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate( 8, (u32)isr8,  code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate( 9, (u32)isr9,  code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(10, (u32)isr10, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(11, (u32)isr11, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(12, (u32)isr12, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(13, (u32)isr13, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(14, (u32)isr14, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(15, (u32)isr15, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(16, (u32)isr16, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(17, (u32)isr17, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(18, (u32)isr18, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(19, (u32)isr19, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(20, (u32)isr20, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(21, (u32)isr21, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(22, (u32)isr22, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(23, (u32)isr23, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(24, (u32)isr24, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(25, (u32)isr25, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(26, (u32)isr26, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(27, (u32)isr27, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(28, (u32)isr28, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(29, (u32)isr29, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(30, (u32)isr30, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(31, (u32)isr31, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);

    set_gate(32, (u32)irq32, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(33, (u32)irq33, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(34, (u32)irq34, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(35, (u32)irq35, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(36, (u32)irq36, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(37, (u32)irq37, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(38, (u32)irq38, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(39, (u32)irq39, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(40, (u32)irq40, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(41, (u32)irq41, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(42, (u32)irq42, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(43, (u32)irq43, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(44, (u32)irq44, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(45, (u32)irq45, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(46, (u32)irq46, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);
    set_gate(47, (u32)irq47, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 0);

    //set_gate(0x80, (u32)isr0x80, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 3);
    set_gate(0x80, (u32)irq128, code_segment_selector, GATE_TYPE_32BIT_INTERRUPT, 3);

    idt_descriptor.size = sizeof(gates) - 1;
    idt_descriptor.offset = (u32)gates;
    load_idt_descriptor((u32)&idt_descriptor);
}

void dump_registers(interrupt_frame_t *regs) {
    log_debug("DS      : %08x", regs->ds);
    log_debug("CS      : %08x", regs->cs);
    log_debug("EDI     : %08x", regs->edi);
    log_debug("ESI     : %08x", regs->esi);
    log_debug("EBP     : %08x", regs->ebp);
    log_debug("ESP     : %08x", regs->esp_dummy);
    log_debug("EBX     : %08x", regs->ebx);
    log_debug("EDX     : %08x", regs->edx);
    log_debug("ECX     : %08x", regs->ecx);
    log_debug("EAX     : %08x", regs->eax);
    log_debug("INT_NO  : 0x%x", regs->int_no);
    log_debug("ERR_CODE: 0x%x", regs->err_code);
    log_debug("EIP     : %08x", regs->eip);
    log_debug("EFLAGS  : %08x", regs->eflags);
    log_debug("USER_ESP: %08x", regs->user_esp);
    log_debug("SS      : %08x", regs->ss);
}
