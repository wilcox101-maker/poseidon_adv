/*
 * mesh.cpp — ESP-NOW broadcast presence + peer table.
 */
#include "mesh.h"
#include "gps.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <esp_system.h>

#define MESH_MAGIC   0x504F5345   /* "POSE" */
#define MESH_VERSION 1
#define MESH_TYPE_YOHOHO 1

static const uint8_t BROADCAST_MAC[6] = { 0xFF,0xFF,0xFF,0xFF,0xFF,0xFF };

struct __attribute__((packed)) yohoho_frame_t {
    uint32_t magic;
    uint8_t  version;
    uint8_t  type;
    uint8_t  role;
    char     name[12];
    uint32_t heap_kb;
    uint8_t  has_gps;
    float    lat;
    float    lon;
};

static bool s_up = false;
static TaskHandle_t s_mesh_handle = nullptr;
static char s_name[12] = "POSEIDON";
static mesh_peer_t s_peers[MESH_MAX_PEERS];
static int      s_peer_count = 0;
static uint32_t s_tx = 0;
static uint32_t s_rx = 0;
static uint32_t s_last_yohoho = 0;

/* net-003: s_peers + s_peer_count are touched by three contexts:
 *   - on_recv (ESP-NOW callback, lwip task context)
 *   - mesh_task (eviction loop @ 500 ms)
 *   - menu/UI thread via mesh_snapshot()
 * Without serialisation, the eviction swap-down (s_peers[i] =
 * s_peers[--s_peer_count]) can race a concurrent on_recv insert that
 * also reads s_peer_count, leading to overwritten entries or stale
 * snapshot reads. portMUX held for ≤100 µs around each touch site. */
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

static int find_peer(const uint8_t *mac)
{
    for (int i = 0; i < s_peer_count; ++i)
        if (memcmp(s_peers[i].mac, mac, 6) == 0) return i;
    return -1;
}

/* ESP-NOW recv callback signature differs by ESP-IDF major version.
 * Guarded so the stable (IDF 4.x) and migration (IDF 5.x) configs
 * both build from the same source. */
#include <esp_idf_version.h>

#if ESP_IDF_VERSION_MAJOR >= 5
static void on_recv(const esp_now_recv_info_t *recv_info,
                    const uint8_t *data, int len)
{
    const uint8_t *mac = recv_info->src_addr;
#else
static void on_recv(const uint8_t *mac, const uint8_t *data, int len)
{
#endif
    s_rx++;
    if (len < (int)sizeof(yohoho_frame_t)) return;
    const yohoho_frame_t *h = (const yohoho_frame_t *)data;
    if (h->magic != MESH_MAGIC || h->version != MESH_VERSION) return;
    if (h->type != MESH_TYPE_YOHOHO) return;

    portENTER_CRITICAL(&s_mux);
    int idx = find_peer(mac);
    if (idx < 0) {
        if (s_peer_count >= MESH_MAX_PEERS) { portEXIT_CRITICAL(&s_mux); return; }
        idx = s_peer_count++;
        memcpy(s_peers[idx].mac, mac, 6);
    }
    mesh_peer_t &p = s_peers[idx];
    strncpy(p.name, h->name, sizeof(p.name) - 1);
    p.name[sizeof(p.name) - 1] = '\0';
    p.role      = h->role;
    p.heap_kb   = h->heap_kb;
    p.has_gps   = h->has_gps;
    p.lat       = h->lat;
    p.lon       = h->lon;
    /* Arduino ESP-NOW callback has no RSSI — leave as 0. Reach is
     * ~30-50m typical indoors; if you need RSSI, use the newer
     * esp_now_recv_info_t API in a future ESP-IDF upgrade. */
    p.rssi      = 0;
    p.last_seen = millis();
    portEXIT_CRITICAL(&s_mux);
}

static void send_yohoho(void)
{
    yohoho_frame_t h = {
        .magic   = MESH_MAGIC,
        .version = MESH_VERSION,
        .type    = MESH_TYPE_YOHOHO,
        .role    = 0,
        .name    = {0},
        .heap_kb = esp_get_free_heap_size() / 1024,
        .has_gps = 0,
        .lat     = 0, .lon = 0,
    };
    strncpy(h.name, s_name, sizeof(h.name) - 1);

    /* OPSEC: only beacon coordinates if the user explicitly enabled GPS.
     * A valid fix alone is NOT consent — GPS may be running because another
     * feature started it. Without the opt-in we broadcast no location. */
    const gps_fix_t &g = gps_get();
    if (gps_user_enabled() && g.valid) {
        h.has_gps = 1;
        h.lat = (float)g.lat_deg;
        h.lon = (float)g.lon_deg;
    }

    esp_now_send(BROADCAST_MAC, (const uint8_t *)&h, sizeof(h));
    s_tx++;
}

static void mesh_task(void *)
{
    while (s_up) {
        uint32_t now = millis();
        if (now - s_last_yohoho >= MESH_YOHOHO_MS) {
            s_last_yohoho = now;
            send_yohoho();
        }
        /* Evict stale peers. */
        portENTER_CRITICAL(&s_mux);
        for (int i = s_peer_count - 1; i >= 0; --i) {
            if (now - s_peers[i].last_seen > MESH_TIMEOUT_MS) {
                s_peers[i] = s_peers[--s_peer_count];
            }
        }
        portEXIT_CRITICAL(&s_mux);
        delay(500);
    }
    vTaskDelete(nullptr);
}

bool mesh_begin(const char *node_name)
{
    if (s_up) return true;
    if (node_name) {
        strncpy(s_name, node_name, sizeof(s_name) - 1);
        s_name[sizeof(s_name) - 1] = '\0';
    }

    /* ESP-NOW needs WiFi initialized. Probe via raw IDF since
     * WiFi.getMode() reads Arduino's tracked state which is OFF when
     * WiFi was inited via raw esp_wifi_init (Triton, portal, etc).
     * Calling WiFi.mode(WIFI_STA) in that case double-creates the
     * default STA netif and asserts esp_netif_create_default_wifi_sta.
     * Mirror of c5_cmd.cpp:250-253. POS-AUDIT-020. */
    wifi_mode_t cur = WIFI_MODE_NULL;
    if (esp_wifi_get_mode(&cur) != ESP_OK) {
        WiFi.mode(WIFI_STA);
    }
    /* Clear peer table BEFORE registering the recv cb so an in-flight
     * frame between register and reset cannot land on a stale entry
     * that the eviction loop later swap-down to a freed slot. */
    portENTER_CRITICAL(&s_mux);
    s_peer_count = 0;
    portEXIT_CRITICAL(&s_mux);

    if (esp_now_init() != ESP_OK) return false;
    esp_now_register_recv_cb(on_recv);

    esp_now_peer_info_t pi = {};
    memcpy(pi.peer_addr, BROADCAST_MAC, 6);
    pi.channel = 0;
    pi.encrypt = false;
    if (!esp_now_is_peer_exist(BROADCAST_MAC)) esp_now_add_peer(&pi);

    s_up = true;
    s_tx = s_rx = 0;
    xTaskCreate(mesh_task, "mesh", 4096, nullptr, 3, &s_mesh_handle);
    return true;
}

void mesh_stop(void)
{
    if (!s_up) return;
    s_up = false;
    /* Wait for the task to actually exit before tearing down ESP-NOW.
     * The task calls vTaskDelete(nullptr) which sets handle to invalid,
     * but we give it time to finish its current iteration. */
    if (s_mesh_handle) {
        for (int i = 0; i < 60 && eTaskGetState(s_mesh_handle) != eDeleted; ++i)
            delay(50);
        s_mesh_handle = nullptr;
    }
    esp_now_deinit();
    /* on_recv can no longer fire after esp_now_deinit, but UI snapshot
     * threads may still read; reset under the lock for consistency. */
    portENTER_CRITICAL(&s_mux);
    s_peer_count = 0;
    portEXIT_CRITICAL(&s_mux);
}

int mesh_peers(mesh_peer_t *out, int max)
{
    portENTER_CRITICAL(&s_mux);
    int n = s_peer_count < max ? s_peer_count : max;
    memcpy(out, s_peers, n * sizeof(mesh_peer_t));
    portEXIT_CRITICAL(&s_mux);
    return n;
}

uint32_t mesh_tx_count(void) { return s_tx; }
uint32_t mesh_rx_count(void) { return s_rx; }
