#pragma once
#include <stdbool.h>
#include <stdint.h>

// A separate release and second tap are required. Ignore contact bounce.
typedef struct { uint32_t first; bool armed; } LinkReturn;
static inline void return_update(LinkReturn *r, bool available, uint32_t now) {
    if (!available || now-r->first>=5000u) r->armed=false;
}
static inline bool return_confirm(LinkReturn *r, uint32_t now) {
    if (!r->armed) { r->first=now; r->armed=true; return false; }
    return now-r->first>=300u;
}
