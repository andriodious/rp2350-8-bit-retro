#pragma once
/* Real SDK event accessors, mocked radio operations. */
#include "btstack_defines.h"
#include "btstack_event.h"
int gap_inquiry_start(uint8_t length);
int gap_inquiry_stop(void);
#if BT_MOUSE_BLE
void gap_set_scan_params(uint8_t scan_type, uint16_t interval, uint16_t window, uint8_t policy);
void gap_start_scan(void);
void gap_stop_scan(void);
#endif
