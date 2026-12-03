#ifndef SD_PERSIST_H
#define SD_PERSIST_H
#include <stdbool.h>
#include <stdint.h>
#if MACHINE_MASTER
void sd_persist_attach(const char *, const uint8_t *, uint32_t);
void sd_persist_detach(void);
void sd_persist_frame(void);
bool sd_persist_sync(void);
void sd_persist_json(char *, uint32_t);
// -1 means an unreadable dirty track: never acknowledge a partial save.
int machine_sd_sector(int track, int sector, uint8_t *out);
bool board_sd_checkpoint(const char *name, uint32_t old_size, uint32_t old_hash,
                         uint32_t size, uint32_t *new_hash);
#else
static inline void sd_persist_attach(const char *n,const uint8_t *p,uint32_t z){(void)n;(void)p;(void)z;}
static inline void sd_persist_detach(void){}
static inline void sd_persist_frame(void){}
static inline bool sd_persist_sync(void){return true;}
static inline void sd_persist_json(char *p,uint32_t n){if(n)*p=0;}
#endif
#endif
