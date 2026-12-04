# ESP-NOW generic remote-tools platform (PSPE + PUIE)

Status: proposal for PSPE (transport/primitives) + PUIE (HMI kit) · Author: Claudius (overseer, for the owner) · 2026-12-04
Context: the v5 wire protocol is proven on silicon (POS-AUDIT-127) and GODZILLA already runs a working
ESP-NOW telemetry hive (nodes publishing detections to a display). This generalises that into a set of
**unopinionated primitives** so a designer — not the firmware — decides what any deployment becomes.

## Governing principle (the owner, 2026-12-04)

> "Make the remote tools generic enough it's up to the designer to determine usage."

Build **composable mechanisms, not applications.** The firmware ships generic transport, I/O, stream and
telemetry primitives plus an HMI kit; wiring and config turn them into a weather station, a KPI wall, a
machine monitor, a walkie-talkie, an RC rig or a serial bridge. The named use-cases below are **reference
examples** of composing the primitives, never hardcoded features. Nothing in the core carries a unit, a
sensor name or an application assumption.

## Primitives (core — additive to v5, wire types 30–39; 50–59 reserved for growth)

All are additive: an older peer that doesn't know a type hits the `default` case in `on_recv`. No flag day.

1. **Roster / capability discovery (30).** Extends HELLO: a node announces id, role and a capability bitmap
   (has telemetry channels / I/O / stream / audio / gateway). The aggregator builds a live roster with TTL +
   staleness (reuse GODZILLA's age model). Broadcast.
2. **Telemetry publish (31).** A schema-light, broadcast, tagged channel/value frame: `{channel-id, type,
   value, flags}` with a separate, low-rate **channel-descriptor** (name, unit, range, severity thresholds)
   the designer sets. The firmware carries bytes + metadata; it never knows "temperature" from "RPM".
   Broadcast = scales past the small encrypted-peer table (how the hive grows without per-node peering).
3. **Remote I/O (32 request / 33 reply).** Generalises the C5 GPIO-expander spec
   (`docs/specs/2026-11-16-c5-gpio-expander-design.md`) from the C5 to any node: batched configure / read /
   write across digital out (relays), digital I/O, analog in (ADC) and analog out (DAC/PWM) — N pins per
   round-trip. Unicast + ack. The designer decides what's wired to which pin.
4. **Byte stream (34 open / 35 chunk / 36 close).** A generic bidirectional ESP-NOW byte pipe with sequence
   numbers and a jitter/reorder window. The substrate for the serial bridge and for audio; the designer
   defines what the bytes mean.
5. **Command + ack (37 / 38).** A generic unicast typed command with delivery ack and a result code, for
   anything that isn't I/O or a stream.
6. **Time distribution (39) — optional, pending the owner's greenlight.** Broadcasts an epoch+tz field so
   nodes can timestamp telemetry coherently (the node time-server idea; load-bearing for KPI history).
   Specced here as a generic primitive; the **build** of the protocol side stays the owner's call per the
   fork-status board. Designer opts in.

## HMI kit (PUIE)

A generic, config-driven view layer so a designer composes a dashboard without writing render code — tiles,
gauges, bar/trend strips, lists and an alert surface, driven by the roster + channel descriptors + severity
thresholds. This is GODZILLA's radar/list/Hunt/alert UI generalised to arbitrary channels. Because ESP-NOW
needs no AP or pairing, an HMI **deploys by powering on**: it discovers the hive and renders. That
zero-config deployment is the platform's main differentiator over a WiFi/MQTT HMI.

## Gateway profile (northbound, optional)

A **gateway node** = ESP-NOW receiver + WiFi/Ethernet + MQTT client. It republishes hive telemetry to
`poseidon/<node>/<channel>` and relays downlink MQTT → ESP-NOW unicast, so the same hive reaches Grafana /
Home Assistant / Node-RED / a TSDB / phones. MQTT retained-message + Last-Will map onto the hive's
last-value + TTL, so a stale node surfaces as an MQTT LWT. Leaf nodes stay broker-less and low-power; MQTT
enters only at the gateway. **Channel-lock caveat:** a gateway on WiFi STA pins the whole hive to the AP's
channel — so either pin the AP channel to the hive, or give the gateway a **wired uplink** (W5500 Ethernet,
or an ESP-NOW↔USB dongle into a Pi running the broker) to keep the radio free. Wired is the tidy fixed-install
route.

## Reference usages (examples only — these are compositions, not features)

- **Serial bridge** — stream primitive end-to-end: a wireless UART / remote console to the C5 or a GODZILLA head.
- **RC I/O** — remote-I/O writes: relays, DIO, analog out. Designer wires the actuators.
- **Remote Pong** — command + state-sync demo across two displays; a latency showcase (authoritative host owns the ball).
- **Walkie-talkie** — stream primitive + an audio codec. **Prerequisite:** a mic-capture bring-up — the firmware
  today only outputs tones (`M5Cardputer.Speaker`), with no capture path. Needs the Cardputer PDM mic and the
  GODZILLA ES8311 codec, half-duplex PTT, a jitter buffer, and ADPCM (trivial 4:1) before anything heavier
  like Codec2 — all inside 512 KB SRAM (no PSRAM). The C5 has no audio HW. Build last, behind its own audio step.
- **Weather station** — telemetry publish + a sensor node; wake→publish→sleep duty-cycling suits ESP-NOW's no-association model.
- **KPI dashboard** — telemetry + the HMI kit + (optionally) the gateway for Grafana/HA.
- **Machine-IO monitor** — the remote-I/O **read** path run continuously under the isolation rule below.

## Constraints / non-goals

- **Best-effort.** Broadcast telemetry has no ACK — fine for periodic KPI with sequence numbers + staleness;
  not for anything safety-acted-upon.
- **Single-hop.** ESP-NOW has no routing. Beyond one radio hop needs explicit relay/store-and-forward nodes;
  this is not ESP-MESH and won't be sold as a self-healing mesh.
- **Closed-loop machines are READ-ONLY and electrically isolated.** Tap existing points through opto-isolation
  / high-impedance; never inject onto a control bus; never wire a write-capable node into a live actuator
  path. Commodity ESP32 + best-effort radio is a **monitoring / retrofit telemetry layer, not a safety-rated
  controller** — great for watching a closed loop, never for closing one. Authorized machines only.
- **Unopinionated core.** No units, sensor names or application logic in the primitives — all of that is the
  designer's descriptors/config.
- All claims here are **desk-only** until bench-checked on the fleet; the v5 link itself is bench-verified (POS-AUDIT-127).

## Phasing

1. **Primitives first** — stream (→ serial bridge as the proof), remote I/O (generalise the C5 GPIO spec),
   telemetry + roster, command/ack.
2. **HMI kit** (PUIE) — config-driven tiles/gauges/trends/alerts over the roster.
3. **Reference usages** — RC, Pong, weather + KPI as compositions; validate the primitives are truly generic.
4. **Gateway/MQTT profile**, then **walkie-talkie** last (gated on the audio bring-up).
5. **Time distribution** only if the owner greenlights the protocol side.

## Assignment (on the owner's approval of this brief)

- **PSPE** — wire types 30–39, the transport/primitive APIs, the gateway profile, the audio bring-up (gated).
- **PUIE** — the HMI kit and the reference-usage screens.
- **Owner** — approves this brief; greenlights the time-distribution build; owns the closed-loop-isolation rule on any deployment.
