#pragma once
#include "arm2.h"
#include <stddef.h>
enum { RESET_PERIOD=71, READ_PERIOD=80, PERIOD=READ_PERIOD, CPU_BYTES=offsetof(Arm,prefetched_op)+4 };
typedef struct {
    unsigned char cpu[CPU_BYTES];
    unsigned logical,reads,writes,rom,ram,slow;
} PollPoint;
_Static_assert(sizeof(PollPoint)*(PERIOD+1)<=20000,"poll scratch");
#ifdef ARC_LCD
PollPoint *arc_poll_buffer(void);
#endif
