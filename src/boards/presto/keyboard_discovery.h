#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
bool keyboard_discovery_busy(void);
bool keyboard_discovery_choosing(void);
void keyboard_discovery_release_choice(void);
int keyboard_discovery_start(void);
// A Classic result from the current keyboard scan (never from mouse discovery).
bool keyboard_discovery_matches(uint32_t id, const uint8_t address[6]);
#if BT_MOUSE_BLE
// Only a fresh, finished mouse scan may resolve an address-only selection.
int mouse_discovery_start(void);
bool mouse_discovery_results(void);
bool mouse_discovery_choosing(void);
// Validate '<scan_id> <route> <MAC>', stop only that mouse scan, and return
// the equivalent legacy command on success.
int mouse_discovery_pick(const char *args, bool available, char command[32]);
bool mouse_discovery_le_type(const uint8_t *address, uint8_t *type);
bool mouse_discovery_classic(const uint8_t *address);
#endif
void keyboard_discovery_stop(void);
void keyboard_discovery_frame(void);
bool keyboard_discovery_event(uint8_t *packet, uint16_t size);
void keyboard_discovery_json(char *out, size_t size);

#include "presto_bluetooth.h"
unsigned keyboard_discovery_count(void);
bool keyboard_discovery_device(unsigned index, bluetooth_setup_device_t *out);
