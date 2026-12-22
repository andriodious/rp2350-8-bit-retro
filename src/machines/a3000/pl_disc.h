// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "pl_package.h"

enum pl_result { PL_OFF, PL_SKIP, PL_CURRENT, PL_INSTALL, PL_UPGRADE, PL_IO_ERROR,
                 PL_READ_ONLY, PL_BAD_PACKAGE, PL_DOWNGRADE, PL_CHECK_FAT };
enum { PL_ADF_BYTES = 800 * 1024 };

// Inspect a stable Reader 4 image without editing it. Use at file-operation
// boundaries, not on every frame. The caller owns mount, write permission and
// FileCore coherency checks. Outputs are unchanged on rejection.
bool pl_resolve(const uint8_t *image, size_t size,
                uint32_t *native_offset, uint32_t *log_offset);

// Require a complete 1024-byte buffer before calling either test. The record
// check covers PLG1/2 format and integrity. Bind commander CRC and sequence
// separately against the current save window.
bool pl_record_blank(const uint8_t *record);
bool pl_record_valid(const uint8_t *record);
uint32_t pl_crc32(const uint8_t *data, size_t size);

// Private, non-overlapping banks. Only INSTALL/UPGRADE produce a candidate.
// No in-place editing or IO, even when storage is writable.
enum pl_result pl_prepare(const uint8_t *source, uint8_t *candidate, size_t bytes,
                          const struct pl_package *pkg, bool *fresh);

// Validate the standalone 2048-byte sector pair before accepting guest I/O.
bool pl_check_map(const uint8_t *data);

// Validate the standalone 2048-byte sector pair before accepting guest I/O.
bool pl_check_folder(const uint8_t *data);
