#pragma once
#include <stdint.h>
extern uint32_t test_time;
static inline uint32_t time_us_32(void){return test_time*1000;}
