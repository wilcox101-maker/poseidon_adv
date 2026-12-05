# RP2040-Zero bench sniffer for the Trident node-host

A Waveshare **RP2040-Zero** on the Trident (ESP32-C5) node-host bench rig, used as a cheap
**logic analyzer / protocol sniffer**. It passively taps the **W5500 SPI bus** during Ethernet
bring-up, so a `reset timeout` becomes a diagnosis instead of a guess. The same harness later
watches the **C1 UART** between the Cardputer and a node, and the board can be reflashed as a
**USB-serial bridge** for a second console.

Status: **desk only.** Nothing here has been run on hardware yet. Buying the board and flashing it
are the owner's calls. The C5 node-host W5500 code (PSPE) is not on `master` yet, so the C5-side pin
numbers below are placeholders to fill in from PSPE's pin map.

## 1. Adopted tools (no new firmware)

We use existing open firmware unmodified, and credit it here. Nothing is vendored into this repo,
and nothing is linked into Poseidon: the RP2040-Zero is a separate bench instrument.

| Role | Project | Pinned | Licence | Why |
|---|---|---|---|---|
| Logic analyzer (primary) | [gusmanb/logicanalyzer](https://github.com/gusmanb/logicanalyzer) by Agustín Gimenez Bernad | release **v6.0.0.1** (tag `8d63379`) | GPL-3.0 | Official RP2040-Zero build (`BOARD_ZERO`, since 4.5), 24 ch, 100 MS/s (200 MS/s in Turbo builds), hardware edge trigger, desktop app with the sigrok protocol decoders (SPI, UART). |
| USB-serial bridge / passive UART tap | [Noltari/pico-uart-bridge](https://github.com/Noltari/pico-uart-bridge) | **v5.0** (`4ac734f`) | MIT | Two hardware UARTs to two USB CDC ports; has a `waveshare_rp2040_zero` board target. |
| Alternative analyzer | [pico-coder/sigrok-pico](https://github.com/pico-coder/sigrok-pico) | not pinned | GPL-3.0 | Mainline libsigrok driver (`raspberrypi-pico`), so it works in PulseView/sigrok-cli. Needs a PulseView newer than 0.4.2; Pico builds only, channels contiguous from GP2, software trigger. Good for long low-rate streaming; second choice for SPI. |

Firmware for the analyzer: take the **ZERO** image from the
[v6.0.0.1 release](https://github.com/gusmanb/logicanalyzer/releases) and note its SHA-256 in the
bench log. Firmware for the bridge: build it with
[`tools/rp2040_sniffer/build_uart_bridge.sh`](../../tools/rp2040_sniffer/build_uart_bridge.sh)
(section 5). One board runs one firmware at a time; swap by holding BOOT while plugging in USB and
copying the `.uf2` onto the `RPI-RP2` drive.

## 2. One harness for both firmwares

The LogicAnalyzer ZERO build maps channels to GPIOs as
`CH1–16 = GP0–GP15, CH17–20 = GP26–29, CH21–24 = GP22–25`
(`pinMap[]` in `Firmware/LogicAnalyzer_V2/LogicAnalyzer_Capture.c`). The UART taps sit on GP9 and GP13
because those are hardware-UART **RX** pins (UART1 RX and UART0 RX), so the bridge firmware can use
the same wires. All pins used are on the RP2040-Zero's edge headers.

| Signal tapped | RP2040-Zero pin | LA channel | Bridge role | Tap point |
|---|---|---|---|---|
| W5500 **SCLK** | GP0 | CH1 | — | W5500 module SCLK pin |
| W5500 **MOSI** (C5 → W5500) | GP1 | CH2 | — | W5500 module MOSI (MI on some silkscreens) |
| W5500 **MISO** (W5500 → C5) | GP2 | CH3 | — | W5500 module MISO (MO on some silkscreens) |
| W5500 **SCSn** (CS, active low) | GP3 | CH4 | — | W5500 module SCSn |
| W5500 **INTn** | GP4 | CH5 | — | W5500 module INT (if wired) |
| W5500 **RSTn** | GP5 | CH6 | — | W5500 module RST (if the C5 drives it) |
| C1 UART, Cardputer → node | GP9 | CH10 | UART1 RX → USB port 2 | node's RX pin |
| C1 UART, node → Cardputer | GP13 | CH14 | UART0 RX → USB port 1 | Cardputer's RX pin |
| **GND** | GND | — | — | the rig's ground, at the W5500 module |
| (do not connect) | GP8, GP12 | — | bridge UART TX outputs | leave open |
| (optional jumper) | GP17 ↔ GP18 (bottom pads) | — | — | only for LogicAnalyzer *complex/fast* triggers |

C5 side (fill in from PSPE's node-host pin map when that branch lands):

| W5500 signal | C5 GPIO | Notes |
|---|---|---|
| SCLK | `GPIO ?` | from PSPE's pin map |
| MOSI | `GPIO ?` | |
| MISO | `GPIO ?` | |
| SCSn | `GPIO ?` | |
| INTn | `GPIO ?` / none | ESP-IDF default `int_gpio_num` is 4 unless set; polling mode uses none |
| RSTn | `GPIO ?` / none | a GPIO-driven hardware reset is optional |

C1 UART pins on the Cardputer side are still open: they depend on the owner's call on which hats ride
on the C5 pilot (Grove G1/G2 or an EXT pair).

## 3. Wiring rules (passive, can't load the bus)

1. **Ground first, ground last.** Connect GND before any signal and remove it last. Use one ground
   wire at the W5500 module, or better one ground per pair of signal wires.
2. **3.3 V only.** RP2040 GPIOs are not 5 V tolerant. The C5, the W5500 and the C1 UART are 3.3 V
   logic, so no level shifting is needed. A W5500 Mini's own supply must be 3.3 V (see
   [saltyjack-networking.md](../saltyjack-networking.md)). Never tap a 5 V line.
3. **Inputs only, never drive.** The LogicAnalyzer firmware sets every capture pin as a PIO input. The
   RP2040 pad keeps its reset-default pull-down, about 50–80 kΩ (RP2040 datasheet, GPIO electrical
   specs), plus a few pF of pin and wire capacitance. That is negligible against the push-pull SPI
   drivers, and against a typical 10 kΩ pull-up on SCSn or RSTn it still reads high (about 2.8 V).
   With the bridge firmware, only the RX pins are wired; its TX pins (GP8, GP12) stay unconnected.
4. **Series resistors.** Put a 220 Ω resistor in each tap wire, at the tap end. It isolates the stub
   from the bus and limits current if the Zero is unpowered while the rig is live (otherwise the rig
   back-feeds the RP2040 through its clamp diodes). Power the Zero from the PC's USB before the rig
   comes up, and unplug the taps before unplugging the Zero.
5. **Short wires.** Keep taps under about 15 cm. Clip onto the W5500 module's header pins, not the
   C5's, so the capture shows what the W5500 actually receives.
6. **The bridge is passive only with TX unwired.** Wiring the bridge's TX to a node's RX makes it an
   active second console. Do that only on purpose, with the C1 link disconnected.

## 4. Capturing a W5500 reset and VERSIONR read

### What the C5 does at bring-up

ESP-IDF v5.5.4 (`components/esp_eth/src/spi/w5500/esp_eth_mac_w5500.c`, `emac_w5500_init`) runs:

1. `w5500_reset()`: write `MR` (0x0000) = `0x80` (software reset), then read `MR` every 10 ms until
   bit 7 clears. If it never clears within `sw_reset_timeout_ms` (default **100 ms**), it logs
   **`reset timeout`**.
2. `w5500_verify_id()`: read `VERSIONR` (0x0039) every 10 ms until it returns **`0x04`**. Otherwise it logs
   `W5500 version mismatched, expected 0x04, got 0x..`. (The driver's own comment: some units read 0
   right after reset, hence the retries.)

A W5500 SPI frame (variable-length mode, CS framed) is a 16-bit address, an 8-bit control byte
(`BSB[4:0] RWB OM[1:0]`), then data. For the common register block, control is `0x04` for a write
and `0x00` for a read. The W5500 takes SPI mode 0 or 3, MSB first; the mode is set in the app's
`spi_device_interface_config_t` (PSPE's), and ESP-IDF's Ethernet examples use mode 0.

### Analyzer setup (LogicAnalyzer app)

- Channels CH1–CH6 only (keeps the 8-channel mode and the full 128 KB buffer: 131,072 samples).
- **Sample rate at least 8× SCLK.** At 100 MS/s that means SCLK ≤ 12.5 MHz for a clean decode.
  The node-host's SPI clock is PSPE's setting. For this capture, ask PSPE for a bring-up build with
  the W5500 at **1 MHz**, then sample at **10 MS/s**: the 13 ms window then holds the MR write, the
  MR polls and the VERSIONR read in one shot. (At 100 MS/s the window is only 1.3 ms.)
- Trigger: **CH4 (SCSn) falling edge**, about 10% pre-trigger. If the C5 drives RSTn, trigger on
  **CH6 rising** instead and check the reset pulse width against the W5500 datasheet's reset timing.
- Add the **SPI** decoder: CLK = CH1, MOSI = CH2, MISO = CH3, CS = CH4, CPOL 0, CPHA 0 (mode 0; match PSPE's setting), MSB first, 8 bits.
- Arm the capture, then power-cycle or reset the C5.

### What a healthy capture looks like

| # | Frame | MOSI bytes | MISO data byte |
|---|---|---|---|
| 1 | write `MR` = reset | `00 00 04 80` | (ignore) |
| 2 | read `MR` (poll) | `00 00 00 xx` | `00` (bit 7 clear; at most a poll or two of `80` first) |
| 3 | read `VERSIONR` | `00 39 00 xx` | **`04`** |
| 4… | default setup: socket buffer sizes, MAC, PHY config | `00 1E 0C 10`, … | (ignore) |

Ignore MISO during the three header bytes; only the data byte after them counts. SCSn must stay low
for the whole frame and go high between frames.

### Reading a bad capture

| What you see | What it means | Look at |
|---|---|---|
| No SCLK edges, SCSn never low | The C5 never reached the W5500 driver, or drives other pins | C5 boot log, SPI host/pin mux in PSPE's config |
| SCLK/MOSI fine, SCSn never low at the module | Chip-select on the wrong GPIO or not wired | CS pin in the pin map, the wire |
| Frames fine, MISO always `FF` | The W5500 isn't answering: `MR` reads back with bit 7 set, so this is exactly **`reset timeout`** | 3.3 V at the module, RSTn held low, MISO wire, CS reaching the chip |
| Frames fine, MISO always `00` | Reset "passes", then `version mismatched … got 0x00` | MISO shorted or pulled low; chip held in reset |
| MISO bytes shifted or random | Edges sampled wrong | SPI mode (decoder must match the C5's), too fast for the wiring: lower SCLK, check samples per bit |
| SCSn pulses inside a frame | Another device fighting the bus, or a shared CS | Hats on the same bus (one at a time) |
| `VERSIONR` = `04` but no link later | SPI is fine; the fault is PHY/link side | Cable, `PHYCFGR` (0x002E) reads, INTn activity on CH5 |

## 5. C1 UART framing

Two ways to watch the C1 link once its pins are chosen:

**A. Framing and timing (LogicAnalyzer firmware).** Enable CH10 and CH14 (16-channel mode, 65,536
samples). Sample at 16× the baud or more; for long sessions drop the rate. Add the **UART** decoder
on each channel (8N1 unless PSPE's spec says otherwise). Check the idle level (high), the measured
bit time against the configured baud, framing errors, glitches, and gaps between bytes. Trigger on
the first start bit (falling edge) of the direction you care about.

**B. Live byte streams (bridge firmware).** Build the bridge, then flash it (owner's call):

```bash
tools/rp2040_sniffer/build_uart_bridge.sh          # needs arm-none-eabi-gcc, cmake, make, python3
# → build/rp2040_uart_bridge/out/uart_bridge.uf2  (prints its SHA-256)
```

The script fetches pico-uart-bridge **v5.0**, checks the pinned SHA, and builds the
`waveshare_rp2040_zero` target with UART1 RX = GP9 and UART0 RX = GP13 (TX on GP8/GP12, left
unwired). At v5.0 the README's `-DBOARD_UART*_PIN` CMake options don't reach `board.h`, so the
script passes the pins as `CFLAGS` defines and fails if they're missing from the compile flags.
The board shows up as two USB serial ports: open each at the link's baud (the bridge takes the
host's line settings) and you get one direction per port.

**Second console.** Wire the bridge's UART TX/RX to a node's console UART (crossed, shared GND) and
it is a plain USB-serial adapter. That is an active connection, not a tap.

## 6. Not verified

- Nothing on hardware: no RP2040-Zero has been flashed or wired to the rig.
- The LogicAnalyzer release asset name and checksum for ZERO: record them when downloaded.
- The node-host SPI clock and C5 pins (PSPE's unpushed branch), and the C1 pins (owner's hats call).
- Whether a bring-up build at 1 MHz is acceptable to PSPE.
- `build_uart_bridge.sh` was built in a Linux container (arm-none-eabi-gcc 13.2.1): the `.uf2` built
  and the preprocessed source showed the harness pins. It was not run on Windows; use WSL or the
  Pico toolchain there.
