#pragma once
#include <stdint.h>
#include <stdbool.h>

// Scratch 4..7 belong to the SDK. Only consume our own one-shot request.
enum { LINK_BOOT_A = 0x454c4b41u, LINK_BOOT_B = 0x454c4b42u };
static inline unsigned link_take_role(volatile uint32_t *word, bool restarted) {
    uint32_t request = *word;
    if (request != LINK_BOOT_A && request != LINK_BOOT_B) return 0;
    *word = 0;
    return restarted ? (request == LINK_BOOT_A ? 21u : 239u) : 0;
}
