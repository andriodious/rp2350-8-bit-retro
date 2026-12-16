#pragma once
#include <stdint.h>
#include <stdbool.h>

#if C64_RESET_TRACE
#include "system.h"
#include "hardware/structs/watchdog.h"
#ifdef __cplusplus
extern "C" {
#endif
extern volatile uint32_t c64_trace_word;
extern bool c64_trace_normal_boot;
extern unsigned c64_trace_previous;
void c64_trace_begin(bool normal);
bool c64_trace_check_setup(void);
#ifdef __cplusplus
}
#endif

// Single aligned store. Retention is best effort, and never controls boot.
static inline uint32_t c64_trace_encode(uint8_t stage) {
    return 0xc64b0000u | ((uint32_t)stage << 8) | (stage ^ 255u);
}
static inline unsigned c64_trace_decode(uint32_t value) {
    uint8_t stage = (uint8_t)(value >> 8);
    return c64_trace_encode(stage) == value ? stage : 0;
}

// Used with flash temporarily inaccessible. No calls or external constants.
// Only subphases of 14 need to refine the normal watchdog record.
static inline __attribute__((always_inline)) void c64_trace_stage(uint8_t stage) {
    c64_trace_word = c64_trace_encode(stage);
    if (stage >= 140 && stage <= 149 && c64_trace_normal_boot)
        watchdog_hw->scratch[0] = C64_DIAG_MAGIC | stage;
}
#else
#define c64_trace_stage(stage) ((void)0)
#endif
