#include <assert.h>
#include <stdio.h>
#include <stdarg.h>
#include "api.h"
#include "drive.c"
#include "router.inc"

enum { CAP = 800 * 256, DATA = 4096 };
static _Alignas(4) uint8_t flash[DATA + CAP], disc[CAP], staging[DRIVE_IMAGE_MAX], golden[CAP];
static unsigned writes, calls, failures, flash_writes;
static bool corrupt_header, nested_import, fail_write, fail_read, corrupt_write, fail_header;
const char *machine_name(void) {
#if MACHINE_BEEB
    return "beeb";
#else
    return "master";
#endif
}
void sd_persist_frame(void) { calls++; }
void sd_persist_detach(void) { calls++; }
bool sd_persist_sync(void) { calls++; return true; }
void machine_drive_load(const uint8_t *img, uint32_t n, bool dsd, bool boot) {
    (void)boot; assert(!dsd && n <= CAP); calls++;
    memset(disc, 0, CAP); memcpy(disc, img, n);
}
uint32_t machine_drive_writes(void) { return writes; }
bool machine_drive_sector(int t, int s, uint8_t *out) {
    calls++; memcpy(out, disc + (t * 10 + s) * 256, 256); return true;
}
int machine_sd_sector(int t, int s, uint8_t *out) {
    return fail_read ? -1 : machine_drive_sector(t, s, out);
}
void machine_drive_clean(void) { calls++; }
bool mem_flash_region(int region, uint32_t *off, uint32_t *len) {
    *off = region == MEM_FLASH_SAVE_HEAD ? 0 : DATA;
    *len = *off ? CAP : DATA;
    return true;
}
const uint8_t *mem_flash_ptr(uint32_t off) {
    assert(off == 0 || off == DATA);
    return flash + off;
}
bool mem_flash_write_sector(uint32_t off, const void *src, uint32_t len) {
    if (nested_import) {
        nested_import = false;
        const char *reason = NULL;
        assert(!drive0_import(512, &reason) && !strcmp(reason, "save busy"));
        assert(drive0_flash_flush() == FLASH_BUSY);
    }
    flash_writes++; assert(off <= CAP && len <= DATA);
    if (fail_write || (fail_header && !off)) { failures++; return false; }
    memset(flash + off, 255, DATA);
    if (src) memcpy(flash + off, src, len);
    if (corrupt_write) flash[off] ^= 1;
    if (corrupt_header && !off) flash[sizeof(save_head_t)-1] ^= 1;
    return true;
}
void sd_persist_json(char *out,uint32_t len) {
    snprintf(out,len,",\"sd_save\":{\"enabled\":%s}",drive0_name()?"true":"false");
}
static void request(const char *label, const char *query, int status) {
    const api_cmd_t *cmd = api_find_http("/api/flash-save", false);
    assert(cmd && !api_find_http("/api/flash-save", true));
    uint32_t old = fnv(flash, sizeof flash), count = calls, programs = flash_writes;
    uint32_t last = s_last_writes, age = s_since_commit, quiet = s_quiet;
    bool pending = s_pending, committed = s_committed;
    char buf[8192];
    api_req_t r = {.query=query, .json=true, .out=buf, .size=sizeof buf};
    for (int i=0; i<100; i++) {
        api_run(cmd, &r);
        assert(r.code == status && r.out[0] == '{');
    }
    assert(calls == count && flash_writes == programs && fnv(flash, sizeof flash) == old);
    assert(last == s_last_writes && age == s_since_commit && quiet == s_quiet);
    assert(pending == s_pending && committed == s_committed);
    printf("%s %s\n", label, buf);
}
static void poll_save(const char *label) {
    request(label, "file=E.JAMESON", 200);
}
static unsigned read_image(const char *path, uint8_t *dest) {
    FILE *f = fopen(path,"rb"); assert(f);
    unsigned n = fread(dest,1,CAP,f); assert(n && fgetc(f)==EOF);
    fclose(f); return n;
}
static void flush(int code, const char *args, const char *query, bool changed) {
    const char *path = "/api/flash-save/flush";
    const api_cmd_t *cmd = api_find_http(path, true);
    assert(cmd && !api_find_http(path, false) && cmd == api_find("flash-flush"));
    char buf[160];
    unsigned before = flash_writes;
    api_req_t r = {.json=true, .out=buf, .size=sizeof buf, .args=args, .query=query};
    api_run(cmd, &r);
    assert(r.code == code);
    if (code == 200) assert(!strcmp(buf, changed ? "{\"saved\":true}" : "{\"saved\":false}"));
    else assert(strstr(buf, "\"error\""));
    if (code != 500) assert(changed == (flash_writes > before));
}

static void test_flush(unsigned pos) {
    flush(200, "", "", false);
    assert(!strcmp(api_flash_state(), "idle"));
    unsigned commits = s_flash_commits;
    uint8_t *stored = flash + DATA + pos;
    disc[pos] ^= 1; ++writes;
    assert(!strcmp(api_flash_state(), "busy"));
    flush(409, "", "", false);  // even before the first frame observes the write
    for (int i=0; i<=50; ++i) drive0_frame();
    assert(!strcmp(api_flash_state(), "pending"));
    // The old save is due precisely as a second write begins.
    s_since_commit = SAVE_EVERY - 1;
    disc[pos] ^= 2; ++writes;
    for (int i=0; i<50; ++i) drive0_frame();
    assert(s_flash_commits == commits && *stored != disc[pos]);
    flush(409, "", "", false);
    drive0_frame();
    ++commits;
    assert(s_flash_commits == commits && *stored == disc[pos]);
    disc[pos] ^= 4; ++writes;
    for (int i=0; i<=50; ++i) drive0_frame();
    flush(400, "restore", "", false);
    flush(400, "", "file=E.JAMESON", false);
    flash[4] ^= 1;
    assert(!strcmp(api_flash_state(), "unavailable"));
    flush(409, "", "", false);
    flash[4] ^= 1;
    fail_read=true; flush(500, "", "", false); fail_read=false;
    fail_write=true; flush(500, "", "", false); fail_write=false;
    corrupt_write=true; flush(500, "", "", false); corrupt_write=false;
    assert(!strcmp(api_flash_state(), "failed") && s_flash_commits == commits);
    flush(200, "", "", true);
    ++commits;
    assert(s_flash_commits == commits && !memcmp(flash+DATA, disc, CAP));
    assert(!strcmp(api_flash_state(), "idle"));
    flush(200, "", "", false);
    ++writes; // identical data should never cost another erase
    for (int i=0; i<=50; ++i) drive0_frame();
    flush(200, "", "", false);
    assert(s_flash_commits == commits);
    puts("PASS flash flush");
}

int main(int argc, char **argv) {
    assert(argc == 4);
    unsigned n = read_image(argv[1], golden);
    drive0_init(NULL,0,staging); poll_save("unsupported"); flush(409, "", "", false);
    drive0_init(golden,n,staging); poll_save("empty");
    read_image(argv[2],disc);
    ++writes; poll_save("before_frame");
    drive0_frame();
    for (int i=0; i<49; i++) drive0_frame();
    poll_save("quiet");
    drive0_frame(); poll_save("first");
    unsigned pos = 256 * (disc[263+8] + ((disc[262+8]&3)<<8));
    assert(pos < CAP && !memcmp(disc+8,"JAMESON",7));
    assert(read_image(argv[3], staging) == 256);
    memcpy(disc+pos,staging,256);
    ++writes;
    for (unsigned i=1;i<SAVE_EVERY;i++) drive0_frame();
    poll_save("waiting");
    drive0_frame(); poll_save("hour");
    uint8_t *d = flash+DATA;
    request("listing", "", 200);
    request("prefix","file=%45.jameson&bytes=76",200);
    request("over","file=E.JAMESON&bytes=257",200);
    request("bad","file=E.%",400);
    request("nul","file=E.A%00",400);
    request("large","file=E.JAMESON&bytes=4294967372",400);
    request("long","file=E.JAMESONS",400);
    request("no","offset=42",400);
    d[15] = 'e'|128; d[8]='j'; poll_save("locked");
    d[15] = '$'; poll_save("missing");
    memcpy(d,disc,CAP); memcpy(d+16,d+8,8); poll_save("duplicate");
    memcpy(d,disc,CAP); d[261]=255; poll_save("catalogue");
    memcpy(d,disc,CAP); d[262]=3; d[263]=255; poll_save("size");
    memcpy(d,disc,CAP); d[270]=3; d[271]=255; poll_save("bounds");
    memcpy(d,disc,CAP); d[269]=0; poll_save("short");
    memcpy(d,disc,CAP); d[pos+74]^=1; poll_save("chk2");
    memcpy(d,disc,CAP); d[pos+75]^=1; poll_save("chk");
    memcpy(d,disc,CAP); d[pos+9]^=1; poll_save("corrupt");
    // Unrelated DFS disc with 31 files, high sector numbers and escaped names.
    memset(d,0,CAP);
    d[261]=248; d[262]=3; d[263]=32;
    for (unsigned i=1; i<=31; ++i) {
        char name[9]; snprintf(name,sizeof name,"SLOT%03u$",i);
        memcpy(d+i*8,name,8);
        d[i*8+260]=9; d[i*8+262]=2; d[i*8+263]=i;
        memcpy(d+256*(512+i),"123456789",9);
    }
    d[15]|=128; d[16]='"'; d[17]=92;
    request("full","",200);
    request("slot","file=%24.SLOT001",200);
    request("escaped","file=$.%22%5COT002",200);
    d[268]=0; request("zero","file=$.SLOT001",200);
    d[268]=1; d[270]=0x10; d[271]=3;
    request("wide","file=$.SLOT001",200);
    d[270]=0x33; request("range","file=$.SLOT001",200);
    memcpy(d,disc,CAP); flash[4]^=1; poll_save("foreign"); flash[4]^=1;
    ++writes; disc[pos]^=1; fail_write=true; drive0_sync();
    assert(failures==1); poll_save("failed");
    fail_write=false; disc[pos]^=1; ++writes; drive0_sync(); poll_save("recovered");
    assert(drive0_insert("other.ssd",512,false)); ++writes; poll_save("other"); flush(409, "", "", false);
    drive0_eject();
    test_flush(pos);
    memset(flash, 255, DATA);
    ++writes;
    for (int i=0; i<=50; ++i) drive0_frame();
    fail_header=true;
    flush(500, "", "", false);
    assert(s_commit_failed && !save_head());
    fail_header=false;
    flush(200, "", "", true);
    assert(save_head() && !memcmp(flash+DATA, disc, CAP));

    const char *why=NULL;
    memcpy(staging,golden,n);
    staging[512] = disc[512] ^ 1;
    uint8_t live = disc[512];
    bool *faults[] = { &fail_write, &corrupt_write, &fail_header, &corrupt_header };
    for (unsigned i=0; i<4; ++i) {
        *faults[i] = true;
        why = NULL;
        assert(!drive0_import(n,&why) && why && !s_sector_busy);
        assert(disc[512] == live); // failed import must not boot the newly written image
        *faults[i] = false;
    }
    for (int i=0;i<100;i++){
        memcpy(staging,golden,n);
        unsigned pos=512+((unsigned)i*4099%(n-512));
        staging[pos]^=0x73;
        nested_import = true;
        assert(drive0_import(n,&why) && !nested_import);
        assert(!memcmp(flash+DATA, staging, n) && !memcmp(disc, staging, n));
        disc[pos]^=0x59;
        ++writes;
        for(int j=0;j<=50;j++) drive0_frame();
        if (drive0_flash_view().pending) {
            nested_import = true;
            flush(200,"","",true);
            assert(!nested_import);
        }
        assert(!s_commit_failed && !memcmp(flash+DATA,disc,CAP));
    }
    puts("PASS alternating import and save 100");
}
