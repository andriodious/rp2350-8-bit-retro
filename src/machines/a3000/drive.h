#pragma once
#include <stdint.h>
extern unsigned drive_reads,drive_errors;
int mount_floppy(const uint8_t *);
#include <stdbool.h>
extern char mounted[76];
bool replace_adf(const char *,void (*)(void));
extern const uint8_t *disc;
#ifdef A3000_PILOTLOG
bool boot_replace_adf(const char *,void (*)(void));
bool pilotlog_boot_fresh(void);
#endif

extern unsigned commander_seq,jameson_file,jameson_reads;
void commander_begin(bool on);
extern unsigned drive_writes;
int mount_floppy_rw(uint8_t *);
bool drive_writable(void);
bool drive_saving(void);
bool drive_commander_pending(void);
void drive_committed(void);

typedef bool (*HDReader)(uint32_t, uint8_t *, unsigned);
bool hd_attach(HDReader, uint32_t);
typedef bool (*HDWriter)(uint32_t, const uint8_t *, unsigned, bool);
void hd_set_writer(HDWriter);
bool hd_boot(void);
extern unsigned hd_reads,hd_writes,hd_errors,hd_recoveries;
bool hd_writable(void);

uint32_t hd_capacity(void);
