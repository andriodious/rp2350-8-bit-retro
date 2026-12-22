#pragma once
#include "board.h"
// A3000 allocates two 1 MiB floppy banks, of which only 800 KiB each
// is addressable by FileCore. Keep cold data in the first unused tail.
// The board checks all 8 MiB before starting the network on core 0.
enum { ARC_HID_OFFSET=0x400000+819200, ARC_HID_BYTES=3072,
       ARC_SCAN_OFFSET=ARC_HID_OFFSET+ARC_HID_BYTES, ARC_SCAN_BYTES=2048,
       ARC_BLE_OFFSET=ARC_SCAN_OFFSET+ARC_SCAN_BYTES, ARC_BLE_BYTES=4096,
       ARC_USB_OFFSET=ARC_BLE_OFFSET+ARC_BLE_BYTES, ARC_USB_BYTES=1920,
       ARC_PROFILE_OFFSET=ARC_USB_OFFSET+ARC_USB_BYTES, ARC_PROFILE_BYTES=1920,
       ARC_SPAN_OFFSET=ARC_PROFILE_OFFSET+ARC_PROFILE_BYTES, ARC_SPAN_BYTES=2048 };
_Static_assert(ARC_SPAN_OFFSET+ARC_SPAN_BYTES<=0x500000,"second ADF bank");
