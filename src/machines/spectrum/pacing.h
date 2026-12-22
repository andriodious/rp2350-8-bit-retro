#pragma once
#include <stdbool.h>
#include <stdint.h>

// Track real time during Turbo. A fast guest frame must never create
// future sleep debt when the user returns to normal speed.
static inline uint64_t spectrum_deadline(uint64_t due,uint64_t now,
                                         unsigned period,bool turbo){
    if(turbo || due>now)return now;
    due+=period;
    return now>due+period ? now : due;
}
