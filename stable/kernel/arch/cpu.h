#ifndef _CPU_H
#define _CPU_H

#include "../include/ctypes.h"


u32 cpu_get_cs_register();
u32 cpu_get_ds_register();
u32 cpu_get_ss_register();


// suffix	meaning	number of bits
// b	byte	8
// w	word	16
// l	longword	32
// q	quadword	64

u8 inb(u16 port);
u16 inw(u16 port);
u32 inl(u16 port);

void outb(u16 port, u8 data);
void outw(u16 port, u16 data);
void outl(u16 port, u32 data);

void cli(void);
void sti(void);
bool interrupts_enabled(void);

// these maintain internal level
void pushcli(void);
void popcli(void);

// we cannot detect if NMI is disabled
void disable_nmi();
void enable_nmi();

// a non-zero means CPUID is supported
extern u32 get_cpuid_availability();

#endif
