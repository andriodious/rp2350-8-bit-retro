#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void *psram_malloc(size_t);
void *psram_realloc(void *, size_t);
void psram_free(void *);
void c64_memory_init(void);
#if C64_SRAM_CHIPS
void c64_init_sram_chips(void);
uint32_t c64_chip_sram_bytes(void);
#endif
#ifdef __cplusplus
}
#endif
