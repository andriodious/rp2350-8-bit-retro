// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#if PRESTO_USB_LAB
#include "mouse_input.h"
#include <stdbool.h>
#include <stdint.h>
#if !PRESTO_MOUSE_ROUTER || !NIMBUS_TEST || FRONTEND_NO_USB_COMMANDS
#error "USB lab requires the five-machine mouse and Nimbus preset with USB commands"
#endif
bool lab_input(const char *args);
bool lab_mouse_active(void);
void lab_mouse_read(MouseSample *sample,bool accept);
#include <stddef.h>
#include <string.h>
bool lab_power(const char *cmd);
bool lab_sd_pending(void);
static inline bool lab_is_power(const char *op){
    return !strcmp(op,"reset") || !strncmp(op,"machine ",8);
}
int lab_stats(char *out,size_t size);
#if BT_MOUSE_BLE
int lab_mouse_stats(char *out,size_t size,int n);
#else
static inline int lab_mouse_stats(char *out,size_t size,int n){(void)out;(void)size;return n;}
#endif
void lab_row(unsigned y,uint16_t *row);
#endif
