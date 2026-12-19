#pragma once
#include <stdint.h>
extern unsigned drive_reads,drive_errors;
int mount_floppy(const uint8_t *);
#include <stdbool.h>
extern char mounted[76];
bool replace_adf(const char *,void (*)(void));
extern const uint8_t *disc;

extern unsigned commander_seq,jameson_file,jameson_reads;
void commander_begin(bool on);
extern unsigned drive_writes;
int mount_floppy_rw(uint8_t *);
bool drive_writable(void);
bool drive_saving(void);
void drive_committed(void);
