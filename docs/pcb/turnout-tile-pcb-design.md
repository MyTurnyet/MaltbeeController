# MaltBee Head Board and SRC8-Compatible I/O Tiles — Design Document

Design record for the head board plus I/O tile family: one ESP32 head board
and one or more daisy-chained I2C expander tiles whose panel-side connectors
use the Team Digital SRC8 pinout, so existing SRC8 panel ribbons plug in
unchanged. Rationale and alternatives considered are in
`../superpowers/specs/2026-12-15-esp32-expander-tile-design.md`; the firmware
plan is `../superpowers/plans/2026-12-15-esp32-expander-tile.md`.

**Status:** one firmware build, `esp32tile32`, for 1 to 4 tiles (Flash
86.3%, sizes in `CLAUDE.md`). **PCB layout, connector part numbers, regulator
choice and board outline are outstanding** and left to the builder. Nothing
here has been verified on hardware.

Related documents:
- `tile-panel-controls-decision.md` — decisions D1-D7 on panel controls: the one-button-plus-bicolor-LED wiring (section 3.7), per-channel input mode, toggle semantics and the GPA7/GPB7 pin swap
- `turnout-node-4ch-pcb-design.md` — the 4-turnout node board; the head board mirrors its status/setup/power choices where free
- `turnout-panel-pcb-design.md` — the 12-turnout matrix board this family replaces for new panels

---

## 1. Summary

| Property | Value |
|---|---|
| Turnouts per tile | 8 (two MCP23017 populated), or 4 (chip A only) |
| Tiles per head | Up to 4 (32 turnouts); firmware instantiates 1 and 2 tiles (8 / 16 channels) |
| Bus | I2C, 100 kHz, 10-pin IDC ribbon, 4.7 kΩ pull-ups on the head only |
| Tile panel side | 4 × 10-pin IDC, SRC8 pinout |
| Power | 5 V from the ribbon; each tile makes its own 3.3 V |
| Buttons / LEDs | Two buttons (throw/close) and two LEDs (thrown/closed) per turnout, off-board on the panel |
| Not supported | Hot-plug of tiles, I2C runs beyond ~2 m, RJ-style jacks |

---

## 2. Head board

Contains the ESP32 dev kit, 5 V input, the single set of I2C pull-ups, one bus
connector, and the status/setup parts mirrored from the node board.

```
 5 V in --+--> ESP32 dev kit (3.3 V from its own regulator)
          |
          +--> bus connector pins 1 and 9
 GPIO21 (SDA) --[4.7k to 3.3 V]--> bus pin 3
 GPIO22 (SCL) --[4.7k to 3.3 V]--> bus pin 5
 GPIO0  BOOT button \  either, 3 s hold + release
 GPIO16 SETUP button/  = wireless setup
 GPIO18 network status LED     GPIO17 activity LED
```

Firmware defaults (`src/esp32tile/main.cpp`): SDA 21, SCL 22, BOOT 0, SETUP 16,
network LED 18, activity LED 17. Pins are the builder's to change.

### 2.1 Bus connector pinout (10-pin IDC, ribbon order)

| Pin | Signal | Pin | Signal |
|---|---|---|---|
| 1 | 5 V | 6 | GND |
| 2 | GND | 7 | INT (routed, unused in v1) |
| 3 | SDA | 8 | GND |
| 4 | GND | 9 | 5 V |
| 5 | SCL | 10 | GND |

Grounds interleave the signals to limit crosstalk on flat cable. Both 5 V pins
carry power.

---

## 3. Tile

```
 bus IN  ----+---- bus OUT   (two parallel connectors, same pinout, for chaining)
             |
        5 V -> 3.3 V regulator
             |
   +---------+----------+
 chip A (0x20+2n)     chip B (0x21+2n, optional)
  8 in    8 out         8 in    8 out      (pin roles: section 3.2)
   |        |             |        |
 "Inputs 1-8" "Outputs 1-8"   "Inputs 9-16" "Outputs 9-16"
  (2 IDC)     (2 IDC)          (2 IDC)       (2 IDC)
```

Populating only chip A and its two connectors gives a 4-turnout tile.

### 3.1 Address jumpers

Two solder jumpers per tile set `n` (0-3). Chip A = `0x20 + 2n`, chip B =
`0x20 + 2n + 1`. The MCP23017's A2/A1/A0 pins are wired so that A0 selects
chip A vs B on the board and A2:A1 carry `n` from the jumpers.

| Tile `n` | Jumper A2:A1 | Chip A | Chip B |
|---|---|---|---|
| 0 | 00 | 0x20 | 0x21 |
| 1 | 01 | 0x22 | 0x23 |
| 2 | 10 | 0x24 | 0x25 |
| 3 | 11 | 0x26 | 0x27 |

(A0 is tied low on chip A and high on chip B. Which jumper is "A1" vs "A2" is a
layout choice; only the resulting addresses matter to firmware.)

### 3.2 MCP23017 pin to SRC8 connector pin

SRC8 connector order along the ribbon is `1t 1c 2t 2c - + 3t 3c 4t 4c`: pin 5
is ground, pin 6 ("+") is **left unconnected**. "t" = throw button / thrown
(red) LED, "c" = close button / closed (green) LED. Inputs are active-low
(switch to ground); outputs are active-high (LED lit when the pin is high).

**GPA7 and GPB7 are output-only on the MCP23017** (decided 2026-12-15, see
3.2.1). Each chip still needs 8 inputs and 8 outputs, so one input and one
output trade places: the 4c close button moves from GPA7 to GPB0, and the 1t
thrown LED moves from GPB0 to GPA7. Every other pin keeps its role. On the DIP
package GPB0 is pin 1 and GPA7 is pin 28, directly opposite each other at the
notch end, so the swap costs no extra routing.

Per chip:

| Logical signal (SRC8 order) | Input pin | Output pin |
|---|---|---|
| 0 = 1t | GPA0 | **GPA7** |
| 1 = 1c | GPA1 | GPB1 |
| 2 = 2t | GPA2 | GPB2 |
| 3 = 2c | GPA3 | GPB3 |
| 4 = 3t | GPA4 | GPB4 |
| 5 = 3c | GPA5 | GPB5 |
| 6 = 4t | GPA6 | GPB6 |
| 7 = 4c | **GPB0** | GPB7 |

Direction registers that follow from this: IODIRA = `0x7F` (GPA0-6 in, GPA7
out), IODIRB = `0x01` (GPB0 in, GPB1-7 out), GPPUA = `0x7F`, GPPUB = `0x01`.

Firmware maps channel index `c` (0-based) to tile `c / 8`, chip `(c % 8) / 4`,
throw signal `2 * (c % 4)`, close signal `throw signal + 1` (`TileChannelMap.h`).
Those are the **logical** signal numbers in the left column above;
`Mcp23017Bank` owns the translation from logical signal to physical port and
bit, so `TileChannelMap` does not change (see section 4).

| Chip | MCP pin | DIP pin | Connector | SRC8 pin | Signal | Channel in tile (1-based) |
|---|---|---|---|---|---|---|
| A | GPA0 | 21 | Inputs 1-8 | 1 | 1t throw button | 1 |
| A | GPA1 | 22 | Inputs 1-8 | 2 | 1c close button | 1 |
| A | GPA2 | 23 | Inputs 1-8 | 3 | 2t throw button | 2 |
| A | GPA3 | 24 | Inputs 1-8 | 4 | 2c close button | 2 |
| A | GPA4 | 25 | Inputs 1-8 | 7 | 3t throw button | 3 |
| A | GPA5 | 26 | Inputs 1-8 | 8 | 3c close button | 3 |
| A | GPA6 | 27 | Inputs 1-8 | 9 | 4t throw button | 4 |
| A | **GPB0** | 1 | Inputs 1-8 | 10 | 4c close button | 4 |
| A | **GPA7** | 28 | Outputs 1-8 | 1 | 1t thrown LED | 1 |
| A | GPB1 | 2 | Outputs 1-8 | 2 | 1c closed LED | 1 |
| A | GPB2 | 3 | Outputs 1-8 | 3 | 2t thrown LED | 2 |
| A | GPB3 | 4 | Outputs 1-8 | 4 | 2c closed LED | 2 |
| A | GPB4 | 5 | Outputs 1-8 | 7 | 3t thrown LED | 3 |
| A | GPB5 | 6 | Outputs 1-8 | 8 | 3c closed LED | 3 |
| A | GPB6 | 7 | Outputs 1-8 | 9 | 4t thrown LED | 4 |
| A | GPB7 | 8 | Outputs 1-8 | 10 | 4c closed LED | 4 |
| B | GPA0 | 21 | Inputs 9-16 | 1 | 1t throw button | 5 |
| B | GPA1 | 22 | Inputs 9-16 | 2 | 1c close button | 5 |
| B | GPA2 | 23 | Inputs 9-16 | 3 | 2t throw button | 6 |
| B | GPA3 | 24 | Inputs 9-16 | 4 | 2c close button | 6 |
| B | GPA4 | 25 | Inputs 9-16 | 7 | 3t throw button | 7 |
| B | GPA5 | 26 | Inputs 9-16 | 8 | 3c close button | 7 |
| B | GPA6 | 27 | Inputs 9-16 | 9 | 4t throw button | 8 |
| B | **GPB0** | 1 | Inputs 9-16 | 10 | 4c close button | 8 |
| B | **GPA7** | 28 | Outputs 9-16 | 1 | 1t thrown LED | 5 |
| B | GPB1 | 2 | Outputs 9-16 | 2 | 1c closed LED | 5 |
| B | GPB2 | 3 | Outputs 9-16 | 3 | 2t thrown LED | 6 |
| B | GPB3 | 4 | Outputs 9-16 | 4 | 2c closed LED | 6 |
| B | GPB4 | 5 | Outputs 9-16 | 7 | 3t thrown LED | 7 |
| B | GPB5 | 6 | Outputs 9-16 | 8 | 3c closed LED | 7 |
| B | GPB6 | 7 | Outputs 9-16 | 9 | 4t thrown LED | 8 |
| B | GPB7 | 8 | Outputs 9-16 | 10 | 4c closed LED | 8 |

Pin 5 of every panel connector is ground; pin 6 is unconnected. Spot check
against `TileChannelMap.h`: channel index 15 is tile 1, chip B, throw signal 6,
close signal 7: inputs GPA6 and GPB0, outputs GPB6 and GPB7 of tile 1's chip B
(SRC8 pins 9 and 10, turnout 4 on the second connector pair), channel 8 of that
tile.

#### 3.2.1 Why GPA7/GPB7 are outputs only

Microchip's MCP23017 datasheet (DS20001952) lists GPA7 and GPB7 as output-only
for the MCP23017 from **revision D (June 2022)** on; the current revision E
(2026) keeps that wording in the first "Features" bullet on page 1. Revision C
(2016) and earlier, still served by many distributors, show all 16 pins as
bidirectional. The part number did not change, so parts bought today must be
treated as revision D/E silicon whatever an older chip does on the bench.
Microchip does not give a reason in the datasheet. The SPI part (MCP23S17) is
not affected; it was not chosen because SPI needs a chip-select per chip on the
shared ribbon.

Alternatives considered (2026-12-15): this pin swap (chosen, smallest change,
same part, same footprint); a TCA9555-class expander (no output-only pins, but a
different register map needing its own bank adapter, and mostly SMD); the
MCP23S17 (rejected, see above).

### 3.3 Input circuit

Per input: panel switch to ground; 10 kΩ pull-up to 3.3 V at the tile (the
MCP23017's internal ~100 kΩ is too weak for long panel runs; firmware also
enables the internal pull-up, which is harmless in parallel); and a 100 Ω series
resistor between the connector pin and the MCP23017 pin. No TVS in v1; panel runs
are assumed under 1 m.

```
 3.3 V --[10k]--+
                +--[100R]-- input pin           connector pin --- switch --- GND
 connector pin -+
```

### 3.4 Output circuit and resistor footprints

Every output (8 per chip, 16 per tile) has a series resistor footprint between the MCP23017
pin and the connector pin, populated per tile build:

| Build | Populate | When |
|---|---|---|
| 0 Ω links | 0 Ω in every footprint | Panel already carries in-line LED resistors (all existing SRC8 panels, confirmed) |
| ~470 Ω | 470 Ω in every footprint | New panels with bare LEDs wired directly to the connector |

**Never populate both** (series resistance adds and LEDs go dim). Chosen per
tile at assembly, not per connector. LEDs return to the shared ground on pin 5.

Bench-check required: the SRC8 drives LEDs from 5 V through at least 470 Ω; this
tile drives them at 3.3 V, so expect dimmer LEDs, green especially (higher forward
voltage). Verify brightness on the bench before committing a resistor value.

### 3.5 MCP23017 support circuitry and power input

Per chip:

- **RESET** tied high through 10 kΩ to 3.3 V (a floating RESET gives random
  resets; firmware's IODIRB read-back would catch one, but it must not happen).
- **A0/A1/A2** each need a defined default level: a pull-down to GND with a
  solder jumper to 3.3 V, or a 3-pad solder jumper. Never leave an address pin
  floating (see 3.1 for which pins carry `n`).
- **100 nF decoupling** capacitor at each chip's supply pins.

Head board and tile pins:

- BOOT (GPIO0) and SETUP (GPIO16) buttons are wired to GND and use the ESP32's
  internal pull-up (no external resistor).
- Status and activity LEDs (GPIO18, GPIO17) are active-high, each with a series
  resistor to GND.
- Input protection should mirror the node board's power section
  (`turnout-node-4ch-pcb-design.md`): PTC fuse, series Schottky for
  reverse-polarity protection, TVS after the Schottky, bulk capacitor + 100 nF.

### 3.6 Power budget

LEDs run roughly 2-3 mA each, not the MCP23017's 25 mA/pin limit. A full tile is
well under 100 mA at 5 V, so four tiles fit on the two 5 V conductors of the bus
ribbon.

---

### 3.7 Panel wiring: one button and one red/green LED per turnout

Decision D2 in `tile-panel-controls-decision.md`. The default for an isolated
turnout uses two panel holes instead of four. The tile does not change; only
the panel wiring and one per-channel setting do.

| Connector signal | Wire to |
|---|---|
| `t` input | One momentary pushbutton (other side to ground) |
| `c` input | Nothing. Its 10 kΩ pull-up holds it inactive |
| `t` output | Red anode of a 3-lead common-cathode red/green LED |
| `c` output | Green anode of the same LED |
| Pin 5 (ground) | The LED's common cathode |

- Red means thrown, green means closed, and the red/green alternating blink
  means unconfirmed. Both outputs on would show amber; the firmware never does that.
- Resistor footprints per section 3.4, unchanged. The outputs are active-high,
  so no firmware polarity change is needed.
- **Common-anode LEDs, and illuminated buttons with common-anode LEDs, are not
  supported.** They would need inverted outputs.
- **The channel's input mode must be toggle.** That is the default on a board
  that has never been configured. A board configured with older firmware keeps
  two-button (throw input sends Thrown, close input sends Closed) until its
  mode is changed. A channel wired with two buttons needs two-button:
  - Serial: `turnout <n> mode toggle|two-button`, then `save` and `reboot`.
    `show` prints every channel's mode.
  - Captive portal: each turnout has a Mode select (two-button/toggle).
  - The mode is read at boot, so a change takes effect after the reboot.
- **Toggle behaviour (D4):** a press sends the opposite of the last
  *confirmed* position as an absolute `THROWN`/`CLOSED` command. Repeated
  presses before feedback send the same target. With the position unknown
  (LEDs blinking), a press sends `CLOSED`. A channel whose indicator is
  cleared (MQTT down, collision, bank fault) forgets its confirmed position,
  and so does one that hears no state message for 75 s (Loco2MQTT republishes
  every 30 s). This timeout applies in both modes.

## 4. Firmware notes affecting the hardware

- Bank refresh at most every 5 ms per `loop()` tick; reading 8 chips at 100 kHz
  takes roughly 5-8 ms. 400 kHz is the fallback if latency disappoints.
- A chip that stops answering makes its buttons read inactive, its LEDs fall back
  to the unconfirmed red/green blink, and logs one serial line. On recovery the
  chip's IODIR/GPPU and output latches are rewritten, so a power-cycled tile
  recovers without a head reboot.
- **Firmware implements the 3.2 pin swap (done 2026-12-15).** Only
  `Mcp23017Bank` changed; nothing above it did:
  - Its public interface stays in logical signal numbers 0-7 (SRC8 order).
    `Mcp23017PinMap` (`lib/McsEsp32/src/domain/Mcp23017PinMap.h`) holds the
    fixed logical-to-physical table from 3.2 and derives the register masks.
  - Init writes IODIRA `0x7F`, IODIRB `0x01`, GPPUA `0x7F`, GPPUB `0x01`, then
    OLATA and OLATB.
  - Inputs come from GPIOA (bits 0-6) and GPIOB (bit 0); GPIOA bit 7 and GPIOB
    bits 1-7 are output levels and are ignored. Outputs go to OLATA (bit 7)
    and OLATB (bits 1-7), each written only when its own latch is dirty.
  - Brown-out read-back: IODIRA must read `0x7F` and IODIRB `0x01`
    (power-on reset value is `0xFF` for both). Either mismatch is a fault,
    so the next refresh re-initializes the chip.
  - Bus cost per refresh is four register reads (GPIOA, GPIOB, IODIRA,
    IODIRB), up from two. If that hurts, GPIOA and GPIOB are adjacent registers and can be
    read in one sequential transfer, which needs a multi-byte read on
    `I2cPort`.
  - `TileChannelMap`, `ExpanderDigitalInput`/`Output` and
    `ExpanderTurnoutStation` are unchanged, and their test suites pass
    unedited.
- Channel numbering is fixed by chip population: a 4-turnout tile (chip A only)
  still counts as 8 channels in firmware; channels 5-8 of that tile read
  inactive and log a fault for chip B.

---

## 5. Bring-up checklist

1. **Power.** Head and one tile on 5 V, no ribbon connected to panels. Check 5 V
   at the tile regulator input and 3.3 V at the MCP23017 supply pins; current well
   under 100 mA.
2. **Chip ACK.** Run an `i2cdetect`-style scan (any I2C scanner sketch on the head's
   SDA/SCL) and confirm 0x20 (and 0x21 if chip B is fitted) answer for tile 0.
   Repeat per tile after setting its jumpers.
3. **One button.** With the head flashed and serial attached, press one throw
   button; confirm the command appears (activity LED flashes; MQTT publish on
   `loconet/turnout/<address>/set` if commissioned).
4. **One LED.** Confirm an LED lights from the expected output pin (see the 3.2
   table; 1t is on GPA7, the rest on GPB1-7) and its brightness at 3.3 V is
   acceptable for the chosen resistor footprint. Also press the 4c close button
   of turnout 4 and confirm it registers, since it is the one input on GPB0.
   For a one-button channel (section 3.7), set `turnout <n> mode toggle`,
   save, reboot, and confirm successive presses alternate the turnout once
   each state message arrives.
5. **Collision.** Commission a second head with the same `nodeId`; within ~30 s
   both lock out buttons and the network LED fast-blinks.
6. **Fault recovery (bench only).** Hot-unplug is a spec non-goal, so this is a
   bench check, not a supported field operation. A tile is powered from the
   ribbon, so unplugging it powers it off: its LEDs go dark (they do not blink)
   and the head logs one "I2C fault on tile N chip X" serial line. Pulling a
   mid-chain cable cuts off every downstream tile too, so test with the LAST
   tile in the chain. After replug the firmware reinitializes the chip
   ("I2C recovered" line, no head reboot), but the LEDs show the unconfirmed
   alternating blink until the next state message arrives for each turnout.
   Loco2MQTT republishes every turnout's state every 30 s, so every LED should
   settle within 30 s without touching a button.
7. **State timeout.** With a turnout showing a steady colour, stop Loco2MQTT
   (or disconnect it from LocoNet so it stops publishing while the broker stays
   up). Within about 75 s that turnout's LEDs return to the alternating blink.

---

## 6. Open items

- **Resolved 2026-12-15: GPA7/GPB7.** Confirmed output-only in the current
  datasheet. Mitigation chosen: swap the 4c close-button input onto GPB0 and
  the 1t thrown-LED output onto GPA7 (section 3.2, 3.2.1). The matching
  `Mcp23017Bank` firmware change (section 4) is done.

- PCB layout, connector part numbers, regulator choice, board outline (builder).
- Whether any existing panel wires LEDs to pin 6 ("+") instead of ground; pin 6
  stays unconnected and such a panel would need inverted output logic.
- Use of `INT` to cut polling (not v1).
- Hardware verification of everything above.
