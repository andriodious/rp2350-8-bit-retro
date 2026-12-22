// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "app_api.h"
#include <stddef.h>
#define A3000_PILOTLOG_V1 1u
#define A3000_FILE_PILOTLOG 1u
enum {
    A3000_FILE_OK=0, A3000_FILE_PENDING, A3000_FILE_COMMITTED,
    A3000_FILE_SKIPPED, A3000_FILE_STALE, A3000_FILE_IO_ERROR,
    A3000_FILE_BUSY, A3000_FILE_INVALID
};
// Core 0 plugin frame only. Exactly 1024 bytes in plugin RAM. No paths.
// Read returns SKIPPED only for a fresh blank. Stage a PLG2 template with
// commander CRC zero and a valid record CRC before the first save input.
// Commit arms or polls. Only COMMITTED writes seq_out and confirms SD.
struct a3000_local_files_v1 {
    uint32_t size,version,caps,mount_epoch;
    uint32_t (*ReadLocalFile)(uint32_t id,uint32_t epoch,void *dst,uint32_t bytes);
    uint32_t (*WriteLocalFile)(uint32_t id,uint32_t epoch,uint32_t expected_save_seq,
                               const void *src,uint32_t bytes,uint32_t *ticket_out);
    uint32_t (*CommitLocalFiles)(uint32_t epoch,uint32_t ticket,uint32_t *seq_out);
};
// Cast api->io only after checking the model and MACHINE_HOOK_VERSION.
// The base RAM pointer addresses physical RAM. Logical reads follow MEMC.
struct a3000_io {
    struct machine_hook_io base;
    uint32_t size, disc_crc, pc, psr;
    bool (*read_byte)(uint32_t address, uint8_t *out);
    // Optional extension. Mode 13 VIDC coordinates, native mouse deltas.
    int32_t x,y;
    uint32_t mode13;
    bool (*mouse)(int dx,int dy);
    bool (*button)(unsigned code,bool down);
    unsigned save_seq,elite_build,writable;
    void (*save_window)(bool open);
    unsigned jameson_file, jameson_reads;
    // Optional since R40.3. Replaces the current wall-clock mute, zero cancels.
    // Expires on the first plugin frame at or after the deadline. User settings
    // and turbo retain priority. Check size before accessing this field.
    void (*audio_mute_ms)(uint16_t ms);
    void (*note)(unsigned voice,unsigned hz,unsigned ms,unsigned gain);
    // Optional. NULL on firmware with provisioning only.
    const struct a3000_local_files_v1 *local_files;
    // Optional, core 0 plugin frame only. False after any guest write or swap.
    bool (*pilotlog_fresh)(void);
};

static inline const struct a3000_local_files_v1 *a3000_local_files(const struct a3000_io *io){
    if(!io || io->base.model!=MACHINE_MODEL_A3000 || io->base.version!=MACHINE_HOOK_VERSION ||
       io->size<offsetof(struct a3000_io,local_files)+sizeof io->local_files ||
       !io->base.ram || !io->base.ram_size)return NULL;
    const struct a3000_local_files_v1 *f=io->local_files;
    return f && f->size>=offsetof(struct a3000_local_files_v1,CommitLocalFiles)+sizeof f->CommitLocalFiles &&
           f->version==1 && (f->caps&A3000_PILOTLOG_V1) && f->mount_epoch &&
           f->ReadLocalFile && f->WriteLocalFile && f->CommitLocalFiles ? f : NULL;
}

// A verified factory Jameson on a provisioned disc still has a different
// whole-image CRC. Never substitute the factory CRC for the real media ID.
static inline bool a3000_pilotlog_fresh(const struct a3000_io *io){
    return io && io->base.model==MACHINE_MODEL_A3000 && io->base.version==MACHINE_HOOK_VERSION &&
        io->size>=offsetof(struct a3000_io,pilotlog_fresh)+sizeof io->pilotlog_fresh &&
        io->pilotlog_fresh && io->pilotlog_fresh();
}
#define A3000_IO_BEFORE_AUDIO offsetof(struct a3000_io, audio_mute_ms)
static inline bool a3000_has_audio_mute(const struct a3000_io *io){
    return io && io->size>=A3000_IO_BEFORE_AUDIO+sizeof io->audio_mute_ms && io->audio_mute_ms;
}

// R40.4 optional mixer. Voices 0..2, 65..2000 Hz, 1..4000 ms, gain 1..100.
// Zero frequency, duration or gain releases the specified voice.
static inline bool a3000_has_notes(const struct a3000_io *io){
    return io && io->size>=offsetof(struct a3000_io,note)+sizeof io->note && io->note;
}
