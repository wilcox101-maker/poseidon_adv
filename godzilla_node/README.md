# POSEIDON GODZILLA node

Full-UI detection head on three ESP32-S3 touch boards — the Waveshare ESP32-S3-Touch-LCD-1.85B
(reference), the Waveshare ESP32-S3-Touch-AMOLED-2.06 and the 2.8″ ESP32-S3 Display (ES3C28P). It
scans passively on its own 2.4 GHz radio and publishes what it sees to the Cardputer over ESP-NOW
v2, as another node on the POSEIDON fabric. Screenshots of all three: [README](../README.md#godzilla--the-new-detection-node). Poseidon-dependent: no standalone release — it rides Poseidon's CI, versioning and
wire protocol (`c5_node/main/proto.h`).

Plan and scope: [`docs/proposals/2026-11-18-godzilla-node.md`](../docs/proposals/2026-11-18-godzilla-node.md).
Wire contract: [`docs/godzilla-detection-publish-contract.md`](../docs/godzilla-detection-publish-contract.md).

## Status

| Piece | State |
|---|---|
| `main/gz_batch.h` — detection batching core | done, native-tested (`test/test_godzilla_batch`) |
| `[env:godzilla]` + `main/main.cpp` skeleton | done, builds in CI (`build.yml` matrix) |
| ESP-NOW link + Yo-Ho-Ho (`main/gz_link.*`, `main/gz_yohoho.h`) | task 3a — STA ch1, broadcast peer, Yo-Ho-Ho every 5 s; Yo-Ho-Ho builder native-tested (`test/test_godzilla_yohoho`) |
| Passive BLE scan → batch → publish (`main/gz_ble_scan.*`) | task 3b — continuous NimBLE passive scan → `det_classify_ble` → `gz_batch.h`, broadcast every ~1 s; publish-timing predicate native-tested (`test/test_godzilla_publish_due`) |
| Passive Wi-Fi scan → batch → publish (`main/gz_wifi_scan.*`) | task 3c — promiscuous mgmt capture hopping 1..13 → `flock_frame_classify` → `gz_batch.h`, broadcast every ~1 s (returns to ch1 to send); hop step native-tested (`test/test_godzilla_wifi_hop`) |
| Board pin map (`main/gz_board.h` → `main/gz_board_185b.h`) | task 2a — cited 1.85B pins (LCD/touch/RTC), collision-guarded, native-tested (`test/test_godzilla_board`) |
| Display + status screen (`main/gz_display.*`, `main/gz_ui.*`, `main/gz_stats.*`) | task 2a — ST77916 QSPI via vendored `esp_lcd_st77916` + Waveshare's two panel-revision init tables (picked from reg 0x04), LVGL 9.2.2 in its own task; status screen from publish counters. Rev pick + status formatters native-tested (`test/test_godzilla_display_rev`, `test/test_godzilla_status`). |
| RTC + touch (`main/gz_rtc.h`, `main/gz_touch.h`) | P2a — PCF85063 clock seeded from build time on oscillator stop; CST816S touch as an LVGL pointer, INT-gated reads. Pure logic native-tested (`test/test_godzilla_rtc`, `test/test_godzilla_touch`) |
| Radar (`main/gz_radar.h`, `main/gz_radar_store.*`, `main/gz_ui_radar.*`) | P2b — home screen: the node's own published detections, radius from RSSI, stable hashed bearing (a layout slot, not a direction), Cardputer family colours (red surveillance / Remote ID, amber trackers). Tap a dot for a detail card; swipe left/right for the status screen. Table + geometry native-tested (`test/test_godzilla_radar`) |
| Pocket watch (`main/gz_watch.h`, `main/gz_ui_watch.*`) | P2c — brass-and-ivory watch face from LVGL primitives: Roman numerals (IIII), ticking second hand, software clock resynced from the PCF85063 about once a minute. Long-press sets the time (tap upper half hour +1, lower half minute +1, long-press writes the RTC, 15 s idle cancels). Swipe ring radar → hunt → watch → status. Model native-tested (`test/test_godzilla_watch`) |
| Recon log (`main/gz_recon.h`, `main/gz_recon_task.*`, `main/gz_clock.*`) | P3 — microSD (SDMMC 4-bit) session log. Long-press the radar to start or stop; detections are written to `/recon/<year>/<MMDDHHMM>.CSV`, one row on first sight and then at most every 30 s per device. Never formats the card. Policy, queue, paths and CSV native-tested (`test/test_godzilla_recon`) |
| Hunt view (`main/gz_hunt.h`, `main/gz_ui_hunt.*`) | P3 — RSSI trace for one contact. Tap a radar dot, hold its card: the Hunt screen shows family, address, radio, latest RSSI, a stronger / weaker / steady trend and the last 60 readings (~1 min); "lost" after the 60 s TTL, hold to stop. Fed in the radar store's critical section from the published batches. A strength meter, not a direction finder. Ring, trend, lost state and trace geometry native-tested (`test/test_godzilla_hunt`) |
| Second board — AMOLED-2.06 (`main/gz_board.h`, `main/gz_board_amoled206.h`, `[env:godzilla-amoled206]`) | Port unit 1 — board chosen at build time (`-DGZ_BOARD_AMOLED206`); 1.85B map unchanged in `gz_board_185b.h`. Full UI (radar / hunt / watch / status, FT3168 touch, AMOLED idle dim) and Recon on the SPI TF slot (`main/gz_sd.h`); per `docs/proposals/2026-11-19-godzilla-amoled206-port.md`. Yo-Ho-Ho name `GODZILLA206`. Map native-tested (`test/test_godzilla_board_amoled206`) |
| Third board — ES3C28P (`main/gz_board_es3c28p.h`, `[env:godzilla-es3c28p]`) | 2.8" ESP32-S3 Display (lcdwiki), `-DGZ_BOARD_ES3C28P`. SDMMC TF + Recon on; full UI on the ILI9341V + FT6336G (radar / hunt / status — no watch without an RTC). No RTC / IMU / PMIC — compiled out by `GZ_BOARD_HAS_*`; amp held off at boot. Yo-Ho-Ho `GODZILLA28`. Map native-tested (`test/test_godzilla_board_es3c28p`) |
| FocalTech touch (`main/gz_touch_ft.h`) | FT3168 (2.06) + FT6336G (ES3C28P): one read-only parser + INT-gated driver behind `gz_touch.h`, selected by `GZ_BOARD_TOUCH_FT`; non-fatal if the controller is missing. Native-tested (`test/test_godzilla_touch_ft`) |
| UI geometry (`main/gz_geom.h`) | One source for every screen size: radial parts scale with `min(W,H)/2`, top-anchored layouts centre with clamped widths. Identical values on the 1.85B; fits the 2.06 and ES3C28P. Native-tested (`test/test_godzilla_geom`) |
| IMU (`main/gz_imu.h`) | QMI8658, read-only, behind `GZ_BOARD_HAS_IMU` (1.85B + 2.06; compiled out on the ES3C28P). Boot WHO_AM_I 0x05; status line still/moving + orientation with hysteresis. Native-tested (`test/test_godzilla_imu`) |
| Display back ends (`main/gz_display_co5300.cpp`, `main/gz_display_ili9341.cpp`, `main/gz_panel_tables.h`) | CO5300 QSPI AMOLED (2.06) and ILI9341V SPI (ES3C28P) behind `gz_display.h`, selected by `GZ_BOARD_DISPLAY`; reuse the vendored ST77916 driver with vendor init tables. Tables native-tested (`test/test_godzilla_panel`) |
| Power readout (`main/gz_power.h`) | Read-only status line: AXP2101 on the 2.06 (VBUS / battery / charging; % and V only when the PMIC already measures them), IO9 divider on the ES3C28P (volts only). Native-tested (`test/test_godzilla_power`) |
| Idle dim / wake (`main/gz_wake.h`) | Every board: dim after 60 s idle, wake on touch or IMU motion (1.85B, 2.06); lower dim on the AMOLED. `GZ_UI_DIM_AFTER_MS 0` / `GZ_UI_WAKE_ON_MOTION 0` disable. Native-tested (`test/test_godzilla_wake`) |
| Auto-rotate + polish | IMU orientation applied with `lv_display_set_rotation` on the two IMU boards; singular / plural count labels (`main/gz_fmt.h`); Hunt footer fitted to 240 px |

## Boards

`main/gz_board.h` dispatches to one header per board, chosen at build time:

| Board | Header / env | Source |
|---|---|---|
| Waveshare ESP32-S3-Touch-LCD-1.85B | `gz_board_185b.h` · `godzilla` | [Waveshare wiki](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85B) — the **B** revision (LCD reset on GPIO3, not an I/O expander); don't mix with the plain 1.85 map |
| Waveshare ESP32-S3-Touch-AMOLED-2.06 | `gz_board_amoled206.h` · `godzilla-amoled206` | [Waveshare wiki](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.06) |
| 2.8″ ESP32-S3 Display, touch variant ES3C28P | `gz_board_es3c28p.h` · `godzilla-es3c28p` | [lcdwiki](https://www.lcdwiki.com/2.8inch_ESP32-S3_Display) — touch variant confirmed by the owner |

The **ES3C28P is bench-verified** — BLE/Wi-Fi detection live and publishing to the Cardputer, UI
rendering on device. The 1.85B and AMOLED-2.06 build in CI and are pending their own bench pass.

## Build & flash

One tree, pick your board's env (parts a board lacks are compiled out, never faked):

```
pio run -e godzilla            # Waveshare 1.85B (round)
pio run -e godzilla-amoled206  # Waveshare AMOLED-2.06
pio run -e godzilla-es3c28p    # 2.8" ES3C28P  (bench-verified)
```

The output is `.pio/build/<env>/firmware.bin` (the app image). To flash:

- **M5Launcher / app installer** — install `firmware.bin` as an app (quickest on a board already
  running a launcher).
- **Fresh / factory** — merge the env's `bootloader.bin` + `partitions.bin` + `firmware.bin` into a
  single image per that env's partition layout and write it at `0x0` with `esptool`.

The owner's ES3C28P bench unit runs the full `0x0` image only, with no Launcher (owner, 2026-12-05:
Launcher is "not really beneficial in its role" there). CI still builds the Launcher variants.

Then run a Cardputer on the **same wire version (v5)**: the node publishes detections the Cardputer
merges under `Nodes → GODZILLA dets`. A one-click web flasher for the bench-verified ES3C28P is
planned (alongside the existing Cardputer / TRIDENT flasher at [`docs/flash/`](../docs/flash/)).

## Navigation (P1)

Persistent chrome on the LVGL top layer survives screen changes: a top bar (screen name, one dot per
screen, alert count, link state), a hub launcher (tap the bar), edge arrows and swipe-to-home. The
**radar home is moving to a ranked signal list** — the dial's angle was a hash of the device address,
not a bearing the single-vantage node can derive, so it is being retired. Design:
[`docs/godzilla-list-view-design.md`](../docs/godzilla-list-view-design.md),
[`docs/godzilla-ui-redesign-design.md`](../docs/godzilla-ui-redesign-design.md).

**Settings.** The hub has a gear tile that opens Settings: **Alerts** (turn each alerting family on or
off; the overlay follows at once) on every board, and **Case finish** for the watch on RTC boards. Done or a
swipe down goes back. Renders: [ES3C28P](../docs/screens/godzilla/es3c28p-settings.png) ·
[1.85B](../docs/screens/godzilla/185b-settings.png) · [AMOLED 2.06](../docs/screens/godzilla/amoled206-settings.png).

**First-run gesture card.** On first boot (and once after the upgrade that adds it) a card names the
gesture set: swipe to step, swipe down for home, tap the top bar for all screens, hold for the
screen's action and, on the watch boards, swipe up on the watch face. Only its **GOT IT** button dismisses it;
that sets `GZ_UI_FLAG_HELP_SEEN` in the persisted settings, so it does not come back. A tap elsewhere
leaves it up, and a priority alert still takes the first tap. Card logic and layout are native-tested
(`test/test_godzilla_help`). Renders: [ES3C28P](../docs/screens/godzilla/es3c28p-help.png) ·
[1.85B](../docs/screens/godzilla/185b-help.png) · [AMOLED 2.06](../docs/screens/godzilla/amoled206-help.png).

## Rules

- **Passive only.** The node transmits ESP-NOW publish/Yo-Ho-Ho frames and nothing else. Any future
  transmitter stays behind Poseidon's master TX-arm gate ([`docs/tx-arm.md`](../docs/tx-arm.md)).
- The wire header stays v5; the C5 node's on-air format is not touched by anything in this directory.

## Credit

The node's feature set is a native reimplementation of
[Dragon Detector](https://github.com/valleytechsolutions/Dragon-Detector) (MIT) by Your Pal Kal /
Valleytech Custom Solutions. No Dragon Detector source, binaries or artwork are included.
