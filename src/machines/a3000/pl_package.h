// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { PL_MANIFEST_BYTES = 192, PL_PARTS = 4 };

struct pl_package {
    const uint8_t *manifest;
    const uint8_t *part[PL_PARTS];  // !Boot, !Run, !Sprites, Reader
    uint32_t length[PL_PARTS];
    uint32_t revision;
};

// Pass the A3000 child selected and approved by app_load. On success the
// views borrow its immutable bytes. On failure the output stays untouched.
bool pl_unpack(const uint8_t *child, size_t bytes, struct pl_package *out);

// The caller must first establish the exact manifest length on disc.
bool pl_manifest_known(const uint8_t manifest[PL_MANIFEST_BYTES]);
bool pl_hash_matches(const uint8_t *data, size_t bytes, const uint8_t expected[32]);
