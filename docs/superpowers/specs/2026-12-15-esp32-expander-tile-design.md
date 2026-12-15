# ESP32 head board + SRC8-compatible I/O tiles — design

Status: draft for review (2026-12-15). Brainstormed with Paige; sections marked
**(my call)** are proposals the builder or Paige may overturn, not decisions
Paige made.

## Intent and why

The 12-turnout panel board (`docs/pcb/turnout-panel-pcb-design.md`) brings 72
wires (12 turnouts × 6-way pluggable block) plus power to one place. Paige's
pain, in her words: build time, the sheer number of wires leaving one spot
making the board hard to work with, bulky blocks that make installation hard,
and not needing all 12 blocks on every panel. She likes the Team Digital SRC8
(2.2" × 4.0", 8 turnouts, four 10-pin IDC ribbon connectors) because it is
compact and easy to work with. She is also having trouble sourcing RJ12 (and by
extension RJ-style) PCB jacks and wants to drop them, and has a lot of 10-pin
IDC ribbon cable on hand.

Replace the single 12-block board with a **head board** (ESP32 + power + one
I2C bus connector) and one or more **I/O tiles** that speak SRC8's panel-side
connector pinout, so existing SRC8 panel ribbons plug straight in.

## Layout it must serve

| Panel | Turnouts | Tiles |
|---|---|---|
| Yard | 14 | 2 (16 groups, 2 unused) |
| Brewery | 8 | 1 |
| Staging | 8 | 1 |
| Mill | 4 | 1, second chip unpopulated |
| Singles/doubles | 1–2 each | existing node board, or a half-populated tile |

## Goals

- One cable (10-pin IDC ribbon) from head to tiles; tiles daisy-chain.
- Tile panel-side connectors use the SRC8 pinout exactly, so an SRC8 panel's
  existing ribbons and wiring work unchanged.
- A tile is scalable by population: one MCP23017 gives 4 turnouts, two give 8.
- Two buttons (throw/close) and two LEDs (thrown/closed) per turnout, like SRC8.
- No RJ-style jacks anywhere on the new design.
- Reuse existing domain/application code; the new hardware lives in adapters.

## Non-goals / anti-goals

- Not changing the Mega panel, the existing 12-turnout board, or the node board.
- Not supporting hot-plug of tiles, or I2C runs beyond ~2 m.
- Not a failure if: an existing SRC8 panel needs rewiring to work, or a bus
  fault silently leaves a stale LED showing a confirmed state.
- Single-toggle-button behavior is **not** carried over to this board (decided).
  Stations here are always two-button.

## Constraints

- AVR-safe C++ rules apply only to the Mega; ESP32 code may use `std::`.
- Basenames must stay unique across the three `lib/` libraries (CLAUDE.md).
- `main.cpp` stays a composition root; native tests cover all non-hardware logic.
- New channel counts need explicit template instantiations added (CLAUDE.md,
  sub-project #1 note).
- MCP23017: 3 address pins → 8 chips per bus; 25 mA/pin; I2C up to 400 kHz.
- SRC8 wiring facts (manual, §3): each 10-pin connector carries 8 signals, a
  ground (pin 5) and a "+" (pin 6); inputs are grounded by a switch; outputs
  drive LED+resistor to ground (SRC8 uses ≥470 Ω at 5 V).

## Approaches considered

| | Approach | Verdict |
|---|---|---|
| A | Expander on one board + 26-pin ribbon per 8 turnouts | Close second; one big board, not SRC8-pinout-compatible |
| **B** | **Head board + chained I2C I/O tiles (chosen)** | Most modular; matches SRC8 panels |
| C | Shift registers (595/165) chained | Cheaper per pin, but more chips and custom firmware for no panel-side gain |
| D | Keep matrix, swap blocks for IDC headers | Capped at 12 turnouts; yard doesn't fit |
| E | More node boards | Bulky jacks/cables, more ESPs and node IDs |

Paige chose B, with the SRC8-compatible tile rather than a leaner 3-signal tile,
and two buttons per turnout.

## Design

### Topology

```
head (ESP32, 5 V in) --10-pin IDC (I2C bus)--> tile 0 --> tile 1 --> ...
                        each tile: 4× 10-pin IDC to the panel (SRC8 pinout)
```

### Bus ribbon (my call)

10-pin IDC, pin order along the ribbon: `5V, GND, SDA, GND, SCL, GND, INT, GND,
5V, GND`. Grounds interleave the signals to limit crosstalk on flat cable. Tiles
get 5 V and make their own 3.3 V with a small regulator. `INT` is routed but
unused in v1. Head has 4.7 kΩ pull-ups (once, on the head only). Bus clock
100 kHz. Each tile has two parallel bus connectors (IN/OUT) so it can chain
either with mid-ribbon crimps or tile-to-tile cables.

### Tile (my call on the specifics)

- **Chip A** (MCP23017): inputs 1–8 and outputs 1–8 (groups 1–4). Wired to
  panel connectors "Inputs 1–8" and "Outputs 1–8".
- **Chip B** (optional): inputs 9–16 and outputs 9–16 (groups 5–8), wired to
  "Inputs 9–16" and "Outputs 9–16".
- **Pin roles (revised 2026-12-15, decided with Paige):** GPA7 and GPB7 are
  output-only on the MCP23017 (datasheet DS20001952 rev D and later), so the
  original "GPA = 8 inputs, GPB = 8 outputs" split cannot be used. Per chip,
  inputs are GPA0–6 plus GPB0 (GPB0 carries the 4c close button), and outputs
  are GPA7 (the 1t thrown LED) plus GPB1–7. Full table:
  `docs/pcb/turnout-tile-pcb-design.md` §3.2.
- Populating only chip A (and its two connectors) gives a 4-turnout tile.
- Panel connector pinout per SRC8 manual §3.4: pins 1–4 and 7–10 are signals
  1–4 / 5–8, pin 5 is ground, pin 6 "+" is left **unconnected** (verify no
  existing panel uses it). Signal order along a connector is
  `1t 1c 2t 2c - + 3t 3c 4t 4c`, where "t" = throw button / thrown (red) LED
  and "c" = close button / closed (green) LED.
- Inputs: 10 kΩ external pull-ups per input (MCP internal ~100 kΩ is too weak for
  long panel runs; same practice as the existing panel board). Inputs close to
  ground via the panel switch.
- Outputs: a footprint in series with every output (16 per chip), populated per
  tile build: **0 Ω links** when the panel already carries in-line resistors (all
  existing SRC8 panels, confirmed by Paige), or **~470 Ω** for new panels so LEDs
  can be wired bare. Never populate both, or LEDs go dim (series resistance
  adds). Chosen per tile at assembly, not per connector. Expect green LEDs (higher forward voltage) to run dimmer at 3.3 V than at the SRC8's 5 V with a ≥470 Ω
  resistor; verify on the bench.
- Addressing: chip A = `0x20 + 2n`, chip B = `0x20 + 2n + 1`, where `n` (0–3) is
  set by two solder jumpers per tile. Max 4 tiles / 32 turnouts per head.

### Firmware

All new native-testable logic; only the I2C shim is hardware-guarded.

- Port `I2cPort` (read/write a register on a 7-bit address); adapter
  `TwoWireI2cPort` (`#ifdef ARDUINO`); test double `FakeI2cPort`.
- `Mcp23017Bank` (one chip): configures IODIR/GPPU at `begin()`, caches the
  inputs per tick, writes the output latches only when dirty, exposes `ok()`
  after any NACK. Mirrors `MatrixScanner`'s cache-then-forward pattern. Its
  public bit numbers are logical signals 0–7 in SRC8 order; it owns the
  logical-to-physical pin table for the GPA7/GPB0 swap above, held in
  `Mcp23017PinMap` (implemented 2026-12-15, see the board doc §4).
- `ExpanderDigitalInput` / `ExpanderDigitalOutput`: forward to one bit of a
  bank's cache, mirroring `MatrixDigitalInput`/`LedPairOutput`.
- Station: reuse `IndependentLedPairDriver` + `IndependentLedPairOutput` for the
  red/green LEDs (unconfirmed blink and identify overlay come free), and the
  existing McsCore `TurnoutControl` (the Mega's two-button throw/close control)
  rather than the ESP32's `ToggleTurnoutControl`. A new composition helper builds
  one turnout's stack from a config row (two inputs, two outputs).
- Channel count: new templated aliases for the new board's channel count; builder
  chooses N (16 covers the yard; 32 covers the maximum) and adds the explicit
  instantiation lines.
- New `[env:esp32tile]` and `src/esp32tile/main.cpp` composition root, wiring
  MQTT/WiFi/commissioning/presence/identify/status the same way the node board's
  root does. Only the button, LED and station wiring differs.
- Fault behavior: if a bank reports `!ok()`, its buttons read inactive, its
  stations call `clearIndicator()` (unconfirmed blink), and one serial line is
  logged per fault.
- Polling cadence: every `loop()` tick, but bank refresh at most every ~5 ms. 8
  chips at 100 kHz take roughly 5 ms to read.

## Left to the builder

- PCB layout, connector part numbers, regulator choice, board outline.
- The exact value of N and whether tile count is compile-time or configured.
- Where `Mcp23017Bank` lives (`McsEsp32/adapters` vs a new library).
- Whether `INT` gets used later to cut polling.
- Documenting the new board in `docs/pcb/` and updating `CLAUDE.md`.

## Calls made after the builder check (my calls, flag if wrong)

- **One `nodeId` and one `NodeConfig` per head**, one LocoNet address per
  channel. Build N=8 and N=16 aliases (yard needs 16); N=32 is not built until a
  panel needs it.
- **`TurnoutControl` is compatible as-is:** it takes two `Button&` and a
  `TurnoutIndicator&`, which is built from two `Indicator`s — exactly how the
  ESP32 `ToggleTurnoutStation` already uses it. No adapter layer needed.
- **Unconfirmed state:** keep the existing red/green alternating blink (the node
  board's decision), not both-off.
- **Fault wording:** a bus fault falling back to `clearIndicator()` wins; the
  "stale LED" anti-goal means that must not be skipped. On recovery from a NACK,
  the bank rewrites IODIR/GPPU and the output latch. A tile that power-cycles
  therefore recovers without a head reboot.
- **Timing:** reading 8 chips at 100 kHz is roughly 5–8 ms. Acceptable for
  buttons; `INT` stays unused in v1 and 400 kHz is a fallback if latency
  disappoints on the bench.
- **Power:** LEDs run ~2–3 mA each (not 25 mA), so a full tile is well under
  100 mA, and four tiles fit on two 5 V ribbon conductors.
- **Input protection:** a series 100 Ω plus the 10 kΩ pull-up on each input; no
  TVS in v1. Panel runs assumed under 1 m.
- **Identity:** same `panel/<nodeId>/...` topics and `kFirmwareVersion`, with
  MQTT client ID prefix `maltbee-tile-` + MAC4. Cross-family `nodeId`
  collision detection applies as on the node board.
- **Head pins:** builder picks SDA/SCL (default 21/22), BOOT and SETUP buttons,
  and the network/activity LEDs, mirroring the node board's choices where free.

## Open question for Paige

Are the LEDs on your existing SRC8 panels wired from an output, through a
resistor, to the shared ground (pin 5), as in the SRC8 manual's diagram? Or do
any panels wire LEDs to pin 6 ("+") instead? Pin 6 stays unconnected on the
tile unless a panel needs it, and wiring to "+" would invert output logic.
