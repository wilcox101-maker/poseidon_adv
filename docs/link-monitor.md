# Poseidon Link Monitor (multi-device serial)

**Open it:** <https://wilcox101-maker.github.io/poseidon_adv/monitor/> in desktop Chrome or Edge.
Source: [`docs/monitor/index.html`](monitor/index.html), one self-contained file with no
dependencies; it also works opened from disk (`file://`).

One browser tab holds a USB serial port per board (Web Serial API) and merges every line into a
single timeline stamped with the PC's clock. It labels each board from its boot banner, decodes the
link lines the firmware prints against the ESP-NOW protocol table, matches a hub command to the
node that logged receiving it, and lists problems under **Issues**. Exports (`.log`, `.json`) mask
MAC addresses, SSIDs, IP addresses and pod names (`POD-XXXX`; `C5-XXXX` from older builds) by default with stable aliases.
Nothing leaves the browser.

Status: **desk only.** Tested with recorded and simulated lines (`tools/test_link_monitor.mjs`
and a headless-Chrome run with fake ports); not yet run against the three boards at once.

## Why a new tool

The browser terminals used so far (Chrome Labs `serial-terminal`, Spacehuhn's terminal) and the
Web Serial plotters each hold **one** port and know nothing about Poseidon's protocol. Desktop tools
that hold several ports (Serial Studio, CoolTerm) need an install and still don't decode the link.
Nothing found does a merged, decoded, cross-device view, so this is small and purpose-built.

## Using it

1. Close any other monitor on those ports (Arduino, PlatformIO, the other web terminals).
2. **+ Add device** once per board and pick its port. Default 115200 baud (all three boards).
3. Press **Reset** on a card if the board did not reboot when the port opened; the boot banner
   names it (Hub / Godzilla / Trident). Click a name to rename it; the role menu overrides detection.
4. Use the device and type chips, *Issues only* and the text or `/regex/` filter to narrow the view.
   Double-click a matched TX or RX line to jump to its partner.
5. **Export .log** for a readable merged log, **Export .json** for scripts.
6. **Open log files** loads saved captures (one file per board) for offline review. Lines that
   start with a terminal time stamp (`12:34:56.789 -> `) are placed on that time; ESP-IDF
   `(ms)` and Godzilla `t=Ns` times drive the Yo-Ho-Ho-gap check.

## What it decodes

| Board | Lines | Notes |
|---|---|---|
| Trident C5 | `c5_node: yo-ho-ho #N ch=C`, `cmd type= seq= from aa:bb:...` (S3→C5 commands; builds before #208 also logged every Godzilla Yo-Ho-Ho and 60/61 batch, and a 60/61 sender is then learned as the Godzilla — current builds drop those at debug level, so that learning needs an older build or `LOG_LEVEL_DEBUG`), `unknown CMD`, scan busy / dup drops, `timeset`, ESP-NOW version, `node_host_eth` link / IP / TIMESET broadcast, `wifi:mode : sta (MAC)` | Yo-Ho-Ho is logged every second send, so every 10 s. |
| Godzilla | Always: boot banner, `heap:` line, `[link] send FAIL ESP_ERR_...`. With `-DGZ_LINK_DIAG=1`: `[link] ... yo-ho-ho ok/FAIL \| sends ok= fail= \| ch= \| heap_int= min= blk=` per Yo-Ho-Ho and `[alert] raise/hide` | Send-failure deltas between Yo-Ho-Hos are flagged. Without the flag there is no per-Yo-Ho-Ho line, so Godzilla's Yo-Ho-Ho cadence is checked only through what the C5 logs. |

Builds from before the Yo-Ho-Ho rename print `hello` / `HELLO` in these lines; the monitor reads both.
| Hub (Cardputer) | boot banner, `[c5] RESP_STATUS`, `[c5] HS captured`, ESP-NOW version | Build with `-DPOSEIDON_DEBUG_C5` to add `[c5-tx] type= seq=` and per-peer `rc=`, which the TX→RX matching needs. |
| Any | reset reason, Guru Meditation, abort, backtrace, brownout, watchdog, `ESP_ERR_*`, `NO_MEM`, ESP-IDF `E`/`W` lines | |

Flags: Yo-Ho-Ho gaps (Trident over 25 s, Godzilla over 12 s; the hub evicts at 30 s), Yo-Ho-Ho or TX off
channel 1, Yo-Ho-Ho counter reset (reboot), a hub command no connected node logged within 3 s, unknown
command types, non-zero send `rc`, crashes, non-power-on resets, internal heap under 16 KB free or an
8 KB largest block.

## The protocol table cannot drift

`tools/gen_monitor_protocol.py` reads `c5_node/main/proto.h` and `src/c5_cmd.h`, fails if any type,
detection family, magic or version differs between them, and writes the table into the page between
the `GENERATED PROTOCOL` markers. CI job `monitor` runs it with `--check` plus the parser tests:

```text
python3 tools/gen_monitor_protocol.py      # after changing either header
node tools/test_link_monitor.mjs
```

## Limits

- It sees only what the firmware prints. The hub prints nothing when it **receives** a frame, so hub-side
  receipt of Yo-Ho-Hos and detection batches (types 60/61) is invisible today.
- Times are PC arrival times. USB CDC buffering adds a few milliseconds, so cross-board latency is
  approximate (good to roughly 10 ms, not to the frame).
- The C5 prints only the first two bytes of the sender's MAC; the monitor resolves them against MACs
  boards print at boot (`wifi:mode : sta (...)`). The Arduino hub prints none by default.

## Scoped, not built: hub feed and sniffer modes

**Hub feed** (best value, small firmware change, PSPE's call). Under the existing
`POSEIDON_DEBUG_C5` flag, the hub's `on_recv` and `send_simple_cmd` print one compact line per frame:

```text
[nx] rx t=<ms> type=<n> seq=<n> len=<n> rssi=<dBm> from=<mac>
[nx] tx t=<ms> type=<n> seq=<n> len=<n> to=<mac|bcast> rc=<n>
```

The monitor would then see every Yo-Ho-Ho and detection batch arrive at the hub, compute per-node
Yo-Ho-Ho loss from the hub's own view, and match node TX to hub RX. Parsing is one more rule in the
PARSER block. Rate limiting matters: Godzilla publishes batches every few hundred ms, so print
types 60/61 as a once-a-second count rather than per frame.

**Air sniffer.** A spare ESP32 (S3 or C5) in promiscuous mode on channel 1, printing every ESP-NOW
vendor action frame whose payload starts with the `POSE` magic, gives ground truth independent of
any board's own logging: lost frames, retries, and frames from stale v4 firmware. Receive-only, on
the owner's own devices; it would appear in the monitor as one more port with role *Sniffer*.
Firmware is a new small ESP-IDF app; not started.

**RP2040-Zero taps** ([`docs/hardware/rp2040-zero-sniffer.md`](hardware/rp2040-zero-sniffer.md)).
In pico-uart-bridge mode its two CDC ports carry the C1 UART traffic and already open in the monitor
as extra devices (role *C1* or *Sniffer*). W5500 SPI capture stays in the logic-analyzer app; a
browser SPI decoder is out of scope.
