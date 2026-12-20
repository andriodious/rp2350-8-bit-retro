#pragma once
#include <stdbool.h>
#include <stdatomic.h>
#include <stdint.h>
extern unsigned speed_pct;
extern atomic_uint volume;
extern atomic_bool muted;
bool insert_sd(const char *);
bool web_key(unsigned,bool);
bool web_pointer(unsigned,unsigned,unsigned);
void release_web(void);
extern bool live,menu_edge;
bool arc_flash_begin(bool *servicing);
void arc_flash_end(void);
void arc_present(const uint32_t *pixels);
void arc_gesture(unsigned n,unsigned x,unsigned y,bool tap);
void audio_get(bool *on,unsigned *level);
