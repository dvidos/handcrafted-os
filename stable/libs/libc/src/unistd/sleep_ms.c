#include "../libc_internal.h"

/**
 * @brief Suspends execution for a specified number of milliseconds.
 *
 * @param millisec The number of milliseconds to sleep.
 */
unsigned int sleep_ms(unsigned int millisecs) {
    return syscall(SYS_SLEEP, millisecs, 0, 0, 0, 0);
}
