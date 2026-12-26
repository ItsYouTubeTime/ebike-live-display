// SPDX-License-Identifier: Apache-2.0
// Rollen laut Bosch LDI V1.0: Das Display sendet Advertising (Peripheral) und
// liest danach als GATT-Client. Data Length und MTU fordert das Display selbst
// an, weil das Rad es in v19 nicht tut (LDI-001, LDI-003).
#include "ble.h"
#include <string.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "host/ble_gap.h"
#include "host/ble_gatt.h"
#include "host/ble_hs.h"
#include "host/ble_store.h"
#include "host/util/util.h"
#include "nimble/hci_common.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

void ble_store_config_init(void);

#define PAIR_MS (5 * 60 * 1000)
#ifdef DEFAULT_ENGLISH
#define NAME "Bike Display"
#else
#define NAME "Rad Display"
#endif
#define APPEARANCE_DISPLAY 0x0140
#define NONE BLE_HS_CONN_HANDLE_NONE

static const char *TAG = "ble";
#define LDI_UUID(lo) BLE_UUID128_INIT(0xe4, 0xcc, 0xdb, 0xe2, 0x2a, 0x2a, 0xb4, 0x81, 0xe9, 0x11, 0xa2, 0xea, lo, 0xeb, 0, 0)
static const ble_uuid128_t SVC = LDI_UUID(0x20), CHR = LDI_UUID(0x21);

static ble_data_cb on_data;
static uint8_t own_addr;
static volatile bool synced, ready;
static volatile uint32_t pair_until, conn_since, conn_id, adv_since;
static volatile uint16_t conn = NONE;
static volatile bool bonded, asked_security, encrypted;
static volatile bool pair_conn;      // Verbindung entstand im Koppelmodus
static volatile bool forget_all;
static uint16_t svc_start, svc_end, val, cccd;

static uint32_t ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }
static bool pairing(void) { return pair_until && (int32_t)(pair_until - ms()) > 0; }
static int gap(struct ble_gap_event *e, void *arg);

static int peers(ble_addr_t *a, int max)
{
    int n = 0;
    return ble_store_util_bonded_peers(a, &n, max) == 0 ? n : 0;
}

static void drop(uint16_t h, const char *why)
{
    ESP_LOGW(TAG, "%s, neuer Versuch", why);
    ble_gap_terminate(h, BLE_ERR_REM_USER_CONN_TERM);
}

// Koppelt im Koppelmodus ein Geraet ohne Bosch-Dienst, darf sein Schluessel
// nicht gespeichert bleiben, sonst koennte es sich spaeter wieder verbinden.
static void reject(uint16_t h, const char *why)
{
    struct ble_gap_conn_desc d;
    if (pair_conn && ble_gap_conn_find(h, &d) == 0) ble_store_util_delete_peer(&d.peer_id_addr);
    drop(h, why);
}

static void advertise(void)
{
    if (forget_all) return;
    ble_addr_t a[CONFIG_BT_NIMBLE_MAX_BONDS];
    int n = peers(a, CONFIG_BT_NIMBLE_MAX_BONDS);
    bonded = n > 0;
    if (!synced || conn != NONE) return;
    if (ble_gap_adv_active()) ble_gap_adv_stop();
    bool pair = pairing();
    if (!pair && !n) return;                    // kein Rad und kein Koppelmodus: still

    uint8_t d[31], len = 0;
    const uint8_t head[] = {2, 0x01, pair ? 0x06 : 0x04, 3, 0x19, APPEARANCE_DISPLAY & 0xFF, APPEARANCE_DISPLAY >> 8};
    memcpy(d, head, sizeof head); len = sizeof head;
    if (pair) {                                 // Service Solicitation, daran erkennt das Rad das Zubehoer
        d[len++] = 17; d[len++] = 0x15;
        memcpy(d + len, SVC.value, 16); len += 16;
    }
    uint8_t r[31] = {sizeof(NAME), 0x09};
    memcpy(r + 2, NAME, sizeof(NAME) - 1);
    int rc = ble_gap_adv_set_data(d, len);
    if (!rc) rc = ble_gap_adv_rsp_set_data(r, sizeof(NAME) + 1);
    struct ble_gap_adv_params p = {
        .conn_mode = BLE_GAP_CONN_MODE_UND,
        .disc_mode = pair ? BLE_GAP_DISC_MODE_GEN : BLE_GAP_DISC_MODE_NON,
        .itvl_min = BLE_GAP_ADV_ITVL_MS(60), .itvl_max = BLE_GAP_ADV_ITVL_MS(100),
    };
    if (!pair && !rc) {                         // danach duerfen nur gekoppelte Raeder verbinden
        rc = ble_gap_wl_set(a, n);
        p.filter_policy = BLE_HCI_ADV_FILT_BOTH;   // auch der Name bleibt fuer Fremde unsichtbar
    }
    if (!rc) rc = ble_gap_adv_start(own_addr, NULL, BLE_HS_FOREVER, &p, gap, NULL);
    adv_since = ms();
    ESP_LOGI(TAG, "Advertising (%s): %d", pair ? "koppeln" : "gekoppeltes Rad", rc);
}

// ---------- Ablauf nach der Verschluesselung ----------
static void deliver(struct os_mbuf *om)
{
    uint8_t b[256];
    uint16_t n = 0;
    if (om && ble_hs_mbuf_to_flat(om, b, sizeof b, &n) == 0) on_data(b, n);
}

static int read_cb(uint16_t h, const struct ble_gatt_error *e, struct ble_gatt_attr *a, void *arg)
{
    (void)arg;
    if (e->status == 0 && a) deliver(a->om);
    else if (e->status != BLE_HS_EDONE) ESP_LOGW(TAG, "Lesen: 0x%x", e->status);
    if (h == conn && !ready) {                  // Notifications laufen bereits
        ready = true;
        bonded = true;
        pair_conn = false;
        pair_until = 0;                         // erst jetzt ist es sicher ein Rad
    }
    return 0;
}

static int cccd_cb(uint16_t h, const struct ble_gatt_error *e, struct ble_gatt_attr *a, void *arg)
{
    (void)a; (void)arg;
    if (e->status) { drop(h, "Abonnieren fehlgeschlagen"); return 0; }
    if (ble_gattc_read(h, val, read_cb, NULL)) drop(h, "Lesen nicht moeglich");
    return 0;
}

static int dsc_cb(uint16_t h, const struct ble_gatt_error *e, uint16_t v, const struct ble_gatt_dsc *d, void *arg)
{
    (void)v; (void)arg;
    if (e->status == 0 && d) {
        if (!cccd && ble_uuid_u16(&d->uuid.u) == 0x2902) cccd = d->handle;
        return 0;
    }
    if (e->status != BLE_HS_EDONE || !cccd) { drop(h, "CCCD nicht gefunden"); return 0; }
    static const uint8_t on[2] = {1, 0};
    if (ble_gattc_write_flat(h, cccd, on, 2, cccd_cb, NULL)) drop(h, "Abonnieren nicht moeglich");
    return 0;
}

static int chr_cb(uint16_t h, const struct ble_gatt_error *e, const struct ble_gatt_chr *c, void *arg)
{
    (void)arg;
    if (e->status == 0 && c) { val = c->val_handle; return 0; }
    if (e->status != BLE_HS_EDONE || !val) { reject(h, "Live-Daten nicht gefunden"); return 0; }
    if (ble_gattc_disc_all_dscs(h, val, svc_end, dsc_cb, NULL)) drop(h, "Suche nicht moeglich");
    return 0;
}

static int svc_cb(uint16_t h, const struct ble_gatt_error *e, const struct ble_gatt_svc *s, void *arg)
{
    (void)arg;
    if (e->status == 0 && s) { svc_start = s->start_handle; svc_end = s->end_handle; return 0; }
    if (e->status != BLE_HS_EDONE || !svc_start) { reject(h, "Bosch-Dienst fehlt (Rad-Software v19 noetig)"); return 0; }
    if (ble_gattc_disc_chrs_by_uuid(h, svc_start, svc_end, &CHR.u, chr_cb, NULL)) drop(h, "Suche nicht moeglich");
    return 0;
}

static int mtu_cb(uint16_t h, const struct ble_gatt_error *e, uint16_t mtu, void *arg)
{
    (void)arg;
    if (e->status || mtu < 247) { ESP_LOGE(TAG, "MTU %u, Status 0x%x", mtu, e->status); reject(h, "MTU zu klein"); return 0; }
    svc_start = svc_end = val = cccd = 0;
    if (ble_gattc_disc_svc_by_uuid(h, &SVC.u, svc_cb, NULL)) drop(h, "Suche nicht moeglich");
    return 0;
}

static void link_begin(uint16_t h)
{
    if (conn == h) return;      // beim Wiederverbinden kommt ENC_CHANGE teils vor CONNECT
    conn = h;
    ready = encrypted = asked_security = false;
    pair_conn = pairing();
    conn_since = ms();
    conn_id++;
}

static int gap(struct ble_gap_event *e, void *arg)
{
    (void)arg;
    switch (e->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (e->connect.status) { conn = NONE; advertise(); return 0; }
        link_begin(e->connect.conn_handle);
        ble_gap_set_data_len(conn, 251, 2120);
        return 0;
    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGW(TAG, "Getrennt: 0x%x", e->disconnect.reason);
        conn = NONE;
        ready = encrypted = pair_conn = false;
        advertise();
        return 0;
    case BLE_GAP_EVENT_ENC_CHANGE:
        if (e->enc_change.status) {
            ESP_LOGE(TAG, "Verschluesselung: 0x%x", e->enc_change.status);
            drop(e->enc_change.conn_handle, "Kopplung fehlgeschlagen");
            return 0;
        }
        link_begin(e->enc_change.conn_handle);
        if (encrypted) return 0;
        encrypted = true;
        if (ble_gattc_exchange_mtu(conn, mtu_cb, NULL)) drop(conn, "MTU nicht moeglich");
        return 0;
    case BLE_GAP_EVENT_NOTIFY_RX:
        if (e->notify_rx.conn_handle == conn && e->notify_rx.attr_handle == val) deliver(e->notify_rx.om);
        return 0;
    case BLE_GAP_EVENT_REPEAT_PAIRING: {
        if (!pair_conn) return BLE_GAP_REPEAT_PAIRING_IGNORE;
        struct ble_gap_conn_desc d;
        if (ble_gap_conn_find(e->repeat_pairing.conn_handle, &d) == 0) ble_store_util_delete_peer(&d.peer_id_addr);
        return BLE_GAP_REPEAT_PAIRING_RETRY;
    }
    case BLE_GAP_EVENT_ADV_COMPLETE:
        advertise();
        return 0;
    default:
        return 0;
    }
}

static void on_sync(void)
{
    ble_hs_util_ensure_addr(0);
    if (ble_hs_id_infer_auto(0, &own_addr)) { ESP_LOGE(TAG, "keine Bluetooth-Adresse"); return; }
    synced = true;
    ble_addr_t a[1];
    if (peers(a, 1) == 0) pair_until = ms() + PAIR_MS;   // beim ersten Start gleich koppelbar
    advertise();
}
static void on_reset(int r) { ESP_LOGE(TAG, "Bluetooth-Neustart: %d", r); synced = false; conn = NONE; ready = false; }
static void host(void *p) { (void)p; nimble_port_run(); nimble_port_freertos_deinit(); }

bool ble_start(ble_data_cb cb)
{
    on_data = cb;
    if (nimble_port_init() != ESP_OK) return false;
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT;   // Just Works
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_sc_only = 1;                          // kein Rueckfall auf altes Verfahren
    ble_hs_cfg.sm_mitm = 0;
    ble_hs_cfg.sm_our_key_dist = ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    ble_svc_gap_device_name_set(NAME);
    ble_svc_gap_device_appearance_set(APPEARANCE_DISPLAY);
    ble_store_config_init();
    nimble_port_freertos_init(host);
    return true;
}

void ble_pairing(void)
{
    pair_until = ms() + PAIR_MS;
    if (!pair_until) pair_until = 1;
    if (conn != NONE) ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);  // danach startet advertise()
    else advertise();
}

void ble_forget(void)
{
    pair_until = 0;
    if (conn != NONE) ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);
    forget_all = true;                          // ble_poll() loescht nach dem Trennen
}

link_t ble_link(void)
{
    if (conn != NONE) return ready ? LINK_OK : LINK_CONNECTING;
    if (pairing()) return LINK_PAIRING;
    return bonded ? LINK_WAITING : LINK_OFF;
}
bool ble_bonded(void) { return bonded; }
uint32_t ble_connection_id(void) { return conn_id; }

void ble_poll(void)
{
    if (!synced) return;
    uint16_t c = conn;
    if (forget_all && c == NONE) {
        forget_all = false;
        ble_gap_adv_stop();
        ble_gap_wl_set(NULL, 0);
        ble_store_clear();
        bonded = false;
        ESP_LOGW(TAG, "Alle Kopplungen geloescht");
        return;
    }
    if (c != NONE) {
        uint32_t t = ms() - conn_since;
        // Normalerweise startet das Rad die Verschluesselung. Sonst nach 2 s anstossen.
        if (!encrypted && !asked_security && t > 2000) { asked_security = true; ble_gap_security_initiate(c); }
        if (!ready && t > 30000) { conn_since = ms(); reject(c, "Zeitueberschreitung"); }
        return;
    }
    if (pair_until && !pairing()) { pair_until = 0; advertise(); return; }
    // Sicherheitsnetz: Advertising alle 2 min frisch starten bzw. wiederbeleben
    bool want = pairing() || bonded;
    if (want && ((!ble_gap_adv_active() && ms() - adv_since > 3000) || (!pairing() && ms() - adv_since > 120000))) advertise();
}
