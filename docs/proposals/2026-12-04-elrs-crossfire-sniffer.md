# ELRS / Crossfire control-link sniffer on the SX1262 (PSPE)

Status: design + first increment · Author: Claudius (overseer, for the owner) · 2026-12-04
Assignment: docs/proposals/2026-12-04-drone-rf-unused-capabilities.md item #1.

## Intent
Put the Hydra SX1262 (today Meshtastic-only, `lora_hw`) to work as a **passive
900 MHz control-link detector** for FPV drones: ExpressLRS and TBS Crossfire.

## Honest scope — detect, not decode
ExpressLRS uses LoRa modulation and is **frequency-hopping** (FHSS); its hop
sequence is derived from the per-link binding UID, and the LoRa SF/BW change
per packet-rate mode. A passive listener has neither the UID nor foreknowledge
of the mode, so **following/decoding a link is out of reach** — and jamming is
out of scope entirely (see Boundary). What *is* reachable, and useful, is
**presence + activity**:

- Control links transmit at a **fixed, regular packet rate**. ELRS at 900 MHz
  runs 25–200 Hz (200 Hz is the 900 MHz maximum); Crossfire runs ~50/150 Hz.
  Sources: github.com/ExpressLRS/ExpressLRS, github.com/CCNUI/ExpressLRS
  ("900 MHz supports a maximum of 200 Hz packet rate"), github.com/jerdcs/expresslrs.
- That regular cadence, plus the rapid band-hopping energy, is a recognisable
  signature even without decode.

So v1 answers: *is a control link active near me, roughly how fast, and how
strong* — not *what is it saying*.

## Approach (two cooperating modes)
1. **Band activity scan** (modulation-agnostic): step the SX1262 across the
   900 MHz ISM sub-band reading instantaneous RSSI, logging burst energy per
   channel. An FHSS control link shows as rapid, roughly-even energy across
   many channels — distinct from a static LoRa/Meshtastic carrier. Precedent:
   the ESP32-Bit-Pirate SX1262 "scan LoRa frequency activity" mode.
2. **Fixed-channel packet timing**: camp LoRa RX on one representative channel
   and timestamp every packet/preamble detected. Feed the timestamps to the
   pure classifier (below), which checks for the regular control-link cadence
   and estimates the rate.

SiK / MAVLink 915 MHz telemetry (GFSK) is a follow-on: the SX1262 can do FSK
RX, and MAVLink framing (0xFE / 0xFD magic) is decodable in the clear — a
separate increment once the control-link path is proven.

## The pure core (this increment)
`src/elrs_activity.h` — a dependency-free classifier, native-tested in
`test/test_elrs_activity`:
- input: an array of received-event timestamps (ms) on a channel;
- output: `{ link_active, est_hz, regular }` — it derives the median
  inter-event interval, rejects jittery/irregular streams, and maps a regular
  cadence onto the nearest known control-link rate (ELRS {25,50,100,150,200},
  Crossfire {50,150}), within a plausibility window.
This is the detection logic, independent of the radio; the SX1262 glue feeds
it timestamps. Keeping it pure means it's testable off-hardware (same pattern
as `sigdb_drone.h`, `gz_radar.h`, the det classifiers).

## lora_hw changes (next increment, on-hardware)
`lora_hw` is pinned to the Meshtastic profile. Add: (a) a configurable RX that
takes frequency + LoRa params, (b) an RSSI-scan helper for the band sweep.
These need a live ELRS/Crossfire TX present to verify, so they come with the
bench pass, not blind.

## UI
A `feat_elrs_scan` menu entry under the Sub-GHz / LoRa group: a live view of
band activity (per-channel energy bars) and, when a cadence locks, "CONTROL
LINK ~Nhz, RSSI x". Mirrors the existing LoRa/spectrum screens.

## Boundary
Receive-only. No transmit, no jamming, no control-link takeover of third-party
aircraft — illegal for civilians and out of scope. The SX1262 stays in RX for
this feature. Any future control path is own-aircraft / authorized-use only,
per the firmware's hard rule.

## Increments
1. **(this PR)** pure `elrs_activity` classifier + native test + this doc.
2. `lora_hw` configurable-RX + RSSI-scan (bench-verified with a live TX).
3. `feat_elrs_scan` UI wiring.
4. SiK/MAVLink 915 MHz GFSK presence (follow-on).
