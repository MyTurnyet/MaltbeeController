# Decision Record: Tile Panel Controls

| | |
|---|---|
| Status | Accepted, 2026-12-16 (Paige) |
| Scope | `esp32tile` (head board + SRC8-compatible MCP23017 I/O tiles, up to 4 tiles / 32 turnouts) |
| Out of scope | 12-channel panel board and 4-channel node board (no longer planned; code stays and must keep building) |
| Related | `docs/pcb/turnout-tile-pcb-design.md` sections 3.2, 3.4, 6; `ExpanderTurnoutStation`; `TileChannelMap` |

## 1. Context

- **Panel space is the main constraint.** Two buttons plus a red and a green LED cost
  four panel holes per turnout. Yard ladders and crossovers multiply that quickly.
- **The system is bidirectional.** Buttons only send commands. LEDs show the state
  reported back over MQTT, never the button press. Layout state changes from other
  sources (JMRI, throttles, routes) also reach the LEDs.
- **The tile already has two inputs and two outputs per channel** (SRC8 pinout
  `1t 1c 2t 2c - + 3t 3c 4t 4c`; inputs active-low to ground, outputs active-high,
  LED return on pin 5). Existing SRC8 panels use two buttons.
- **Unknown state is real.** Until the first state message arrives, and after the
  station clears its indicator (MQTT down, nodeId collision, invalid config, I2C bank
  fault), the station shows the red/green alternating blink. (The board doc once said
  Loco2MQTT does not replay state; it republishes every 30 s, see open question 1.)

## 2. Decisions

### D1. Tile hardware keeps two inputs and two outputs per channel

No change to the tile's channel count or connector. Every channel can run either input
mode (D3), and existing SRC8 panels keep working.

### D2. Default control for an isolated turnout: one button plus one red/green LED

Two panel holes instead of four.

- One momentary pushbutton, wired to the channel's `t` input. The `c` input is left
  unconnected (its 10 kΩ pull-up holds it inactive).
- One **3-lead common-cathode red/green LED**: red anode to the `t` output, green anode
  to the `c` output, common cathode to pin 5 (ground). Resistor footprints per section
  3.4, unchanged. This matches the tile's existing active-high outputs, so no
  firmware polarity change is needed. Both outputs on gives amber.
- Common-anode LEDs and illuminated buttons with common-anode LEDs are **not** supported
  by this decision (they would need inverted outputs).

### D3. Input mode is chosen per channel

Two modes:

- **TwoButton** (existing behavior): throw input sends Thrown, close input sends Closed.
- **Toggle**: the throw input is the single button; the close input is ignored.

The mode is stored per channel in `NodeConfig` and set through commissioning (serial and
captive portal). **Default is Toggle** for a board that has never been configured
(changed from TwoButton on 2026-12-28). A board configured before modes existed still
loads as TwoButton, so its throw/close panel behaves exactly as before.

### D4. Toggle semantics

- A press publishes an **absolute** target: the opposite of the last **confirmed**
  position. The MQTT command stays `THROWN`/`CLOSED`, never "toggle", so a duplicated
  or retried message is harmless.
- Repeated presses before feedback arrives send the **same** target (no alternating).
- **When the position is unknown, a press sends Closed.** Rationale: state arrives only
  on change or on Loco2MQTT's 30 s republish, so "ignore presses while unknown" could
  leave a turnout unoperable from the panel for up to 30 s, or indefinitely if no
  state ever arrives for it. Closed is the conservative default, and the resulting
  feedback resolves the unknown state.
- **Clearing the indicator also forgets the confirmed position**, so the button always
  acts on what the operator can see on the LEDs.

### D5. Crossovers: one control and one indicator per crossover

Direction accepted. Where the pairing lives (one address on the server side vs. one tile
channel commanding two addresses) is **open** and is a separate change.

### D6. Yard ladders: route buttons instead of per-turnout controls

One button and one indicator per yard track; a press lines every turnout on the way.
For a ladder with 6 turnouts and 7 tracks, that is about 14 holes instead of 24. Where
routes live (JMRI/server routes vs. firmware `Route`) is **open** and is a separate
change.

### D7. MCP23017 GPA7/GPB7 workaround (pin role swap)

GPA7 and GPB7 may be output-only on current MCP23017 silicon. Keep the MCP23017 and swap
two pin roles on **each chip**:

| Signal | Before | After |
|---|---|---|
| 4c close-button input | GPA7 | **GPB0** |
| 1t thrown-LED output | GPB0 | **GPA7** |

Result per chip: inputs GPA0-6 + GPB0; outputs GPA7 + GPB1-7.
`IODIRA = 0x7F`, `IODIRB = 0x01`, `GPPUA = 0x7F`, `GPPUB = 0x01`.
All other signals keep their pins. The SRC8 connector pinout does not change; only
the chip-to-connector routing does.

## 3. Consequences

- **Panel:** 2 holes per isolated turnout instead of 4. Crossovers and ladders get
  cheaper once D5 and D6 are implemented.
- **Firmware:** a per-channel input-mode strategy behind one interface, replacing the
  idea of separate station classes. `NodeConfig`, NVS storage, the serial command set and
  the captive-portal form each gain one per-channel field. Stored configs without the
  field must load as TwoButton; a never-configured board loads as Toggle.
- **Firmware (D7):** `TileChannelMap` can no longer assume one bit number shared by GPA
  inputs and GPB outputs. `Mcp23017Bank` must configure, read and write both ports and
  check both IODIR registers on read-back.
- **PCB:** the section 3.2 pin table changes and the GPA7/GPB7 warning is resolved.
  Layout routing for the 1t and 4c signals differs from the original plan.
- **Operation:** in Toggle mode, a press while the state is unknown may move a turnout to
  Closed even if the operator expected Thrown. Accepted: it lets the operator act without
  waiting for the next republish, and the LEDs show the result.

## 4. Open questions

1. **Resolved 2026-12-16: periodic state publishing.** Paige confirmed Loco2MQTT
   publishes each turnout's state to `loconet/turnout/<address>/state` every 30 s and
   on change, not retained. Implemented: a per-station staleness timeout of 75 s
   (2.5 intervals, so one lost message is tolerated). No state message for that long
   makes the position unknown, which clears the indicator to the alternating blink;
   a Toggle press then sends Closed (D4). `StateFreshness`, `ExpanderStationSettings`
   and `STATE_STALE_AFTER_MS` in `src/esp32tile/main.cpp`.
2. Where crossover pairing (D5) and ladder routes (D6) are implemented.
3. Bench-check the 3-lead LED's green brightness at 3.3 V and pick the resistor value
   (section 3.4).
4. Confirm against the current MCP23017 datasheet that GPB0 as an input and GPA7 as an
   output are both safe (D7 assumes so).
