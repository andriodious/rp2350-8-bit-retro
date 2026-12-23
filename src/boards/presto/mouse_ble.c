// SPDX-License-Identifier: GPL-3.0-only
// A3000 Bluetooth LE central. The caller validates the discovery selection.
// Keep all state transitions on the existing BTstack polling core.
#include "mouse_ble.h"
#if MACHINE_A3000
#include "arc_bt_memory.h"
#include "mouse_gap.inc"
#define BLE_MAP (board_psram() + ARC_BLE_OFFSET)
#elif PRESTO_MOUSE_POOL
#include "mouse_pool.h"
#define BLE_MAP (mouse_pool()+MOUSE_HID_SIZE+MOUSE_SCAN_SIZE)
#define ARC_BLE_BYTES MOUSE_MAP_SIZE
#else
enum { ARC_BLE_BYTES=4096 };
static uint8_t report_map_buffer[ARC_BLE_BYTES];
#define BLE_MAP report_map_buffer
#endif
#include "btstack_tlv.h"
#include "mouse_bond_store.h"
#include "pico/time.h"
#include <string.h>

#if defined(NVM_NUM_DEVICE_DB_ENTRIES) || MAX_NR_LE_DEVICE_DB_ENTRIES != 1
#error "The mouse uses one live BTstack LE entry"
#endif

enum phase { IDLE, DIALING, SECURING, DISCOVERING, LIVE, CLOSING, RETRY_WAIT };
static enum phase phase;
static uint8_t probe_index, pair_retries;
#if PRESTO_USB_LAB
static unsigned timeout_phase;
// Last security exchange and disconnection. Never record keys or peer identity.
uint8_t lab_sm_event, lab_sm_status, lab_sm_reason, lab_hci_reason, lab_down_phase;
unsigned lab_pair_retries(void){return pair_retries;}
unsigned lab_ble_phase(void){return phase;}
unsigned lab_ble_timeout(void){return timeout_phase;}
#endif
static bd_addr_t peer;
static uint8_t peer_type, service;
static hci_con_handle_t link_handle = HCI_CON_HANDLE_INVALID;
static uint16_t hids_cid;
static uint32_t deadline;
static bool forget_pending, powered, trusted, security_requested;
// BTstack obtains these two root keys via TLV when the controller powers up.
// Keep generated keys in RAM until an explicitly selected HID mouse works.
enum { SMER = 0x534d4552u, SMIR = 0x534d4952u };
static uint8_t er[16], ir[16];
static uint8_t *root_key(uint32_t tag) {
    return tag == SMER ? er : tag == SMIR ? ir : NULL;
}
static bool missing(const uint8_t *key) {
    static const uint8_t empty[16];
    return !memcmp(key, empty, 16);
}
static int get_root(void *ctx, uint32_t tag, uint8_t *dest, uint32_t size) {
    (void)ctx;
    const uint8_t *key = root_key(tag);
    if (!key || missing(key)) return 0;
    if (!dest) return 16;
    if (size < 16) return 0;
    memcpy(dest, key, 16);
    return 16;
}
static int set_root(void *ctx, uint32_t tag, const uint8_t *src, uint32_t size) {
    (void)ctx;
    uint8_t *key = root_key(tag);
    if (!key || size != 16 || !src || missing(src)) return 1;
    memcpy(key, src, 16);
    return 0;
}
static void delete_root(void *ctx, uint32_t tag) {
    (void)ctx;
    uint8_t *key = root_key(tag);
    if (key) memset(key, 0, 16);
}
static const btstack_tlv_t local_roots = {get_root, set_root, delete_root};

static void clear_entry(void) {
    // The SDK's remove marks a slot free without clearing the previous LTK.
    uint8_t zero[16] = {0};
    le_device_db_encryption_set(0, 0, zero, zero, 0, 0, 0, 0);
    le_device_db_remove(0);
}

static void remember_valid_mouse(void) {
    // Keep non-bonding devices usable for this session. A rotating private
    // address is not a durable target for a direct connection.
    if (sm_le_device_index(link_handle) != 0 || missing(er) || missing(ir)) return;
    mouse_bond_t b = {0};
    int type, size, auth, authorized, secure;
    le_device_db_info(0, &type, b.address, b.irk);
    if (type != peer_type || memcmp(b.address, peer, 6) ||
        (type == BD_ADDR_TYPE_LE_RANDOM && (peer[0] & 0xc0) != 0xc0)) return;
    le_device_db_encryption_get(0, &b.ediv, b.rand, b.ltk, &size, &auth, &authorized, &secure);
    if (size != 16 || missing(b.ltk)) return;
    b.address_type = type;
    b.key_size = size;
    b.authenticated = auth;
    b.authorized = authorized;
    b.secure = secure;
    memcpy(b.er, er, sizeof er);
    memcpy(b.ir, ir, sizeof ir);
    mouse_bond_stage(&b);
}
static btstack_packet_callback_registration_t hci_reg, sm_reg;

static uint32_t now(void) { return to_ms_since_boot(get_absolute_time()); }
bool mouse_ble_active(void) { return phase != IDLE; }
bool mouse_ble_busy(void) { return phase != IDLE && phase != LIVE; }

static void closed(unsigned error) {
    bool notify = phase != CLOSING && phase != IDLE;
    phase = IDLE;
    link_handle = HCI_CON_HANDLE_INVALID;
    hids_cid = 0;
    sm_set_accepted_stk_generation_methods(0);
    if (forget_pending || !trusted) clear_entry();
    forget_pending = false;
    if (notify) mouse_ble_link(false, error);
}

// Only the controller can establish that the link failed to establish
// (0x3E). Never retry SM rejection, a bonded reconnect or a live link loss.
// Keep the selected peer and radio ownership until the next frame deadline.
static void controller_closed(unsigned reason) {
    if (reason == 0x3e && !trusted && (phase == DIALING || phase == SECURING)
        && pair_retries < 2) {
        link_handle = HCI_CON_HANDLE_INVALID;
        sm_set_accepted_stk_generation_methods(0);
        clear_entry();
        phase = RETRY_WAIT;
        deadline = now() + (pair_retries ? 1500 : 500);
        return;
    }
    closed(reason);
}

// Drop held buttons immediately. Retain ownership until the adapter confirms
// cancellation or disconnection. Both calls may emit an event synchronously.
static void stop(unsigned error) {
    if (phase == IDLE || phase == CLOSING) return;
    if (phase == RETRY_WAIT) { closed(error); return; }
    phase = CLOSING;
    deadline = now() + 5000;
    mouse_ble_link(false, error);
    if (link_handle == HCI_CON_HANDLE_INVALID) gap_connect_cancel();
    else gap_disconnect(link_handle);
}

void mouse_ble_disconnect(void) { stop(0); }

void mouse_ble_forget(void) {
    mouse_bond_stage(NULL);
    trusted = false;
    if (phase == IDLE) clear_entry();
    else {
        forget_pending = true;
        stop(0);
    }
}

static int dial(bool probe) {
    if (!trusted) clear_entry();
    sm_set_accepted_stk_generation_methods(trusted ? 0 : SM_STK_GENERATION_METHOD_JUST_WORKS);
#if PRESTO_USB_LAB
    lab_sm_event = lab_sm_status = lab_sm_reason = 0;
#endif
    security_requested = false;
    phase = DIALING;
    // Don't block a keyboard or joystick for 15 s while a saved mouse sleeps.
    // Keep a long first window after sleep and one in five thereafter
    // for slower advertisers. Only shorten the pre-link phase.
    unsigned dial_ms = trusted ? 3000 : 15000;
    if (trusted && probe) {
        dial_ms = probe_index ? 300 : 750;
        if (++probe_index == 5) probe_index = 0;
    } else probe_index = 0;
    deadline = now() + dial_ms;
    uint8_t status = gap_connect(peer, (bd_addr_type_t)peer_type);
    if (status) {
        closed(status);
        return 500;
    }
    return 200;
}

int mouse_ble_connect(const bd_addr_t address, uint8_t type, bool probe) {
    static const bd_addr_t zero;
    if (!powered || phase != IDLE) return 409;
    if (type > BD_ADDR_TYPE_LE_RANDOM || !memcmp(address, zero, sizeof zero)) return 400;
    if (trusted && (type != peer_type || memcmp(peer, address, 6))) return 409;
    memcpy(peer, address, sizeof peer);
    peer_type = type;
    pair_retries = 0;
    return dial(probe);
}

static bool encrypted(void) {
    return link_handle != HCI_CON_HANDLE_INVALID && gap_encryption_key_size(link_handle) == 16;
}

// The SDK uses HCI_EVENT_PACKET for service events, but sends notification
// buffers as HCI_EVENT_GATTSERVICE_META. Check the embedded event and CID.
static void hid_event(uint8_t kind, uint16_t channel, uint8_t *p, uint16_t n) {
    (void)channel;
    if ((kind != HCI_EVENT_PACKET && kind != HCI_EVENT_GATTSERVICE_META) ||
        n < 5 || p[0] != HCI_EVENT_GATTSERVICE_META ||
        !hids_cid || little_endian_read_16(p, 3) != hids_cid) return;
    if (p[2] == GATTSERVICE_SUBEVENT_HID_SERVICE_CONNECTED) {
        if (phase != DISCOVERING || n < 8) return;
        uint8_t status = gattservice_subevent_hid_service_connected_get_status(p);
        if (status) { stop(status); return; }
        if (!encrypted()) { stop(ERROR_CODE_AUTHENTICATION_FAILURE); return; }
        uint8_t count = gattservice_subevent_hid_service_connected_get_num_instances(p);
        for (unsigned i = 0; i < count && i < MAX_NUM_HID_SERVICES; ++i) {
            const uint8_t *map = hids_client_descriptor_storage_get_descriptor_data(hids_cid, i);
            uint16_t len = hids_client_descriptor_storage_get_descriptor_len(hids_cid, i);
            if (map && len && len <= ARC_BLE_BYTES && mouse_ble_layout(map, len)) {
                service = i;
                if (!trusted) remember_valid_mouse();
                trusted = true;
                sm_set_accepted_stk_generation_methods(0);
                probe_index = 0;
                phase = LIVE;
                mouse_ble_link(true, 0);
                return;
            }
        }
        stop(254); // same unsupported-layout error as Classic
    } else if (p[2] == GATTSERVICE_SUBEVENT_HID_REPORT && phase == LIVE && n >= 10 &&
               gattservice_subevent_hid_report_get_service_index(p) == service) {
        if (!encrypted()) { stop(ERROR_CODE_AUTHENTICATION_FAILURE); return; }
        const uint8_t *data = gattservice_subevent_hid_report_get_report(p);
        uint16_t len = gattservice_subevent_hid_report_get_report_len(p);
        if (len == n - 9 && data[0] == gattservice_subevent_hid_report_get_report_id(p))
            mouse_ble_input(data, len);
    }
    // HIDS is finalized by BTstack itself on HCI disconnection. The matching
    // HCI event below also handles disconnects before the HID service exists.
}

static void secure_link(void) {
    if (security_requested) return;
    if (trusted) {
        irk_lookup_state_t lookup = sm_identity_resolving_state(link_handle);
        if (lookup == IRK_LOOKUP_FAILED) { stop(MOUSE_BOND_LOST); return; }
        if (lookup != IRK_LOOKUP_SUCCEEDED) return;
        if (sm_le_device_index(link_handle) != 0) { stop(MOUSE_BOND_LOST); return; }
    }
    // BTstack uses this same entry point for restoring encryption. Never
    // request twice on a failed link, as that would initiate fresh pairing.
    security_requested = true;
    sm_request_pairing(link_handle);
}

static void security_event(uint8_t kind, uint16_t channel, uint8_t *p, uint16_t n) {
    (void)channel;
    if (kind != HCI_EVENT_PACKET || n < 4 || link_handle == HCI_CON_HANDLE_INVALID ||
        little_endian_read_16(p, 2) != link_handle) return;
#if PRESTO_USB_LAB
    if (phase == SECURING) {
        if (p[0] == SM_EVENT_PAIRING_STARTED || p[0] == SM_EVENT_JUST_WORKS_REQUEST)
            lab_sm_event = p[0];
        if ((p[0] == SM_EVENT_PAIRING_COMPLETE && n >= 13) ||
            (p[0] == SM_EVENT_REENCRYPTION_COMPLETE && n >= 12)) {
            lab_sm_event = p[0];
            lab_sm_status = p[11];
            lab_sm_reason = p[0] == SM_EVENT_PAIRING_COMPLETE ?
                sm_event_pairing_complete_get_reason(p) : 0;
        }
    }
#endif
    if (trusted && ((p[0] == SM_EVENT_PAIRING_STARTED && n >= 11) ||
                    (p[0] == SM_EVENT_JUST_WORKS_REQUEST && n >= 12))) {
        stop(MOUSE_BOND_LOST);
        return;
    }
    if (phase != SECURING || n < 12) return;
    // BTstack sm.c emits 0x13 while dispatching Disconnection Complete.
    // Let the matching controller event close the link with its real reason.
    // Keep the existing security deadline if that event never arrives.
    if ((p[0] == SM_EVENT_PAIRING_COMPLETE && n >= 13 &&
         sm_event_pairing_complete_get_status(p) == ERROR_CODE_REMOTE_USER_TERMINATED_CONNECTION) ||
        (p[0] == SM_EVENT_REENCRYPTION_COMPLETE &&
         sm_event_reencryption_complete_get_status(p) == ERROR_CODE_REMOTE_USER_TERMINATED_CONNECTION)) return;
    uint8_t status;
    switch (p[0]) {
    case SM_EVENT_JUST_WORKS_REQUEST:
        sm_just_works_confirm(link_handle);
        return;
    case SM_EVENT_PAIRING_COMPLETE:
        if (n < 13) return;
        if (trusted) { stop(MOUSE_BOND_LOST); return; }
        status = sm_event_pairing_complete_get_status(p);
        break;
    case SM_EVENT_REENCRYPTION_COMPLETE:
        if (!trusted || sm_le_device_index(link_handle) != 0) { stop(MOUSE_BOND_LOST); return; }
        status = sm_event_reencryption_complete_get_status(p);
        if (status == ERROR_CODE_PIN_OR_KEY_MISSING || status == ERROR_CODE_AUTHENTICATION_FAILURE)
            status = MOUSE_BOND_LOST;
        break;
    default:
        return;
    }
    if (status) { stop(status); return; }
    if (!encrypted()) { stop(ERROR_CODE_AUTHENTICATION_FAILURE); return; }
    phase = DISCOVERING;
    deadline = now() + 30000;
    status = hids_client_connect(link_handle, hid_event, HID_PROTOCOL_MODE_REPORT, &hids_cid);
    if (status) stop(status);
}

static void hci_event(uint8_t kind, uint16_t channel, uint8_t *p, uint16_t n) {
    (void)channel;
    if (kind != HCI_EVENT_PACKET || n < 3) return;
    if (p[0] == BTSTACK_EVENT_STATE) {
        powered = btstack_event_state_get_state(p) == HCI_STATE_WORKING;
        if (!powered && phase != IDLE) closed(ERROR_CODE_HARDWARE_FAILURE);
        return;
    }
    if (p[0] == HCI_EVENT_DISCONNECTION_COMPLETE && n >= 6 && !p[2] &&
        link_handle != HCI_CON_HANDLE_INVALID &&
        hci_event_disconnection_complete_get_connection_handle(p) == link_handle) {
#if PRESTO_USB_LAB
        lab_hci_reason = hci_event_disconnection_complete_get_reason(p);
        lab_down_phase = phase;
#endif
        controller_closed(hci_event_disconnection_complete_get_reason(p));
        return;
    }
    if (p[0] != HCI_EVENT_META_GAP || p[2] != GAP_SUBEVENT_LE_CONNECTION_COMPLETE ||
        n < 14 || gap_subevent_le_connection_complete_get_role(p) != HCI_ROLE_MASTER) return;
    uint8_t status = gap_subevent_le_connection_complete_get_status(p);
    if (status) {
        if (phase == DIALING || (phase == CLOSING && link_handle == HCI_CON_HANDLE_INVALID))
            controller_closed(status);
        return;
    }
    hci_con_handle_t h = gap_subevent_le_connection_complete_get_connection_handle(p);
    bd_addr_t address;
    gap_subevent_le_connection_complete_get_peer_address(p, address);
    if (phase != DIALING || gap_subevent_le_connection_complete_get_peer_address_type(p) != peer_type ||
        memcmp(address, peer, sizeof peer)) {
        // A cancelled request can still succeed. Never pair the late peer.
        if (phase == CLOSING && link_handle == HCI_CON_HANDLE_INVALID) link_handle = h;
        if (h != link_handle || phase == CLOSING) gap_disconnect(h);
        return;
    }
    link_handle = h;
    phase = SECURING;
    deadline = now() + 30000;
    secure_link();
}

void mouse_ble_frame(void) {
    if (phase == SECURING && !security_requested) secure_link();
    if (!mouse_ble_busy() || (int32_t)(now() - deadline) < 0) return;
    if (phase == RETRY_WAIT) {
        ++pair_retries;
        dial(false);
    } else if (phase == CLOSING) {
        if (link_handle == HCI_CON_HANDLE_INVALID) closed(0);
        else {
            deadline = now() + 5000;
            gap_disconnect(link_handle);
        }
    } else {
#if PRESTO_USB_LAB
        timeout_phase=phase;
#endif
        stop(255);
    }
}

void mouse_ble_init(void) {
    mouse_bond_t b;
    bool saved = mouse_bond_init(&b);
    memset(er, 0, sizeof er);
    memset(ir, 0, sizeof ir);
    btstack_tlv_set_instance(&local_roots, NULL);
    sm_init(); // clears the RAM database; restore only after this point
    clear_entry();
    trusted = saved && mouse_host_restore_ble(b.address, b.address_type);
    if (trusted) {
        memcpy(er, b.er, sizeof er);
        memcpy(ir, b.ir, sizeof ir);
        memcpy(peer, b.address, sizeof peer);
        peer_type = b.address_type;
        // The empty one-entry DB has exactly one valid index.
        if (le_device_db_add(b.address_type, b.address, b.irk) == 0)
            le_device_db_encryption_set(0, b.ediv, b.rand, b.ltk, b.key_size,
                                        b.authenticated, b.authorized, b.secure);
    }
    sm_set_io_capabilities(IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
    sm_set_accepted_stk_generation_methods(0);
    sm_set_encryption_key_size_range(16, 16);
    sm_allow_ltk_reconstruction_without_le_device_db_entry(0);
#ifdef ENABLE_LE_SECURE_CONNECTIONS
    sm_set_authentication_requirements(SM_AUTHREQ_BONDING | SM_AUTHREQ_SECURE_CONNECTION);
#else
    sm_set_authentication_requirements(SM_AUTHREQ_BONDING);
#endif
    gatt_client_init();
#if MACHINE_A3000
    // A peripheral may itself query its host. Reply to ATT requests even
    // when a requested service is absent. No advertising or writable values.
    att_server_init(mouse_gap_db, NULL, NULL);
#endif
    hids_client_init(BLE_MAP, ARC_BLE_BYTES);
    hci_reg.callback = hci_event;
    hci_add_event_handler(&hci_reg);
    sm_reg.callback = security_event;
    sm_add_event_handler(&sm_reg);
}
