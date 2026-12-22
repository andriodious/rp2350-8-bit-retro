// SPDX-License-Identifier: GPL-3.0-only
// PilotLog provisioning v1. Parse byte offsets, never host-sized app pointers.
#include "pl_package.h"
#include "app_api.h"
#include <string.h>

#if defined(__ARM_ARCH_8M_MAIN__)
#include "pico/sha256.h"
#elif defined(__APPLE__)
#include <CommonCrypto/CommonDigest.h>
#else
#include <openssl/sha.h>
#endif

enum { HEADER = 152, FOOTER = 16, ENTRY = 44, MAX_PART = 7800 };
_Static_assert(PL_MANIFEST_BYTES == 16 + PL_PARTS * ENTRY, "PLMF header and resources");

static uint32_t le32(const uint8_t *p) {
    return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

bool pl_hash_matches(const uint8_t *data, size_t bytes, const uint8_t expected[32]) {
    if (!data || !expected || bytes > UINT32_MAX) return false;
#if defined(__ARM_ARCH_8M_MAIN__)
    // Avoid reserving a DMA channel or waiting on another core's SHA lock.
    pico_sha256_state_t state;
    sha256_result_t result;
    if (pico_sha256_try_start(&state, SHA256_BIG_ENDIAN, false) != PICO_OK) return false;
    pico_sha256_update_blocking(&state, data, bytes);
    pico_sha256_finish(&state, &result);
    return !memcmp(result.bytes, expected, 32);
#else
    uint8_t digest[32];
#if defined(__APPLE__)
    if (!CC_SHA256(data, (CC_LONG)bytes, digest)) return false;
#else
    if (!SHA256(data, bytes, digest)) return false;
#endif
    return !memcmp(digest, expected, sizeof digest);
#endif
}

// Explicitly approved SHA-256 of each entire PLMF, including file IDs, types,
// lengths and digests. A self-consistent but unfamiliar build is not eligible.
bool pl_manifest_known(const uint8_t manifest[PL_MANIFEST_BYTES]) {
    static const uint8_t approved[][32] = {
        { // Reader 3, PLG1
            0x6d,0x40,0xce,0x3d,0xab,0xb6,0x71,0x9e,0x31,0x7d,0x39,0xe1,0x7c,0x62,0x5a,0xef,
            0xfd,0x0b,0x1a,0x57,0xf0,0xd2,0x97,0x86,0xd1,0x13,0xa3,0xc8,0xb0,0x0b,0x8a,0x5a
        },
        { // Reader 4, PLG2, retains PLG1 reading
            0x50,0x2f,0xfb,0x53,0x5a,0x2b,0x6a,0x96,0x6c,0xbd,0x64,0x4f,0x23,0x7b,0x0c,0x70,
            0xf8,0x0c,0x1f,0x81,0x85,0xfa,0x98,0x60,0xcd,0xaf,0x84,0x06,0x09,0xf6,0xee,0xf0
        }
    };
    if (!manifest || memcmp(manifest, "PLMF", 4) || le32(manifest+4) != 1) return false;
    uint32_t rev = le32(manifest+8);
    if ((rev != 3 && rev != 4) || le32(manifest+12) != rev-2) return false;
    return pl_hash_matches(manifest, PL_MANIFEST_BYTES, approved[rev-3]);
}

// Same wire CRC as app.c. This also checks an isolated test child without
// booting the loader. The CRC field is zero for this calculation.
static uint32_t child_crc(const uint8_t *child, size_t bytes) {
    uint32_t crc = UINT32_MAX;
    for (size_t i=0; i<bytes; ++i) {
        if (i < 64 || i >= 68) crc ^= child[i];
        for (int j=0; j<8; ++j) crc = (crc >> 1) ^ ((0u - (crc & 1)) & 0xedb88320u);
    }
    return ~crc;
}

bool pl_unpack(const uint8_t *child, size_t bytes, struct pl_package *out) {
    if (!child || !out || bytes < HEADER+FOOTER+PL_MANIFEST_BYTES || bytes > APP_SLOT_SIZE ||
        le32(child) != APP_MAGIC || le32(child+4) != (HEADER << 16 | APP_API_VERSION) ||
        le32(child+8) != MACHINE_MODEL_A3000 || memcmp(child+12, "elite-agent", 12) ||
        le32(child+60) != bytes || le32(child+116) || le32(child+124)) return false;
    const uint8_t *footer = child + (bytes - FOOTER);
    size_t body = le32(footer+8);
    if (memcmp(footer, "PLRF", 4) || le32(footer+4) != 1 ||
        le32(footer+12) != PL_MANIFEST_BYTES || body <= PL_MANIFEST_BYTES ||
        body > bytes-HEADER-FOOTER || ((bytes-FOOTER-body) & 3u)) return false;
    const uint8_t *manifest = footer - PL_MANIFEST_BYTES;
    if (!pl_manifest_known(manifest) || !le32(child+64) ||
        child_crc(child, bytes) != le32(child+64)) return false;

    // Fixed order, contiguous bytes. No paths, addresses or alignment gaps
    // between resources. Every length must fit the remaining child payload.
    static const uint16_t types[PL_PARTS] = {0xfeb, 0xfeb, 0xff9, 0xff8};
    struct pl_package pkg = {.manifest = manifest, .revision = le32(manifest+8)};
    const uint8_t *p = footer - body;
    size_t left = body - PL_MANIFEST_BYTES;
    for (unsigned i=0; i<PL_PARTS; ++i) {
        const uint8_t *e = manifest + 16 + i*ENTRY;
        uint32_t n = le32(e+8);
        if (le32(e) != i+1 || le32(e+4) != types[i] || !n || n > MAX_PART ||
            n > left || !pl_hash_matches(p, n, e+12)) return false;
        pkg.part[i] = p;
        pkg.length[i] = n;
        p += n;
        left -= n;
    }
    if (left) return false;
    *out = pkg;
    return true;
}
