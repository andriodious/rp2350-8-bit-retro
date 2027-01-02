#pragma once
#include <stdint.h>
#include <stdbool.h>
// Called only for due automatic Classic pages. Cap deferral per deadline
// so a dashboard cannot starve a sleeping device indefinitely.
static inline bool classic_defer(uint32_t now,uint32_t due,uint32_t age,bool manual,uint32_t cap,unsigned failures){
 // Only extend the deadline for repeatedly absent devices during HTTP use.
 // Keep a final short quiet-window guard, bounded even under continuous load.
 uint32_t extra=failures>=3 ? (cap==30000u ? 120000u : 180000u) : 0;
 uint32_t elapsed=now-due;
 return !manual && ((age<40000u && elapsed<extra) ||
                    (age<3000u && elapsed<extra+cap));
}
uint32_t presto_http_age_ms(void);
