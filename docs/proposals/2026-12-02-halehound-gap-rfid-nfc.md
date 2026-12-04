# Findings: HaleHound capability gap — RFID/NFC and smaller items (future dev)

**Status:** findings, not scheduled work. Recorded for PSPE at the owner's request (2026-12-02).
**Owner:** Claudius (overseer), for PSPE. No scope commitment; sequencing is PSPE/the owner's call.
**Source:** feature comparison of this repo (`FEATURES.md`, `README.md` at master) against the
HaleHound-CYD firmware (github.com/jessechale/halehound-cyd) and the ESP32 HaleHound signal-monitor
product listing, read 2026-12-02. HaleHound is a single-board ESP32-DIV toolkit for the "Cheap
Yellow Display"; Poseidon is multi-board (Cardputer-Adv + TRIDENT C5 + GODZILLA).

## The one real gap: RFID / NFC
HaleHound carries a full contactless suite (PN532 V3 over SPI, plus Chameleon Ultra over BLE):
Card Scanner, Card Reader, Card Clone, Key Brute Force, Card Emulate, NTAG Tools. It also lists an
ST25R3916 as a stub.

Poseidon has **no** 13.56 MHz or 125 kHz contactless anywhere. This is the only whole domain
HaleHound has that Poseidon lacks. It is a distinct skill set from everything Poseidon does today
(all RF-PHY + network), needs its own reader, and would make Poseidon a strict superset if added.

- **Hardware options:** PN532 (I2C/SPI) on a hat or on the Stamp-S3B; or Chameleon Ultra over BLE
  (no new wired reader, reuses the existing BLE path); ST25R3916 for a wider tag range.
- **Likely home:** a dedicated reader on the Stamp-S3B or a hat, not crowding the Cardputer's
  512 KB SRAM / ~85% flash (see README "Hardware notes & cautions").
- **Menu:** a new top-level RFID row with Scan / Read / Clone / Emulate / Key-brute / NTAG, mirroring
  the existing radio rows.

## Smaller, named gaps (features, not domains)
Poseidon already matches or exceeds HaleHound on Wi-Fi, BLE, nRF24 and Sub-GHz by count. The only
by-name items HaleHound has that Poseidon does not:

| Item | HaleHound | Poseidon today | Note |
| --- | --- | --- | --- |
| Airoha RACE (headphone takeover) | yes | no | BLE; specific to Airoha earbud SoCs |
| SkeletonKey, KARR | yes | no | BLE party tricks |
| Active AirTag: Phantom Flood, AirTag Replay, AirTag Scream | yes | detect/Find My only | Poseidon detects trackers but does not actively replay/scream |
| Sub-GHz "Tesla Charge" preset | yes | primitives only | Poseidon has record/play .sub + brute; no canned preset |
| Active drone Remote-ID spoof (RID Spoof) | yes | RID detect + Wi-Fi deauth | Poseidon detects Remote ID (GODZILLA), does not transmit spoofed RID |
| Dedicated Bluetooth-skimmer hunt | yes (BETA "Hunt") | signal finder only | Poseidon's Hunt is a finder, not a skimmer classifier |

## Where Poseidon is already ahead (for the record)
Domains HaleHound has no equivalent for: IR (+ pranks), LoRa/Meshtastic, BadUSB (166 scripts),
nRF52840 Feather, the SaltyJack LAN suite (DHCP starve, Responder, WPAD, W5500), the TRIDENT C5
(5 GHz Wi-Fi + 802.15.4/Zigbee/Thread), and the GODZILLA multi-node detection fabric.

## Recommendation
If the goal is "strict superset of HaleHound", RFID/NFC is the single addition that gets there; the
six smaller items are optional polish. All of it stays behind **Authorized use only** (AGENTS.md).
Not scheduled — awaiting PSPE/the owner.
