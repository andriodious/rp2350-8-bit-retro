#include "reset_trace.h"

volatile uint32_t c64_trace_word __attribute__((section(".uninitialized_data.c64_trace")));
bool c64_trace_normal_boot;
unsigned c64_trace_previous;

void c64_trace_begin(bool normal) {
    c64_trace_normal_boot = normal;
    c64_trace_previous = c64_trace_decode(c64_trace_word);
    c64_trace_stage(10);
}

static bool same_words(const volatile uint32_t *ram, const volatile uint32_t *flash, uintptr_t bytes) {
    for (uintptr_t i = 0; i < bytes / sizeof(uint32_t); ++i)
        if (ram[i] != flash[i]) return false;
    return true;
}

// Linker-delimited setup code and literal pools, compared before entering direct mode.
extern const uint32_t __psram_first[], __psram_last[], __psram_load[];
bool c64_trace_check_setup(void) {
    return same_words(__psram_first, __psram_load, (uintptr_t)__psram_last - (uintptr_t)__psram_first);
}
