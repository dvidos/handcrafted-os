#ifndef _MACROS_H
#define _MACROS_H



#define max(a, b)                   ((a) > (b) ? (a) : (b))
#define min(a, b)                   ((a) < (b) ? (a) : (b))

#define clamp(value, a, b)          ((value) < (a) ? (a) : ((value) > (b) ? (b) : (value)))

#define round_up(value, unit)       ((((value) + (unit) - 1)/(unit))*(unit))
#define round_down(value, unit)     ((((value)             )/(unit))*(unit))

#define round_up_4k(value)          (((value) + 0xFFF) & ~0xFFF)
#define round_down_4k(value)        (((value)        ) & ~0xFFF)
#define is_4k_aligned(value)        (((value) & 0xFFF) == 0)

#define array_len(arr)              (sizeof((arr)) / sizeof((arr[0])))



#endif // _MACROS_H
