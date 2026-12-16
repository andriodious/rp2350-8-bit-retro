// Built-in DFS save disc, read through the uncached flash view between frames.
// Listing touches only the catalogue. Never return file contents or accept
// absolute flash addresses. The SD writer reports its own independent status.
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "api.h"
#include "drive.h"
#include "machine_if.h"
#include "sd_persist.h"

enum { SECTOR = 256, NAME_CAP = 10 };
typedef struct {
    char name[NAME_CAP];
    unsigned start, length;
    bool locked;
} entry_t;

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

// file=D.NAME optionally followed by &bytes=N for a record prefix.
static bool selection(const char *q, char name[NAME_CAP], unsigned *bytes) {
    if (!*q) return true;
    if (strncmp(q, "file=", 5)) return false;
    q += 5;
    unsigned n = 0;
    while (*q && *q != '&') {
        unsigned c = (unsigned char)*q++;
        if (c == '%') {
            int hi = hex_digit(*q);
            if (hi < 0) return false;
            int lo = hex_digit(q[1]);
            if (lo < 0) return false;
            c = hi * 16 + lo;
            q += 2;
        }
        if (n >= NAME_CAP - 1 || c < 33 || c > 126) return false;
        name[n++] = (char)c;
    }
    name[n] = 0;
    if (n < 3 || name[1] != '.') return false;
    if (!*q) return true;
    if (strncmp(q, "&bytes=", 7)) return false;
    q += 7;
    unsigned count = 0;
    while (*q) {
        if (*q < '0' || *q > '9' || count > 26214) return false;
        count = count * 10 + (*q++ - '0');
    }
    *bytes = count;
    return count && count <= 0x3ffff;
}

static bool entry(const uint8_t *disc, unsigned i, unsigned sectors, entry_t *e) {
    const uint8_t *m = disc + SECTOR + i;
    e->start = ((m[6] & 3u) << 8) | m[7];
    e->length = ((m[6] & 0x30u) << 12) | (m[5] << 8) | m[4];
    if (e->start < 2 || e->start > sectors ||
        e->length > (sectors - e->start) * SECTOR) return false;
    e->locked = (disc[i+7] & 128) != 0;
    e->name[0] = disc[i+7] & 127;
    e->name[1] = '.';
    unsigned n = 7;
    while (n && disc[i+n-1] == ' ') --n;
    if (!n) return false;
    memcpy(e->name + 2, disc + i, n);
    e->name[n+2] = 0;
    for (unsigned j = 0; j < n+2; ++j)
        if (e->name[j] < 33 || e->name[j] > 126) return false;
    return true;
}

// CRC-32/ISO-HDLC. Copy aligned bursts instead of uncached byte-at-a-time reads.
static uint32_t fingerprint(const uint8_t *src, unsigned len) {
    static const uint32_t table[16] = {
        0,0x1db71064,0x3b6e20c8,0x26d930ac,0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,
        0xedb88320,0xf00f9344,0xd6d6a3e8,0xcb61b38c,0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c
    };
    uint32_t crc = UINT32_MAX;
    while (len) {
        _Alignas(4) uint8_t block[64];
        unsigned n = len < sizeof block ? len : sizeof block;
        memcpy(block, src, n);
        for (unsigned j = 0; j < n; ++j) {
            crc ^= block[j];
            crc = (crc >> 4) ^ table[crc & 15];
            crc = (crc >> 4) ^ table[crc & 15];
        }
        src += n;
        len -= n;
    }
    return ~crc;
}

static const char *boolean(bool b) { return b ? "true" : "false"; }

void api_flash_save(api_req_t *r) {
    char wanted[NAME_CAP] = "";
    unsigned bytes = 0;
    if (!selection(*r->query ? r->query : r->args, wanted, &bytes)) {
        api_error(r, 400, "Use file=D.NAME optionally followed by &bytes=N");
        return;
    }
    drive_flash_view_t v = drive0_flash_view();
    const uint8_t *d = v.data;
    unsigned last = 0, sectors = 0;
    const char *state = v.state;
    entry_t selected = {0};
    unsigned matches = 0;
    if (d && v.size >= 2 * SECTOR) {
        last = d[261];
        sectors = ((d[262] & 3u) << 8) | d[263];
    }
    if (d) {
        bool ok = sectors >= 2 && sectors <= v.size / SECTOR && last % 8 == 0;
        for (unsigned i = 8; ok && i <= last; i += 8) {
            entry_t e;
            ok = entry(d, i, sectors, &e);
            if (ok && *wanted && !strcasecmp(wanted, e.name)) {
                selected = e;
                ++matches;
            }
        }
        if (!ok) state = "invalid_catalogue";
        else if (!*wanted) state = "catalogue";
        else if (!matches) state = "missing";
        else if (matches > 1) state = "duplicate";
        else if (bytes > selected.length) state = "short_file";
        else state = "found";
    }

    size_t cap = r->size;
    char *out = r->json ? r->out : api_buffer(&cap);
    size_t used = 0;
#define APPEND(...) do { \
    int n = snprintf(out + used, cap - used, __VA_ARGS__); \
    if (n < 0 || (size_t)n >= cap - used) { api_error(r, 500, "Reply too long"); return; } \
    used += (size_t)n; \
} while (0)
    char sd[160], title[32], quoted[2 * NAME_CAP + 4];
    sd_persist_json(sd, sizeof sd);
    api_json_str(title, sizeof title, drive0_builtin_title());
    APPEND("{\"machine\":\"%s\",\"source\":\"flash\",\"builtin\":%s,\"builtin_active\":%s,"
           "\"pending\":%s,\"commit_failed\":%s,\"commits\":%lu,\"state\":\"%s\"%s",
           machine_name(), title, boolean(v.active), boolean(v.pending),
           boolean(v.commit_failed), (unsigned long)v.commits, state, sd);
    if (!strcmp(state, "catalogue")) {
        APPEND(",\"files\":[");
        for (unsigned i = 8; i <= last; i += 8) {
            entry_t e;
            if (!entry(d, i, sectors, &e)) { api_error(r, 500, "Catalogue changed"); return; }
            api_json_str(quoted, sizeof quoted, e.name);
            APPEND("%s{\"name\":%s,\"size\":%u,\"locked\":%s}", i == 8 ? "" : ",",
                   quoted, e.length, boolean(e.locked));
        }
        APPEND("]");
    } else if (!strcmp(state, "found")) {
        if (!bytes) bytes = selected.length;
        uint32_t crc = fingerprint(d + selected.start * SECTOR, bytes);
        api_json_str(quoted, sizeof quoted, selected.name);
        APPEND(",\"file\":%s,\"size\":%u,\"checked_bytes\":%u,\"crc32\":\"%08lx\"",
               quoted, selected.length, bytes, (unsigned long)crc);
    }
    APPEND("}");
#undef APPEND
    if (!r->json) puts(out);
}

// A small status field for the existing web poll. No catalogue scan or extra HTTP requests.
const char *api_flash_state(void) {
    drive_flash_view_t v = drive0_flash_view();
    if (!v.active || !strcmp(v.state, "different_disc")) return "unavailable";
    if (v.busy) return "busy";
    if (v.commit_failed) return "failed";
    return v.pending ? "pending" : "idle";
}

void api_flash_flush(api_req_t *r) {
    if (*r->query || *r->args) {
        api_error(r, 400, "This command takes no arguments");
        return;
    }
    drive_flash_result_t result = drive0_flash_flush();
    switch (result) {
    case FLASH_INACTIVE:
        api_error(r, 409, "Flash saving is unavailable for this disc");
        return;
    case FLASH_BUSY:
        api_error(r, 409, "Disc write in progress. Try again when it finishes.");
        return;
    case FLASH_FAILED:
        api_error(r, 500, "Flash save failed. Keep power connected and retry.");
        return;
    case FLASH_SAVED:
    case FLASH_UNCHANGED:
        api_reply(r, 200, "{\"saved\":%s}", boolean(result == FLASH_SAVED));
        if (!r->json) printf("DISC %s\n", result == FLASH_SAVED ? "saved to flash" : "no changes");
        return;
    }
}
