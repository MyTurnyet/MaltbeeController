# MaltBee Control System (MCS)

An embedded railroad control system for model railroad panels, built on ESP32 boards. Three
hardware targets exist, all programming-complete, all awaiting (or partway through) physical
hardware bring-up:

| Target | PlatformIO env | Talks to | Turnouts |
|---|---|---|---|
| ESP32 panel | `esp32dev` | [Loco2MQTT](docs/loco2mqtt-connection-guide.md) over WiFi/MQTT | 12 (3×4 button matrix, one toggle button each) |
| ESP32 node board | `esp32node4` | Loco2MQTT over WiFi/MQTT | 4 (direct-GPIO toggle buttons) |
| ESP32 head board + I2C tiles | `esp32tile32` | Loco2MQTT over WiFi/MQTT | up to 32 (1-4 MCP23017 tiles with Team Digital SRC8-compatible panel connectors; per-channel toggle or two-button input) |

Loco2MQTT is a companion ESP32 device that bridges the layout's LocoNet bus to MQTT via its
own on-device broker, so the boards need no JMRI or computer in the loop.

Built with professional software engineering practices: Test-Driven Development, Hexagonal
Architecture, and Dependency Inversion. The core control logic is testable on a desktop
computer, independent of any specific hardware target — that's also what lets the same
`lib/McsCore`/`lib/McsEsp32` code be shared across all three boards.

## Current Status

**ESP32 panel:** 12 turnouts per board, with bench-serial and captive-portal (wireless)
commissioning, mDNS discovery of the Loco2MQTT broker, multi-panel presence/`nodeId`
collision detection (30-second MQTT heartbeat), and MQTT-triggered identify-blink for finding
a specific physical panel. Two real boards were built and commissioned, but against the
earlier JMRI-over-MQTT design; that verification needs re-running against Loco2MQTT — see
`docs/HARDWARE_BRINGUP_CHECKLIST.md` Part 1. Two firmware requirements in the PCB design
(matrix ghost rejection and a boot-time column self-test, `docs/pcb/turnout-panel-pcb-design.md`
§7) are not implemented yet.

**ESP32 node board:** a smaller, per-cluster alternative to the 12-turnout panel. Its
firmware (`src/esp32node4/main.cpp`) has everything the panel has, adapted to four
direct-GPIO buttons and independent red/green LED GPIOs, plus its own network status and
activity LEDs and a dedicated SETUP button. No board has been built yet; the hardware is at
the PCB-design stage — see `docs/pcb/turnout-node-4ch-pcb-design.md` (§11 for open items)
and `docs/HARDWARE_BRINGUP_CHECKLIST.md` Part 2.

**ESP32 head board + tiles:** a head board with daisy-chained I2C I/O tiles whose
panel-side connectors match the Team Digital SRC8 pinout, so existing SRC8 panel ribbons
plug straight in. Each channel can be a single toggle button or a throw/close pair (set
per channel during commissioning; unconfigured channels default to toggle), and a
channel forgets its confirmed state if Loco2MQTT's 30-second republish isn't heard for
75 seconds. One build (`esp32tile32`) serves 1-4 tiles. PCB layout and hardware bring-up
are outstanding — see `docs/pcb/turnout-tile-pcb-design.md`.

`CLAUDE.md` is the authoritative, currently-maintained architecture description of all
three targets. `docs/superpowers/specs/` and `docs/superpowers/plans/` hold the design
history of each shipped sub-project.

## Requirements

- PlatformIO
- ESP32-WROOM-32 dev board, e.g. an ELEGOO ESP32 development board (for the `esp32dev`
  12-channel panel environment — see `docs/ESP32_Turnout_Panel_Implementation.md` — or the
  `esp32node4` 4-channel node environment, same dev board; no hardware build exists for the
  node board yet, so `esp32node4` is native/build-only for now; `esp32tile32`, the head board,
  uses the same dev board and has no hardware build yet either)
- A Loco2MQTT device reachable on the same WiFi network, for the boards to talk to
- C++17 compiler (for native tests)

## Building and Testing

```bash
# Run all native unit tests
pio test -e native

# Run a specific test suite
pio test -e native -f test_turnout

# Build firmware for the ESP32 panel (the default environment)
pio run -e esp32dev
pio run -e esp32dev --target upload

# Build firmware for the ESP32 node board (no hardware yet - build-only)
pio run -e esp32node4

# Build firmware for the ESP32 head board + tiles (no hardware yet - build-only)
pio run -e esp32tile32

# Serial monitor
pio device monitor
```

On Windows, run `pio test -e native` from Git Bash rather than PowerShell — PowerShell has
produced false `ERRORED` results here (a MinGW runtime DLL/PATH mismatch, not a real failure).

## Architecture

This project uses **Hexagonal Architecture** (Ports & Adapters):

- **Domain Layer:** Pure C++ business logic (Turnout, Button, NodeConfig, LED drivers, etc.)
- **Ports:** Interfaces defining what the domain needs (DigitalInput, Clock, etc.)
- **Adapters:** Hardware implementations (ArduinoDigitalInput, Mcp23017Bank, NvsConfigStore, MqttLink, etc.)
- **Application Layer:** Use cases and coordination (ToggleTurnoutControl, CommissioningSession, MqttPresenceAnnouncer)

Code is split into two in-repo PlatformIO libraries: `lib/McsCore` (the small portable core —
Button, Indicator, Turnout, TurnoutIndicator, the I/O ports and the Arduino GPIO adapters) and
`lib/McsEsp32` (everything else the boards use).
Code shared with other MaltBee projects lives in two external libraries pinned by tag in
`platformio.ini`: [`mcs-core`](https://github.com/MyTurnyet/mcs-core) (the `Clock` port) and
[`mcs-net`](https://github.com/MyTurnyet/mcs-net) (MQTT/WiFi/mDNS links, broker resolution,
`nodeId` collision detection, the Loco2MQTT state listener). Each environment's
`lib_deps` decides what it compiles. The three composition roots are `src/esp32/main.cpp`,
`src/esp32node4/main.cpp` and `src/esp32tile/main.cpp`.

The Arduino is treated as an implementation detail behind the domain layer, not the center
of the design. Domain and application layers compile and run natively (no Arduino required)
for fast test feedback — see `CLAUDE.md` for the full current source layout.

## Project History

This project merged two prior efforts on 2026-07-13:
- **MaltbeeController** — architectural foundation with ports/adapters
- **MaltBee-Control-System** — domain logic for turnouts and routes

It originally centred on an Arduino Mega 2560 panel that talked to LocoNet directly. That
target was removed as obsolete on 2027-01-01, along with the wired-LocoNet library and the
Mega-only code (routes, EEPROM config); it is in git history before the removal commit. See
`internal_documents/archive/` for the original overview and the Mega panel's development plan.

## Development Principles

- **Test-Driven Development**: Write tests first, implement to pass
- **Dependency Inversion**: Domain depends on ports, not concrete hardware
- **Single Responsibility**: Each class has one clear purpose
- **Explicit State**: State changes through methods, not direct mutation
- **No blocking calls**: `loop()` must stay non-blocking via `update()`/`poll()`

## Next Steps

- **ESP32 panel:** re-verify hardware bring-up against Loco2MQTT, including the
  never-exercised presence/collision and identify-blink checks (Part 1). Implement matrix
  ghost rejection and the column self-test before relying on the PCB build.
- **ESP32 node board:** build a board (see the PCB doc's §11 open items), then bring it up
  (Part 2).
- **ESP32 head board + tiles:** finish the PCB layout, then bring it up against the checklist
  in `docs/pcb/turnout-tile-pcb-design.md`.
