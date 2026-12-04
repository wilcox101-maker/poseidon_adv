# Unused drone/quadcopter RF capability in the Hydra + C5 stack (PSPE)

Status: proposal for PSPE · Author: Claudius (overseer, for the owner) · 2026-12-04
Context: the radios cover most of the drone RF stack; the firmware taps only Remote ID.

## Already shipped
Remote ID is well covered: OpenDroneID decode (`src/odid_decode.h`,
`src/features/drone_remoteid.cpp`, `sigdb_bt.h`) over **Wi-Fi and BLE**, incl. DJI's
standard-compliant RID. The gap is everything below RID — the control and telemetry links.

## Proposed (ranked)

### 1. SX1262 → ExpressLRS / TBS Crossfire (900 MHz) sniffer — the standout
`lora_hw` is a thin RadioLib SX1262 wrapper pinned to Meshtastic (906.875 MHz) and nothing
else. The SX1262 **is** a 900 MHz ELRS-class radio. Add a receive-only mode that detects and
characterises 900 MHz ELRS / Crossfire control links (presence, hop cadence, packet rate) and
can sniff **SiK / MAVLink 915 MHz** GFSK telemetry (often unencrypted).
- Reuse: the existing LoRa band/profile plumbing; add GFSK/LoRa profiles for ELRS/SiK.
- Honest limit: **2.4 GHz ELRS needs an SX1280** (not in the BOM) — 900 MHz only.
- Effort: M. Owner: PSPE. Highest value — the radio is already there, barely used.

### 2. Wi-Fi → drone-AP fingerprint — the low-hanging freebie
Cheap Wi-Fi-controlled quads expose their own AP. Wardriving already sees it; add an
**OUI/SSID fingerprint** table that tags "this AP is a drone" in the existing scan results.
- Effort: S. Owner: PSPE. Pure bolt-on to existing scanning.

### 3. nRF24 → toy/FPV RC protocol fingerprint
`feat_nrf24_*` are generic (sniff/scan/jam) with no protocol awareness. Add fingerprinting
for the common nRF24/Beken GFSK toy-quad protocols (Bayang, Syma, Cheerson, E010 families):
identify which protocol/channel is active. (A7105 toys like Hubsan stay out of reach.)
- Effort: M. Owner: PSPE.

### 4. BLE → confirm BT5 Coded-PHY (long-range) RID
RID over BLE can ride BT5 Long Range (Coded PHY, S=8), not just legacy 1M adv. Confirm
`ble_scan` enables Coded PHY, or long-range-RID drones slip past. Effort: S.

### 5. C5 / 5 GHz → DJI OcuSync presence (stretch, low confidence)
The C5 is the only eye on 5 GHz. Full DJI DroneID decode is heavy DSP and likely out of
reach; *presence/activity flagging* on the DJI bands is plausible. Park unless there's appetite.

## Boundary — explicitly out of scope
No GPS jamming/spoofing and no control-link jamming to down or divert aircraft: illegal for
civilians in essentially every jurisdiction, and the GPS path is receive-only by design —
keep it so. Items 1–5 are detection/analysis (passive). The nRF24/ELRS **control** paths
(bind/command) are legitimate only against the operator's **own** aircraft under the
firmware's **authorized-use-only** rule.

## Suggested first builds
**#1 (ELRS/Crossfire sniffer)** for value, **#2 (Wi-Fi drone-AP fingerprint)** for a quick win.
