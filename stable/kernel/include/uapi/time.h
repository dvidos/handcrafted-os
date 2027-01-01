#ifndef _TIME_H
#define _TIME_H

#include "base.h"


// struture visible both to libc and kernel for syscall
typedef struct clocktime {
    u16 years;
    u8 months;  // 1=Jan
    u8 dow;     // 1=Sunday
    u8 days;
    u8 hours;   // 24h mode
    u8 minutes;
    u8 seconds;
} clocktime_t;



#endif // _TIME_H
