/*
 * main.cpp — GODZILLA node entry.
 *
 * Task 3a: ESP-NOW link + Yo-Ho-Ho every 5 s so the Cardputer (S3) registers the
 * node (C5 -> Diagnostics). Task 3b: continuous passive BLE scan. Task 3c:
 * passive Wi-Fi promiscuous scan hopping 1..13. Both feed gz_batch.h and
 * publish over ESP-NOW on a ~1 s tick.
 *
 * Passive only — nothing transmits except ESP-NOW Yo-Ho-Ho/publish.
 */
#include <Arduino.h>
#include <esp_heap_caps.h>

#include "gz_link.h"
#include "gz_yohoho.h"      /* GZ_ROLE for the boot log */
#include "gz_ble_scan.h"   /* task 3b: passive BLE scan → batch → publish */
#include "gz_wifi_scan.h"  /* task 3c: passive Wi-Fi scan → batch → publish */
#include "gz_i2c_scan.h"   /* P2a: boot-time I2C bus probe (touch + RTC) */
#include "gz_stats.h"      /* P2a: counters behind the status screen */
#include "gz_ui.h"         /* P2a: ST77916 display + LVGL status screen */
#include "gz_rtc.h"        /* P2a: PCF85063 RTC read / build-time seed */
#include "gz_imu.h"        /* P3: QMI8658 IMU, read-only, board-aware */
#include "gz_recon_task.h" /* P3: microSD + Recon session writer */
#include "gz_board.h"      /* which board: GZ_BOARD_NAME / _HAS_UI / _HAS_SD */

static constexpr uint32_t GZ_YOHOHO_PERIOD_MS = 5000;

/* malloc() requests at or above this size go to PSRAM first (see setup()). */
static constexpr size_t GZ_MALLOC_EXTMEM_MIN = 32;

/* This node's id on the fabric; carried in detection batches. The S3 ties it
 * to this node's MAC via the Yo-Ho-Ho it hears. */
static constexpr uint8_t GZ_NODE_ID = 2;

void setup()
{
#if defined(GZ_PIN_AMP_EN) && defined(GZ_AMP_OFF_LEVEL)
    /* First thing: hold the board's speaker amp off, so a floating enable
     * line can't make it hiss. A local GPIO, not RF; audio is not driven. */
    pinMode(GZ_PIN_AMP_EN, OUTPUT);
    digitalWrite(GZ_PIN_AMP_EN, GZ_AMP_OFF_LEVEL);
#endif
    Serial.begin(115200);
    delay(200);

    /* P2a board bring-up, before the radios: confirm PSRAM is mapped (the UI
     * framebuffer will live there) and probe the I2C bus so the owner's first flash
     * confirms the touch/RTC pins on real hardware. Fail loudly on no PSRAM. */
    size_t psram = ESP.getPsramSize();
    if (psram == 0) {
        Serial.println("!! PSRAM NOT DETECTED (ESP.getPsramSize()==0) — check "
                       "board_build.arduino.memory_type=qio_opi + -DBOARD_HAS_PSRAM");
    } else {
        Serial.printf("  PSRAM: %u KB\n", (unsigned)(psram / 1024));
    }
    /* Internal RAM (bench 2026-12-05): with the core's default, every malloc
     * under 4 KB (LVGL objects, NimBLE scan results, std:: containers) takes
     * internal RAM first and spills to PSRAM only once internal is gone. At
     * runtime that left ~2 KB internal, and every ESP-NOW send failed with
     * ESP_ERR_ESPNOW_NO_MEM, so the hub dropped the node. Send ordinary heap
     * allocations of GZ_MALLOC_EXTMEM_MIN bytes or more to PSRAM first; code
     * that needs internal or DMA RAM (Wi-Fi, ESP-NOW, FreeRTOS, the LVGL draw
     * buffers) asks for it by capability and is unaffected. */
    if (psram) heap_caps_malloc_extmem_enable(GZ_MALLOC_EXTMEM_MIN);
    uint8_t i2c_found = gz_i2c_scan_report();

    /* RTC bring-up on the same bus the scan just opened: read the PCF85063 and,
     * if its oscillator stopped (cold boot / no backup cell), seed it from the
     * firmware build time so the clock and the later pocket-watch face start
     * sane. Passive — I2C to a soldered peripheral, no radio. */
#if GZ_BOARD_HAS_RTC
    gz_datetime_t gz_now;
    bool rtc_seeded = false;
    bool rtc_ok = gz_rtc_begin(&gz_now, &rtc_seeded);
    gz_stats_set_rtc(rtc_ok, rtc_seeded);   /* watch face: "hold to set" hint */
#else
    /* No RTC on this board: the software clock starts unset ("hold to set"),
     * and Recon writes to its NODATE file until the time is set. */
    gz_stats_set_rtc(false, false);
    Serial.println("  RTC: none on this board — clock starts unset");
#endif

#if GZ_BOARD_HAS_IMU
    /* P3: IMU bring-up on the same bus. Read-only — the part only reports.
     * The WHO_AM_I read (0x05) is the hardware proof. After boot only the
     * LVGL task reads it (status line), as with touch. */
    gz_imu_begin();
#endif

    /* P2a: status screen. Identity first, then the panel + LVGL task. The
     * radios below start either way — headless is still a working node. */
    gz_stats_set_static(gz_link_node_name(), GZ_LINK_CHANNEL,
                        (uint32_t)(psram / 1024), i2c_found);
#if GZ_BOARD_HAS_UI
    gz_ui_start();
#else
    Serial.println("  UI: not driven on this board yet — headless");
#endif

    /* P3: microSD + Recon session writer. Mounts the card if one is in; a
     * session only starts on a long-press of the radar. Headless-safe. */
#if GZ_BOARD_HAS_SD
    gz_recon_start();
#else
    Serial.println("  SD: not driven on this board yet — no Recon log");
#endif

    gz_link_init();
    gz_link_send_yohoho();        /* announce immediately, like c5_node */
    gz_ble_scan_init(GZ_NODE_ID);
    gz_wifi_scan_init(GZ_NODE_ID);

    Serial.println();
    Serial.println("POSEIDON GODZILLA node — P3: radar / watch / status + Recon SD log, passive BLE/Wi-Fi publish");
    Serial.printf("  board: %s\n", GZ_BOARD_NAME);
    Serial.printf("  link: WiFi STA ch%u, ESP-NOW, broadcast peer\n",
                  (unsigned)GZ_LINK_CHANNEL);
    Serial.printf("  Yo-Ho-Ho '%s' role=%u every %lu ms\n",
                  gz_link_node_name(), (unsigned)GZ_ROLE,
                  (unsigned long)GZ_YOHOHO_PERIOD_MS);
    Serial.printf("  BLE: passive scan, publish every %u ms\n",
                  (unsigned)GZ_BLE_PUBLISH_MS);
    Serial.printf("  Wi-Fi: promiscuous mgmt, hop %u..%u @ %u ms, publish every %u ms\n",
                  (unsigned)GZ_WIFI_CH_MIN, (unsigned)GZ_WIFI_CH_MAX,
                  (unsigned)GZ_WIFI_HOP_MS, (unsigned)GZ_WIFI_PUBLISH_MS);
    Serial.println("  passive only — capture is receive-only; publishes return to ch1");
    /* Internal RAM after the radios and the UI are up: the ES3C28P status
     * crash (2026-12-05) was an internal-heap OOM, so print the headroom. */
    Serial.printf("  heap: internal %u KB free, %u KB lowest, largest block %u KB\n",
                  (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024u),
                  (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024u),
                  (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024u));

    /* Item J: the GZ_SELFTEST_SERIAL one-line summary is emitted by the UI task
     * itself (gz_ui.cpp), which owns the I2C bus — calling it from here raced
     * the UI task's RTC / IMU / gauge reads (review fix). */
}

void loop()
{
    static uint32_t last_yohoho = 0;
    uint32_t now = millis();
    if (now - last_yohoho >= GZ_YOHOHO_PERIOD_MS) {
        last_yohoho = now;
        gz_link_send_yohoho();
    }
    gz_ble_scan_tick();          /* publishes the BLE batch when due */
    gz_wifi_scan_tick();         /* hops channel + publishes the Wi-Fi batch */
    delay(10);
}
