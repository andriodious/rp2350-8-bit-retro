// The disc in drive 0 and the built-in disc's save disc (drive.h).
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "pico/stdlib.h"
#include "hardware/flash.h"

#include "drive.h"
#include "sd_persist.h"
#include "machine_if.h"
#include "mem.h"
#if MACHINE_C64
#include "t64.h"
#include "crt.h"
#endif

static const uint8_t *s_golden;     // the built-in disc (NULL: none)
static uint32_t s_golden_size;
static uint8_t *s_staging;
static char s_name[72];             // "" for the built-in disc
static bool s_persist;              // the built-in disc is in: keep its writes
static bool s_save_ok;              // there's a save disc for it (the region, and it fits)
static uint32_t s_golden_hash, s_last_writes, s_quiet;
static uint32_t s_since_commit;         // frames since the last commit (up to SAVE_EVERY)
static bool s_pending, s_committed;     // the drive written and quiet, not yet kept; a commit this boot
static uint32_t s_flash_commits;        // successful changed-disc commits this boot
static bool s_commit_failed;           // allow explicit retry without writing every frame
enum { QUIET_FRAMES = 50 };
static uint32_t s_head_off, s_data_off, s_save_size;

#define SAVE_MAGIC 0x53415645u      // "SAVE"
typedef struct {
    uint32_t magic, golden_hash, golden_size, saves;
} save_head_t;

static uint32_t fnv(const uint8_t *p, uint32_t n) {
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}

// the save disc's header, if it's a copy of this golden disc
static const save_head_t *save_head(void) {
    if (!s_save_ok) return NULL;
    const save_head_t *h = (const save_head_t *) mem_flash_ptr(s_head_off);
    return h->magic == SAVE_MAGIC && h->golden_hash == s_golden_hash && h->golden_size == s_golden_size ? h : NULL;
}

// another disc's save disc is there (another build's built-in disc, or the other machine's): it
// isn't this one's to write over. !restore (drive0_restore) gives the region to this disc.
static bool save_taken(void) {
    if (!s_save_ok || save_head()) return false;
    return ((const save_head_t *) mem_flash_ptr(s_head_off))->magic == SAVE_MAGIC;
}

static const uint8_t *save_data(void) {
    return mem_flash_ptr(s_data_off);
}

// the built-in disc into the drive: the save disc if there is one for it, else the golden one
static void load_builtin(bool boot) {
    sd_persist_detach();
    s_name[0] = 0;
    s_persist = s_save_ok;
    if (save_head()) machine_drive_load(save_data(), s_save_size, false, boot);
    else machine_drive_load(s_golden, s_golden_size, false, boot);
    s_last_writes = machine_drive_writes();
    s_quiet = QUIET_FRAMES;
    s_pending = false; // a previous disc's timer does not belong to this one
    s_commit_failed = false;
}

void drive0_init(const uint8_t *golden, uint32_t golden_size, uint8_t *staging) {
    s_golden = golden;
    s_golden_size = golden ? golden_size : 0;
    s_staging = staging;
    uint32_t head_size;
    s_save_ok = golden && golden_size &&
                mem_flash_region(MEM_FLASH_SAVE_HEAD, &s_head_off, &head_size) &&
                mem_flash_region(MEM_FLASH_SAVE_DATA, &s_data_off, &s_save_size) &&
                golden_size <= s_save_size;
#if MACHINE_C64 || MACHINE_SPECTRUM
    s_save_ok = false; // C64 disk writes stay in RAM, never use the BBC save region.
#endif
    if (s_save_ok) s_golden_hash = fnv(golden, golden_size);
    if (save_taken()) printf("DISC the save disc is another disc's: saves to this one aren't kept (restore to start one)\n");
    load_builtin(false);
}

uint8_t *drive0_staging(void) {
    return s_staging;
}

#if MACHINE_SPECTRUM
void drive0_spectrum_rom(unsigned kb){
    s_persist=false;
    snprintf(s_name,sizeof s_name,"%uK ROM",kb);
}
#endif
const char *drive0_name(void) {
    return s_name[0] ? s_name : NULL;
}

const char *drive0_builtin_title(void) {
    // DFS: the title's first 8 characters at the start of sector 0, the last 4 at sector 1's
#if MACHINE_SPECTRUM
    return s_golden ? "Elite Spectrum 48K" : "";
#elif MACHINE_C64
    return s_golden ? "Elite C64 PAL" : "";
#else
    static char t[13];
    uint32_t n = 0;
    if (s_golden && s_golden_size >= 512)
        for (int i = 0; i < 12; i++) {
            uint8_t c = s_golden[i < 8 ? i : 256 + i - 8];
            if (c == 0) break;
            t[n++] = c >= 32 && c < 127 ? (char) c : ' ';
        }
    while (n && t[n - 1] == ' ') n--;
    t[n] = 0;
    return t;
#endif
}

int drive0_saves(void) {
    if (!s_save_ok) return -1;
    return save_head() ? 1 : 0;
}

const char *drive0_source(void) {
    static char s[40];
    const save_head_t *h = save_head();
    if (!s_persist) snprintf(s, sizeof s, "%s", s_name[0] ? s_name : "NONE");
    else if (h) snprintf(s, sizeof s, "SAVE DISC (%lu)", (unsigned long) h->saves);
    else snprintf(s, sizeof s, "ORIGINAL");
    return s;
}

bool drive0_insert(const char *name, uint32_t size, bool start_title) {
    if(!sd_persist_sync())return false;
#if !MACHINE_C64
    (void)start_title;
#endif
    uint8_t *ram = s_staging;
    if (!ram || size == 0 || size > DRIVE_IMAGE_MAX) return false;
#if MACHINE_SPECTRUM
    extern bool spectrum_load_image(const char *,const uint8_t *,uint32_t);
    if (!spectrum_load_image(name,ram,size)) return false;
    s_persist = false;
    snprintf(s_name, sizeof s_name, "%s", name);
    return true;
#elif MACHINE_C64
    const char *dot = strrchr(name, '.');
    if (!dot) return false;
    bool valid64 = !strcasecmp(dot,".d64") && (size==174848 || size==175531 || size==196608 || size==197376);
    bool valid81 = !strcasecmp(dot,".d81") && (size==819200 || size==822400);
    bool tape = !strcasecmp(dot,".t64") || !strcasecmp(dot,".p00");
    if (!strcasecmp(dot,".crt")) {
        if (!c64_cartridge_insert(ram,size)) return false;
    } else if (tape) {
        if (!c64_tape_insert(ram, size, start_title && !strcasecmp(dot, ".t64"))) return false;
    } else {
        if (!valid64 && !valid81) return false;
        machine_drive_load(ram, size, false, true);
    }
    s_persist = false;
    snprintf(s_name, sizeof s_name, "%s", name);
    s_last_writes = machine_drive_writes();
    return true;
#else
    // DFS single sided (.ssd) or interleaved double sided (.dsd). The name isn't always right
    // (double sided images get called .ssd), so ask the disc too: its catalogue (bytes 6 and 7 of
    // sector 1) says how many sectors a side holds, so an image bigger than one side is two.
    const char *dot = strrchr(name, '.');
    bool dsd = dot && !strcasecmp(dot, ".dsd");
    uint32_t side_sectors = size >= 0x108 ? (((ram[0x106] & 3u) << 8) | ram[0x107]) : 0;
    if ((side_sectors == 400 || side_sectors == 800) && size > side_sectors * 256) dsd = true;
    if (!dsd && size > DRIVE_IMAGE_MAX / 2) return false;
    uint32_t padded = (size + 255) & ~255u;     // whole sectors
    memset(ram + size, 0, padded - size);
    sd_persist_detach();
    s_persist = false;                          // Web images remain session-only.
    machine_drive_load(ram, padded, dsd, true);
    snprintf(s_name, sizeof s_name, "%s", name);
    s_last_writes = machine_drive_writes();
    return true;
#endif
}

#if MACHINE_C64
void drive0_unload(void) {
    machine_drive_load(NULL,0,false,true);
    s_persist=false;snprintf(s_name,sizeof s_name,"NONE");s_last_writes=0;
}
#endif
void drive0_eject(void) {
    if(!sd_persist_sync())return;
    load_builtin(true);
    printf("DISC built-in\n");
}

void drive0_restore(void) {
    if(!sd_persist_sync())return;
    if (!s_save_ok) return;
    mem_flash_write_sector(s_head_off, NULL, 0);
    load_builtin(true);
    printf("DISC golden disc restored\n");
}

#if MACHINE_C64 || MACHINE_SPECTRUM
// These machines never persist BBC save discs. Do not reserve their sector buffers.
bool drive0_import(uint32_t size, const char **why) {
    (void)size; *why = "this build keeps no save disc"; return false;
}
void drive0_frame(void) {}
void drive0_sync(void) {}
#else
// Core 0 serialises imports and commits. Flash writes finish synchronously
// before the next sector is prepared. Reject re-entry from a callback.
static _Alignas(4) uint8_t s_sector[FLASH_SECTOR_SIZE];
static bool s_sector_busy;

static bool import_save(uint32_t size, const char **why) {
    if(!sd_persist_sync()){*why="SD save failed";return false;}
    uint8_t *blk = s_sector;
    const uint8_t *img = s_staging;
    if (!s_save_ok) { *why = "this build keeps no save disc"; return false; }
    if (!img || size < 512 || size > s_save_size) { *why = "not a single sided disc the save disc can hold"; return false; }
    // the same disc: its title (sector 0's first 8 bytes, sector 1's first 4) as the built-in one's
    if (memcmp(img, s_golden, 8) || memcmp(img + 256, s_golden + 256, 4)) { *why = "not a copy of the built-in disc (another title)"; return false; }
    const save_head_t *h = save_head();
    uint32_t saves = h ? h->saves : 0;
    for (uint32_t off = 0; off < s_save_size; off += FLASH_SECTOR_SIZE) {
        for (uint32_t i = 0; i < FLASH_SECTOR_SIZE; i++) blk[i] = off + i < size ? img[off + i] : 0;
        if (!mem_flash_write_sector(s_data_off + off, blk, FLASH_SECTOR_SIZE) ||
            memcmp(blk, save_data() + off, FLASH_SECTOR_SIZE)) {
            *why = "the flash write failed";
            return false;
        }
    }
    // Write the header last. An import updates the existing slot in place.
    save_head_t nh = {SAVE_MAGIC, s_golden_hash, s_golden_size, saves + 1};
    if (!mem_flash_write_sector(s_head_off, &nh, sizeof nh) ||
        memcmp(&nh, mem_flash_ptr(s_head_off), sizeof nh)) {
        *why = "the save header write failed";
        return false;
    }
    load_builtin(true);
    printf("DISC imported as the save disc (%lu bytes)\n", (unsigned long) size);
    return true;
}

bool drive0_import(uint32_t size, const char **why) {
    if (s_sector_busy) { *why = "save busy"; return false; }
    s_sector_busy = true;
    bool ok = import_save(size, why);
    s_sector_busy = false;
    return ok;
}

// the sectors written since the last time, into the save disc: only the flash sectors that changed
static void commit_save(void) {
    s_commit_failed = true;
    uint8_t *blk = s_sector;
    const save_head_t *h = save_head();
    if (!h && save_taken()) {
        printf("DISC not saved: the save disc is another disc's (restore to start one for this disc)\n");
        return;
    }
    int blocks = 0;
    for (uint32_t off = 0; off < s_save_size; off += FLASH_SECTOR_SIZE) {
        // what's there now (the first save copies the whole disc), then the sectors written
        for (uint32_t i = 0; i < FLASH_SECTOR_SIZE; i++) {
            uint32_t a = off + i;
            blk[i] = h ? save_data()[a] : a < s_golden_size ? s_golden[a] : 0;
        }
        bool any = false;
        for (uint32_t s = off / 256; s < (off + FLASH_SECTOR_SIZE) / 256; s++) {
            // The sector exporter distinguishes a clean track from an unreadable dirty one.
            int result = machine_sd_sector(s / 10, s % 10, blk + (s * 256 - off));
            if (result < 0) {
                printf("DISC save failed reading sector %lu\n", (unsigned long) s);
                return;
            }
            any |= result > 0;
        }
        if (h && (!any || !memcmp(blk, save_data() + off, FLASH_SECTOR_SIZE))) continue;
        if (!mem_flash_write_sector(s_data_off + off, blk, FLASH_SECTOR_SIZE) ||
            memcmp(blk, save_data() + off, FLASH_SECTOR_SIZE)) {
            printf("DISC save failed\n");
            return;
        }
        blocks++;
    }
    if (!h) {
        // last, and once: a save disc half copied isn't one. (Not rewritten at each save, for the flash's sake:
        // its sectors take ~100,000 erases, and a Presto may play all day, every day)
        save_head_t nh = {SAVE_MAGIC, s_golden_hash, s_golden_size, 1};
        if (!mem_flash_write_sector(s_head_off, &nh, sizeof nh) || !save_head()) {
            printf("DISC save header failed\n");
            return;
        }
    }
    machine_drive_clean();
    s_commit_failed = false;
    s_since_commit = 0, s_committed = true;
    if (blocks) ++s_flash_commits;
    printf("DISC saved (%d blocks)\n", blocks);
}

static void commit(void) {
    if (s_sector_busy) { s_pending = true; return; }
    s_sector_busy = true;
    commit_save();
    s_sector_busy = false;
}

// A game's saves reach the flash a second after the drive goes quiet the first time after a boot, then at most once
// an hour (SAVE_EVERY frames): the sectors a save writes (the catalogue, the file) take an erase each time, and a
// Presto playing all day saves every few minutes. At 24 a day the flash's ~100,000 erases last ~11 years of play
// without a break. Explicit saves and planned restarts can commit earlier. A physical reset loses
// pending changes. Scheduled and manual saves both require a quiet drive.
#define SAVE_EVERY (60u * 60u * 50u)
drive_flash_view_t drive0_flash_view(void) {
    // Do not sync, read a mutable sector, or advance the quiet timer here.
    bool valid = save_head() != NULL;
    bool busy = s_persist && (s_quiet < QUIET_FRAMES || machine_drive_writes() != s_last_writes);
    return (drive_flash_view_t) {
        .data = valid ? save_data() : NULL,
        .size = valid ? s_save_size : 0,
        .commits = s_flash_commits,
        .state = !s_save_ok ? "unavailable" : valid ? "matching" :
                 save_taken() ? "different_disc" : "no_save_disc",
        .active = s_persist,
        .busy = busy,
        .pending = s_persist && (s_pending || busy || s_commit_failed),
        .commit_failed = s_persist && s_commit_failed,
    };
}

drive_flash_result_t drive0_flash_flush(void) {
    drive_flash_view_t v = drive0_flash_view();
    if (!v.active || save_taken()) return FLASH_INACTIVE;
    if (s_sector_busy || v.busy) return FLASH_BUSY;
    if (!v.pending) return FLASH_UNCHANGED;
    s_pending = false;
    commit();
    if (s_commit_failed) return FLASH_FAILED;
    return s_flash_commits != v.commits ? FLASH_SAVED : FLASH_UNCHANGED;
}

void drive0_frame(void) {
    sd_persist_frame();
    if (s_since_commit < SAVE_EVERY) s_since_commit++;
    if (!s_persist) return;
    uint32_t w = machine_drive_writes();
    if (w != s_last_writes) {
        s_last_writes = w;
        s_quiet = 0;
    } else if (s_quiet < QUIET_FRAMES && ++s_quiet == QUIET_FRAMES) {
        s_pending = true;
    }
    // An older pending save can reach its deadline during a newer disc write.
    if (s_pending && s_quiet == QUIET_FRAMES && (!s_committed || s_since_commit >= SAVE_EVERY)) {
        s_pending = false;
        commit();
    }
}

void drive0_sync(void) {
    if(!sd_persist_sync())return;
    if (!s_persist) return;
    if (machine_drive_writes() != s_last_writes || s_quiet < QUIET_FRAMES || s_pending || s_commit_failed) {
        s_last_writes = machine_drive_writes();
        s_quiet = QUIET_FRAMES, s_pending = false;
        commit();
    }
}

#endif
