#pragma once
#include "bus.h"
void clock_poll(Bus *);
bool clock_synced(void);
void clock_set(uint32_t);
