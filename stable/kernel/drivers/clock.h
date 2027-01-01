#ifndef _CLOCK_H
#define _CLOCK_H

#include "../arch/stack_frames.h"


struct real_time_clock_info {
    u8 seconds;
    u8 minutes;
    u8 hours;   // 24h mode
    u8 days;
    u8 dow;     // 1=Sunday
    u8 months;  // 1=Jan
    u16 years;
};

typedef struct real_time_clock_info real_time_clock_info_t;

u32 get_uptime_in_seconds();
void get_real_time_clock(real_time_clock_info_t *p);


void init_real_time_clock(u8 interrupt_divisor);
void real_time_clock_interrupt_interrupt_handler(interrupt_frame_t *regs);

u32 get_seconds_since_1970();

#endif
