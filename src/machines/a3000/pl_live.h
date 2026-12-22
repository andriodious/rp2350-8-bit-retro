// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "arm2.h"
#include "a3000_plugin.h"

// Core 0 only. All methods run between guest slices except the lightweight
// drive notifications and the bounded guest helper in the scheduler.
const struct a3000_local_files_v1 *pl_live_frame(bool enter);
void pl_live_mount(void);
void pl_live_window(bool open);
void pl_live_cancel(void);
void pl_live_quarantine(void);
void pl_live_verified(void);
bool pl_live_sync(void);
void pl_live_changed(uint32_t at,uint32_t bytes);
const char *pl_live_status(void);
extern bool pl_live_service;
void pl_live_step(Arm *cpu);
#ifdef PL_LIVE_HOST
bool pl_host_buffer(const void *p,uint32_t bytes);
#endif

bool pl_guest_start(Arm *c,const uint8_t *old_log,const uint8_t *new_log);
bool pl_guest_running(void);
bool pl_guest_success(void);
void pl_guest_execute(Arm *c,unsigned count);
void pl_guest_reset(void);

void pl_shadow_begin(void);
bool pl_shadow_finish(bool success,const uint8_t *expected_log);
