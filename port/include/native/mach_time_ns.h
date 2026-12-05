#ifndef MACH_TIME_NS_H
#define MACH_TIME_NS_H

#include <mach/mach_time.h>
#include <stdint.h>

static inline uint64_t mach_time_ns(void) {
    static mach_timebase_info_data_t s_tbi;
    if (s_tbi.denom == 0) mach_timebase_info(&s_tbi);
    return mach_absolute_time() * s_tbi.numer / s_tbi.denom;
}

#endif /* MACH_TIME_NS_H */
