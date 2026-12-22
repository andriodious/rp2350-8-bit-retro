// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
enum sd_prompt_state {
    SD_PROMPT_IDLE=0, SD_PROMPT_INSERT, SD_PROMPT_MISSING, SD_PROMPT_WRONG,
    SD_PROMPT_ERROR, SD_PROMPT_CHECKING
};
enum sd_prompt_state sd_request_state(void);
bool sd_request_retry(void);
void sd_request_cancel(void);
bool sd_request_held(void);
bool sd_pilot_waiting(void);
bool sd_request_reopen(void);
#ifdef A3000_PILOTLOG
bool sd_request_setup(void);
bool sd_setup_approved(void);
#endif
