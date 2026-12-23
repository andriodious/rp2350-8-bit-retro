// SPDX-License-Identifier: GPL-3.0-only
// Synthetic controller and HIDS events. No radio or persistent storage.
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "mouse_ble.h"
#include "arc_bt_memory.h"
#include "btstack_tlv.h"
#include "mouse_bond_store.h"
#include "mem.h"

uint32_t test_time;
static uint8_t ram[5 * 1024 * 1024];
static btstack_packet_handler_t on_hci, on_sm, on_hid;
static bd_addr_t target = {0xc1, 2, 3, 4, 5, 6};
static unsigned init_step, disconnects, cancels, queries, pairs, confirms, reports;
static unsigned up, down, last_error, last_disconnected;
static uint8_t encryption = 16, fail, expected_id = 2;
static bool supported = true;

// The simulated controller and flash contain only synthetic test values.
// Use distinctly different keys so key mix-ups are observable on restore.
static mouse_bond_t expected;
static bool persisted;
static unsigned restored, writes, generated;
static uint8_t methods = 0xff;
static irk_lookup_state_t identity;
static const uint32_t tag_er = 0x534d4552, tag_ir = 0x534d4952;

static void make_fixture(bool secure) {
    memcpy(expected.address, target, sizeof target);
    expected.address_type = BD_ADDR_TYPE_LE_RANDOM;
    expected.key_size = 16;
    expected.secure = secure;
    for (unsigned i = 0; i < 16; ++i) {
        expected.irk[i] = 0x10 + i;
        expected.ltk[i] = 0x30 + i;
        expected.er[i] = 0x50 + i;
        expected.ir[i] = 0x70 + i;
    }
    if (!secure) {
        expected.ediv = 0x1234;
        for (unsigned i = 0; i < 8; ++i) expected.rand[i] = 0xf0 + i;
    }
}
// Use the actual two-bank persistence code. Only the flash device is fake.
enum { SECTOR = 4096 };
static uint8_t flash[2 * SECTOR];
static FILE *image;
bool mem_flash_region(int region, uint32_t *offset, uint32_t *size) {
    assert(region == MEM_FLASH_BLE_A || region == MEM_FLASH_BLE_B);
    *offset = (region - MEM_FLASH_BLE_A) * SECTOR;
    *size = SECTOR;
    return true;
}
const uint8_t *mem_flash_ptr(uint32_t off) {
    assert(off < sizeof flash);
    return flash + off;
}
bool mem_flash_write_sector(uint32_t off, const void *data, uint32_t len) {
    assert((off == 0 || off == SECTOR) && len <= SECTOR);
    memset(flash + off, 0xff, SECTOR);
    memcpy(flash + off, data, len);
    if (image) {
        rewind(image);
        assert(fwrite(flash, 1, sizeof flash, image) == sizeof flash && !fflush(image));
    }
    writes++;
    return true;
}
static void commit(void) {
    assert(mouse_bond_pending());
    mouse_bond_flush();
    assert(!mouse_bond_error() && !mouse_bond_pending());
    persisted = mouse_bond_saved();
}
bool mouse_host_restore_ble(const bd_addr_t a, uint8_t t) {
    assert(persisted && !memcmp(a, target, sizeof target) && t == BD_ADDR_TYPE_LE_RANDOM);
    restored++;
    return true;
}
// Mirror the HCI_STATE_WORKING branch in SM. On a cold boot SM generates
// whichever local roots are missing before the peer has been selected.
static void simulate_sm_roots(void) {
    const btstack_tlv_t *tlv;
    void *ctx;
    btstack_tlv_get_instance(&tlv, &ctx);
    assert(tlv);
    uint8_t key[16] = {0};
    assert(tlv->get_tag(ctx, 100, key, sizeof key) == 0);
    for (unsigned i = 0; i < 2; ++i) {
        uint32_t tag = i ? tag_ir : tag_er;
        uint8_t *value = i ? expected.ir : expected.er;
        int n = tlv->get_tag(ctx, tag, key, sizeof key);
        if (!n) {
            assert(!persisted && !tlv->store_tag(ctx, tag, value, sizeof key));
            generated++;
        } else assert(n == 16 && !memcmp(value, key, sizeof key));
    }
    // Reject wrong tags, short buffers and all-zero replacement keys.
    uint8_t zero[16] = {0};
    assert(tlv->store_tag(ctx, 100, expected.ir, 16) != 0);
    assert(tlv->store_tag(ctx, tag_ir, expected.er, 15) != 0);
    assert(tlv->store_tag(ctx, tag_er, zero, 16) != 0);
    assert(!tlv->get_tag(ctx, tag_ir, key, 15));
    assert(tlv->get_tag(ctx, tag_er, key, 16) == 16 && !memcmp(expected.er, key, 16));
    assert(tlv->get_tag(ctx, tag_ir, key, 16) == 16 && !memcmp(expected.ir, key, 16));
    assert(!writes && !mouse_bond_pending());
}
static void simulate_peer_bond(void) {
    assert(!le_device_db_count());
    assert(le_device_db_add(expected.address_type, expected.address, expected.irk) == 0);
    le_device_db_encryption_set(0, expected.ediv, expected.rand, expected.ltk,
                                expected.key_size, expected.authenticated, expected.authorized, expected.secure);
    identity = IRK_LOOKUP_SUCCEEDED;
}
static void check_peer(void) {
    int type, size, auth, authorized, sc;
    uint8_t address[6], rand[8], ltk[16], irk[16];
    uint16_t ediv;
    assert(le_device_db_count() == 1);
    le_device_db_info(0, &type, address, irk);
    le_device_db_encryption_get(0, &ediv, rand, ltk, &size, &auth, &authorized, &sc);
    assert(type == expected.address_type && !memcmp(address, target, 6));
    assert(!memcmp(irk, expected.irk, 16) && !memcmp(ltk, expected.ltk, 16));
    assert(ediv == expected.ediv && !memcmp(rand, expected.rand, 8));
    assert(size == 16 && auth == expected.authenticated &&
           authorized == expected.authorized && sc == expected.secure);
}
static void check_forgotten(void) {
    assert(!le_device_db_count() && !mouse_ble_active());
    // BTstack remove only flags the entry unused. A peer without encryption
    // data must never inherit the previous mouse's key when slot 0 is reused.
    uint8_t zero[16] = {0}, ltk[16];
    assert(le_device_db_add(BD_ADDR_TYPE_LE_RANDOM, target, zero) == 0);
    le_device_db_encryption_get(0, NULL, NULL, ltk, NULL, NULL, NULL, NULL);
    assert(!memcmp(ltk, zero, 16));
    le_device_db_remove(0);
}

// Check registration and initialization order as well as the security policy.
uint8_t *board_psram(void) { return ram; }
void sm_init(void) {
    assert(++init_step == 1);
    le_device_db_init();
}
void sm_set_io_capabilities(io_capability_t c) { assert(c == IO_CAPABILITY_NO_INPUT_NO_OUTPUT); }
void sm_set_authentication_requirements(uint8_t req) { assert(req & SM_AUTHREQ_BONDING); }
void sm_set_accepted_stk_generation_methods(uint8_t n) { assert(n == 0 || n == SM_STK_GENERATION_METHOD_JUST_WORKS); methods = n; }
void sm_allow_ltk_reconstruction_without_le_device_db_entry(int enable) { assert(!enable); }
void sm_set_encryption_key_size_range(uint8_t lo, uint8_t hi) { assert(lo == 16 && hi == 16); }
void gatt_client_init(void) { assert(++init_step == 2); }
void att_server_init(const uint8_t *db, att_read_callback_t read, att_write_callback_t write){
    assert(++init_step == 3 && db && db[0]==ATT_DB_VERSION && !read && !write);
}
void hids_client_init(uint8_t *storage, uint16_t len) {
    assert(++init_step == 4);
    assert(storage == ram + ARC_BLE_OFFSET && len == ARC_BLE_BYTES && storage + len <= ram + sizeof ram);
}
void sm_add_event_handler(btstack_packet_callback_registration_t *h) { on_sm = h->callback; }
void hci_add_event_handler(btstack_packet_callback_registration_t *h) { on_hci = h->callback; }
static unsigned dials;
uint8_t gap_connect(const bd_addr_t a, bd_addr_type_t t) {
    assert(!memcmp(a, target, sizeof target) && t == BD_ADDR_TYPE_LE_RANDOM);
    ++dials;
    return fail;
}
uint8_t gap_connect_cancel(void) { cancels++; return 0; }
uint8_t gap_disconnect(hci_con_handle_t h) { disconnects++; last_disconnected = h; return 0; }
irk_lookup_state_t sm_identity_resolving_state(hci_con_handle_t h) { assert(h == 25); return identity; }
int sm_le_device_index(hci_con_handle_t h) {
    assert(h == 25);
    return identity == IRK_LOOKUP_SUCCEEDED && le_device_db_count() == 1 ? 0 : -1;
}
uint8_t gap_encryption_key_size(hci_con_handle_t h) { assert(h == 25); return encryption; }
void sm_request_pairing(hci_con_handle_t h) {
    assert(h == 25);
    if (persisted) {
        assert(!methods && identity == IRK_LOOKUP_SUCCEEDED);
        check_peer();
    } else assert(methods == SM_STK_GENERATION_METHOD_JUST_WORKS);
    pairs++;
}
void sm_just_works_confirm(hci_con_handle_t h) { assert(h == 25 && !persisted); confirms++; }
uint8_t hids_client_connect(hci_con_handle_t h, btstack_packet_handler_t callback,
                            hid_protocol_mode_t mode, uint16_t *cid) {
    assert(h == 25 && mode == HID_PROTOCOL_MODE_REPORT);
    on_hid = callback;
    *cid = 57;
    queries++;
    return fail;
}
const uint8_t *hids_client_descriptor_storage_get_descriptor_data(uint16_t cid, uint8_t i) {
    assert(cid == 57 && i == 0);
    return ram + ARC_BLE_OFFSET;
}
uint16_t hids_client_descriptor_storage_get_descriptor_len(uint16_t cid, uint8_t i) {
    assert(cid == 57 && i == 0);
    return 43;
}
bool mouse_ble_layout(const uint8_t *map, unsigned len) {
    assert(map == ram + ARC_BLE_OFFSET && len == 43);
    return supported;
}
void mouse_ble_link(bool live, unsigned error) {
    if (live) up++; else down++;
    last_error = error;
}
void mouse_ble_input(const uint8_t *b, unsigned len) {
    assert(len == 4 && b[0] == expected_id && b[1] == 3 && b[2] == 0x1f && b[3] == 0xf7);
    reports++;
}

#define SEND(handler, pkt) handler(HCI_EVENT_PACKET, 0, pkt, sizeof(pkt))
static uint8_t cc[36] = {HCI_EVENT_META_GAP, 34, GAP_SUBEVENT_LE_CONNECTION_COMPLETE,
                          0, 25, 0, HCI_ROLE_MASTER, 1, 6, 5, 4, 3, 2, 0xc1};
static uint8_t disc[] = {HCI_EVENT_DISCONNECTION_COMPLETE, 4, 0, 25, 0, 0x13};
static uint8_t smdone[] = {SM_EVENT_PAIRING_COMPLETE, 11, 25, 0, 1, 6, 5, 4, 3, 2, 0xc1, 0, 0};
static uint8_t serv[] = {HCI_EVENT_GATTSERVICE_META, 6, GATTSERVICE_SUBEVENT_HID_SERVICE_CONNECTED,
                         57, 0, 0, HID_PROTOCOL_MODE_REPORT, 1};
// hids_client.c prefixes each report with its Report Reference ID, even zero.
static uint8_t report[] = {HCI_EVENT_GATTSERVICE_META, 11, GATTSERVICE_SUBEVENT_HID_REPORT,
                           57, 0, 0, 2, 4, 0, 2, 3, 0x1f, 0xf7};

static uint8_t reencrypted[] = {SM_EVENT_REENCRYPTION_COMPLETE, 10, 25, 0, 1, 6, 5, 4, 3, 2, 0xc1, 0};
static uint8_t prompt[] = {SM_EVENT_JUST_WORKS_REQUEST, 10, 25, 0, 1, 6, 5, 4, 3, 2, 0xc1, 0};
static uint8_t pairing[] = {SM_EVENT_PAIRING_STARTED, 9, 25, 0, 1, 6, 5, 4, 3, 2, 0xc1};
static uint8_t resolved[] = {SM_EVENT_IDENTITY_RESOLVING_SUCCEEDED, 18, 25, 0, 1, 6, 5, 4, 3, 2, 0xc1,
                             1, 6, 5, 4, 3, 2, 0xc1, 0, 0};

static void boot(void) {
    mouse_ble_init();
    assert(on_hci && on_sm && !mouse_ble_active() && !mouse_ble_busy());
    assert(mouse_ble_connect(target, 1, false) == 409);
    uint8_t on[] = {BTSTACK_EVENT_STATE, 1, HCI_STATE_WORKING};
    simulate_sm_roots();
    SEND(on_hci, on);
    assert(generated == (persisted ? 0 : 2) && restored == (unsigned)persisted);
    assert(methods == 0);
    if (persisted) check_peer(); else assert(!le_device_db_count());
}

static void test_selection(void) {
    assert(mouse_ble_connect(target, 2, false) == 400);
    bd_addr_t empty = {0};
    assert(mouse_ble_connect(empty, 0, false) == 400);
    assert(mouse_ble_connect(target, 1, false) == 200 && mouse_ble_busy());
    assert(mouse_ble_connect(target, 1, false) == 409);

    cc[6] = HCI_ROLE_SLAVE; SEND(on_hci, cc); cc[6] = HCI_ROLE_MASTER;
    assert(!pairs);
    cc[7] = 0; SEND(on_hci, cc); cc[7] = 1;
    assert(!pairs && disconnects == 1);
    cc[13] = 9; SEND(on_hci, cc); cc[13] = target[0];
    assert(!pairs && disconnects == 2);
    SEND(on_hci, cc);
    assert(pairs == 1);
    prompt[2] = 26;
    SEND(on_sm, prompt);
    assert(!confirms);
    prompt[2] = 25; SEND(on_sm, prompt);
    assert(confirms == 1);
    smdone[2] = 42; SEND(on_sm, smdone); smdone[2] = 25;
    assert(!queries);
    simulate_peer_bond();
    SEND(on_sm, smdone);
    assert(queries == 1 && on_hid);
    SEND(on_hid, report);
    assert(!reports);
    serv[3] = 56; SEND(on_hid, serv); serv[3] = 57;
    assert(!up && !writes && !mouse_bond_pending());
    SEND(on_hid, serv);
    assert(!writes && mouse_bond_pending());
    commit();
    assert(writes == 1 && persisted);
    check_peer();
    assert(up == 1 && !mouse_ble_busy() && mouse_ble_active());
}

static void test_reports(void) {
    unsigned prior_disconnects = disconnects;
    for (unsigned i = 0; i < 12000; ++i) {
        test_time += 10;
        mouse_ble_frame();
        assert(mouse_ble_active() && disconnects == prior_disconnects);
    }
    report[3] = 56; SEND(on_hid, report); report[3] = 57;
    report[5] = 1; SEND(on_hid, report); report[5] = 0;
    report[7] = 32; SEND(on_hid, report); report[7] = 4;
    report[9] = 3; SEND(on_hid, report); report[9] = 2;
    for (unsigned i = 0; i < sizeof report; i++)
        on_hid(HCI_EVENT_GATTSERVICE_META, 57, report, i);
    assert(!reports);
    on_hid(HCI_EVENT_GATTSERVICE_META, 57, report, sizeof report);
    assert(reports == 1);
    expected_id = report[6] = report[9] = 0;
    on_hid(HCI_EVENT_GATTSERVICE_META, 57, report, sizeof report);
    assert(reports == 2);
    disc[3] = 17; SEND(on_hci, disc); disc[3] = 25;
    assert(!down);
    SEND(on_hci, disc);
    assert(down == 1 && !mouse_ble_active() && last_error == 0x13);
    SEND(on_hid, report);
    assert(reports == 2);
}

// sm_request_pairing is also BTstack's entry point to re-encryption. It must
// run once only and with fresh pairing disabled when a saved peer is used.
static void reconnect(bool asynchronous) {
    unsigned before = pairs;
    identity = asynchronous ? IRK_LOOKUP_STARTED : IRK_LOOKUP_SUCCEEDED;
    assert(mouse_ble_connect(target, 1, false) == 200 && !methods);
    SEND(on_hci, cc);
    if (asynchronous) {
        mouse_ble_frame();
        assert(pairs == before);
        identity = IRK_LOOKUP_SUCCEEDED;
        SEND(on_sm, resolved);
    }
    mouse_ble_frame();
    assert(pairs == before + 1 && !methods);
    SEND(on_sm, resolved);
    mouse_ble_frame();
    assert(pairs == before + 1);
}

static void test_reconnect(bool asynchronous) {
    unsigned q = queries, u = up, w = writes, c = confirms;
    reconnect(asynchronous);
    assert(queries == q && up == u);
    SEND(on_sm, reencrypted);
    assert(queries == q + 1);
    SEND(on_hid, serv);
    assert(up == u + 1 && mouse_ble_active() && !mouse_ble_busy());
    assert(!methods && confirms == c && writes == w && !mouse_bond_pending());
    check_peer();
}

static void test_forget(void) {
    unsigned before = down;
    mouse_ble_forget();
    assert(down == before + 1);
    SEND(on_hci, disc);
    assert(down == before + 1 && mouse_bond_pending());
    check_forgotten();
    commit();
    assert(!mouse_bond_saved());
}

static void test_timeout(bool remembered, bool probe, unsigned duration) {
    unsigned c = cancels, d = down, before = pairs;
    test_time = 0xfffffff0;
    assert(mouse_ble_connect(target, 1, probe) == 200);
    test_time += duration - 1;
    mouse_ble_frame();
    assert(cancels == c);
    test_time++;
    mouse_ble_frame();
    assert(cancels == c + 1 && down == d + 1 && last_error == 255);
    SEND(on_hci, cc);
    assert(pairs == before && last_disconnected == 25);
    SEND(on_hci, disc);
    assert(!mouse_ble_active());
    if (remembered) check_peer();
}

static void test_cancellation(void) {
    test_timeout(false,true,15000);
    unsigned d = down, c = cancels;
    fail = 17;
    assert(mouse_ble_connect(target, 1, false) == 500 && !mouse_ble_active() && down == d + 1 && last_error == 17);
    fail = 0;
    assert(mouse_ble_connect(target, 1, false) == 200);
    mouse_ble_disconnect();
    assert(cancels == c + 1 && down == d + 2);
    cc[3] = 2; SEND(on_hci, cc); cc[3] = 0;
    assert(!mouse_ble_active());
}

static void test_unusable_peer(void) {
    // An unsupported HID can successfully exchange keys, but must not be saved.
    assert(mouse_ble_connect(target, 1, false) == 200);
    SEND(on_hci, cc);
    simulate_peer_bond();
    SEND(on_sm, smdone);
    assert(queries == 1 && !writes);
    supported = false;
    SEND(on_hid, serv);
    assert(last_error == 254 && !up && !writes);
    SEND(on_hci, disc);
    assert(!mouse_bond_pending() && !mouse_bond_saved());
    mouse_ble_forget();
    check_forgotten();
}

static void test_refused_repair(void) {
    // No other peer or changed address type may displace the remembered one.
    const bd_addr_t other = {0xc1, 5, 4, 3, 2, 1};
    assert(mouse_ble_connect(target, 0, false) == 409 && mouse_ble_connect(other, 1, false) == 409);
    identity = IRK_LOOKUP_FAILED;
    assert(mouse_ble_connect(target, 1, false) == 200);
    SEND(on_hci, cc);
    mouse_ble_frame();
    assert(last_error == MOUSE_BOND_LOST && !pairs && !confirms);
    SEND(on_hci, disc);
    check_peer();

    // A missing key must never turn an automatic reconnect into pairing.
    reconnect(false);
    reencrypted[11] = ERROR_CODE_PIN_OR_KEY_MISSING;
    SEND(on_sm, reencrypted);
    reencrypted[11] = 0;
    assert(last_error == MOUSE_BOND_LOST);
    SEND(on_hci, disc);
    check_peer();

    reconnect(false);
    SEND(on_sm, pairing);
    SEND(on_sm, prompt);
    assert(last_error == MOUSE_BOND_LOST && !confirms);
    SEND(on_hci, disc);

    reconnect(false);
    SEND(on_sm, prompt);
    assert(last_error == MOUSE_BOND_LOST && !confirms);
    SEND(on_hci, disc);
    reconnect(false);
    SEND(on_sm, smdone);
    assert(last_error == MOUSE_BOND_LOST && !confirms);
    SEND(on_hci, disc);
    reconnect(true);
    encryption = 0;
    SEND(on_sm, reencrypted);
    assert(last_error != 0);
    SEND(on_hci, disc);
    encryption = 16;
    assert(!queries && !up && !writes && !mouse_bond_pending());
    check_peer();
}

static void test_session_only(void) {
    // Non-bonding mice and untrustworthy direct-dial targets remain usable
    // in the live session but must never become automatic boot targets.
    for (unsigned i = 0; i < 5; ++i) {
        make_fixture(true);
        if (i == 1) expected.address[5] ^= 1; // different identity distributed by SM
        if (i == 2) memset(expected.ltk, 0, 16);
        if (i == 3) expected.key_size = 12;
        if (i == 4) target[0] = expected.address[0] = cc[13] = 0x41; // private
        identity = IRK_LOOKUP_FAILED;
        assert(mouse_ble_connect(target, 1, false) == 200);
        SEND(on_hci, cc);
        if (i != 0) simulate_peer_bond();
        SEND(on_sm, smdone);
        SEND(on_hid, serv);
        assert(up == i + 1 && !mouse_bond_pending() && !writes && !mouse_bond_saved());
        mouse_ble_forget();
        SEND(on_hci, disc);
        check_forgotten();
    }
}

static void test_warm_repair(void) {
    for (unsigned i=0;i<1852;i++) test_timeout(true,true,i%5 ? 300 : 750);
    mouse_ble_forget();
    commit();
    check_forgotten();
    assert(!persisted);
    target[5] = cc[8] = expected.address[5] = 7;
    identity = IRK_LOOKUP_FAILED;
    unsigned errors=0;
    for (unsigned i=0;i<4;i++) {
        assert(mouse_ble_connect(target,1,false)==200);
        SEND(on_hci,cc);
        SEND(on_sm,pairing);
        unsigned d=down, g=disconnects;
        // The SDK emits a synthetic 0x13 before the actual HCI reason.
        smdone[11]=0x13;
        disc[5]=i%2 ? 0x13 : 0x08;
        if (i<2) SEND(on_sm,smdone);
        SEND(on_hci,disc);
        if (i>=2) SEND(on_sm,smdone);
        assert(down==d+1 && !mouse_ble_active() && !mouse_bond_pending());
#if PRESTO_USB_LAB
        extern uint8_t lab_sm_status, lab_hci_reason, lab_down_phase;
        assert(lab_sm_status==(i<2?0x13:0) && lab_hci_reason==disc[5] && lab_down_phase==2);
#endif
        printf("SM %s, controller %u, reported %u, redundant disconnects %u\n",
               i<2?"first":"last",disc[5],last_error,disconnects-g);
        if(last_error!=disc[5] || disconnects!=g) errors++;
    }
    smdone[11]=0;
    assert(mouse_ble_connect(target,1,false)==200);
    SEND(on_hci,cc);
    SEND(on_sm,pairing);
    SEND(on_sm,prompt);
    simulate_peer_bond();
    SEND(on_sm,smdone);
    SEND(on_hid,serv);
    assert(up==1 && mouse_bond_pending());
    commit();check_peer();
    SEND(on_hci,disc);
    test_reconnect(true);
    SEND(on_hci,disc);
    reconnect(false);
    unsigned d=down, g=disconnects;
    reencrypted[11]=0x13;
    SEND(on_sm,reencrypted);
    disc[5]=8;
    SEND(on_hci,disc);
    assert(down==d+1 && disconnects==g && last_error==8);
    check_peer();
    reconnect(false);
    SEND(on_sm,reencrypted);
    test_time+=30001;
    mouse_ble_frame();
    assert(disconnects==g+1 && last_error==255);
    SEND(on_hci,disc);
    check_peer();
    printf("Warm repair and reconnect passed, %u teardown errors\n",errors);
    fflush(stdout);
    assert(!errors);
}

static void test_retry(void) {
    uint8_t power[] = {BTSTACK_EVENT_STATE, 1, 0};
    cc[3] = 0x3e;
    for (unsigned i = 0; i < 4; ++i) {
        assert(mouse_ble_connect(target,1,false)==200);
        SEND(on_hci,cc);
        unsigned before=dials;
        assert(mouse_ble_busy() && !methods);
        if (!i) mouse_ble_disconnect();
        if (i==1) mouse_ble_forget();
        if (i==2) { power[2]=0; SEND(on_hci,power); }
        if (i==3) fail=17;
        test_time+=2000;
        mouse_ble_frame();
        assert(!mouse_ble_active() && !cancels && dials==before+(i==3));
        fail=0;
        power[2]=HCI_STATE_WORKING;
        SEND(on_hci,power);
    }
    unsigned start=dials;
    assert(mouse_ble_connect(target,1,false)==200);
    for (unsigned i=0;i<3;i++) {
        SEND(on_hci,cc);
        test_time+=2000;
        mouse_ble_frame();
    }
    assert(!mouse_ble_active() && last_error==0x3e && dials==start+3);
    cc[3]=0;
    test_time=0xfffffff0;
    disc[5]=0x3e;
    unsigned losses=down;
    start=dials;
    assert(mouse_ble_connect(target,1,false)==200);
    for (unsigned i=0;i<2;i++) {
        SEND(on_hci,cc);
        SEND(on_sm,pairing);
        smdone[11]=0x13;
        SEND(on_sm,smdone);
        SEND(on_hci,disc);
        assert(mouse_ble_busy() && !methods && down==losses && !mouse_bond_pending());
        assert(mouse_ble_connect(target,1,false)==409);
        test_time+=i ? 1499 : 499;
        mouse_ble_frame();
        assert(dials==start+i+1);
        ++test_time;
        mouse_ble_frame();
        assert(dials==start+i+2);
    }
    smdone[11]=0;
    SEND(on_hci,cc);
    SEND(on_sm,pairing);
    SEND(on_sm,prompt);
    simulate_peer_bond();
    SEND(on_sm,smdone);
    SEND(on_hid,serv);
    assert(up==1 && mouse_bond_pending() && down==losses);
    commit();
    check_peer();
    SEND(on_hci,disc);
    assert(!mouse_ble_active());
    assert(mouse_ble_connect(target,1,true)==200);
    cc[3]=0x3e;
    SEND(on_hci,cc);
    assert(!mouse_ble_active() && last_error==0x3e);
}

int main(int argc, char **argv) {
    assert(argc == 2 || argc == 3);
    const char *scenario = argv[1];
    persisted = !strcmp(scenario,"warm") || !strcmp(scenario, "legacy") || !strcmp(scenario, "secure");
    make_fixture(strcmp(scenario, "legacy") != 0);
    memset(flash, 0xff, sizeof flash);
    if (argc == 3) {
        bool first = !strcmp(scenario, "save");
        persisted = !strcmp(scenario, "resume");
        image = fopen(argv[2], first ? "wbx" : "r+b");
        assert(image);
        if (!first) assert(fread(flash, 1, sizeof flash, image) == sizeof flash);
        boot();
        if (first) {
            test_selection();
            test_reports();
        } else if (persisted) {
            test_reconnect(true);
            SEND(on_hci, disc);
            test_reconnect(false);
            assert(!writes && !confirms && !mouse_bond_pending());
            test_forget();
            assert(writes == 2);
        } else {
            assert(!strcmp(scenario, "forgotten") && !mouse_bond_saved());
            assert(!restored && !writes && !mouse_bond_pending() && !le_device_db_count());
        }
        assert(!fclose(image));
        printf("BLE simulated cold boot passed (%s, sector writes = %u).\n",
               persisted ? "pair and save" : writes ? "reconnect twice = 0 writes, then Forget" : "forgotten", writes);
        return 0;
    }
    if (persisted) {
        assert(!mouse_bond_init(NULL));
        mouse_bond_stage(&expected);
        commit();
        assert(persisted);
        writes = 0;
    }
    boot();
    if (!strcmp(scenario,"retry")) test_retry(); else if (!strcmp(scenario,"warm")) { test_warm_repair(); } else if (!strcmp(scenario, "fresh")) {
        test_selection();
        test_reports();
        test_reconnect(false);
        test_forget();
        test_cancellation();
    } else if (!strcmp(scenario, "secure")) {
        test_timeout(true,false,3000);
        for (unsigned i=0; i<20; ++i)
            test_timeout(true,true,i%5 ? 300 : 750);
        test_reconnect(true);
        encryption = 0;
        SEND(on_hid, report);
        assert(!reports && last_error == ERROR_CODE_AUTHENTICATION_FAILURE);
        SEND(on_hci, disc);
        encryption = 16;
        test_reconnect(false);
        test_forget();
    } else if (!strcmp(scenario, "legacy")) {
        test_refused_repair();
    } else if (!strcmp(scenario, "session")) {
        test_session_only();
    } else {
        assert(!strcmp(scenario, "rejected"));
        test_unusable_peer();
    }
    printf("BLE mouse SM, HIDS and persistence checks passed (%s).\n", scenario);
}
