# ESP32 Head Board + SRC8-Compatible I/O Tiles Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Firmware and board documentation for an ESP32 head board that drives 8–16 two-button turnouts through chained MCP23017 I/O tiles with SRC8-pinout panel connectors.

**Architecture:** A new `I2cPort` port plus a portable `Mcp23017Bank` (one chip, cached inputs, dirty-flushed outputs, fault/recovery) feeds thin `ExpanderDigitalInput`/`ExpanderDigitalOutput` adapters. A portable `ExpanderTurnoutStation` composes the existing two-button `TurnoutControl` with `IndependentLedPairDriver`. A new `src/esp32tile/main.cpp` composition root, built as two environments (1 tile = 8 channels, 2 tiles = 16), mirrors the node board's root. Only `TwoWireI2cPort` touches Arduino.

**Tech Stack:** C++17, PlatformIO (`native` Catch2 tests, `espressif32`), MCP23017 over I2C.

**Spec:** `docs/superpowers/specs/2026-12-15-esp32-expander-tile-design.md`

## Status (2026-12-15): implemented and merged to `main` (`d126ff3`)

All 8 tasks done; 64/64 native suites pass; `esp32tile8` builds (flash 85.7%). Deviations and open items:

- **Task 6 partial:** the N=16 `BasicLoco2MqttFeedbackSource` instantiation and its N=16 feedback test were deferred. Pinned `mcs-net` v0.2.0 lacks `BasicLoco2MqttStateSource<16>`, so `esp32tile16` does not link. Fix: add the instantiation in `mcs-net`, tag, bump the pin in `platformio.ini`, then add the `<16>` line and test.
- **GPA7/GPB7 resolved (2026-12-15):** both are output-only on the MCP23017 (datasheet rev D and later). Pin roles now swap the 4c close-button input onto GPB0 and the 1t thrown-LED output onto GPA7 (`docs/pcb/turnout-tile-pcb-design.md` §3.2). **Follow-up firmware task, done 2026-12-15:** `Mcp23017Bank` now owns the logical-to-physical pin table (IODIRA `0x7F`, IODIRB `0x01`, GPPUA `0x7F`, GPPUB `0x01`; inputs from GPIOA bits 0–6 and GPIOB bit 0; outputs to OLATA bit 7 and OLATB bits 1–7; IODIRB read-back expects `0x01`). Tasks 2 and 5 below describe the original GPA-in/GPB-out mapping as first implemented; the follow-up replaced it, with the table in `Mcp23017PinMap` and its own suite `test_mcp23017_pin_map`.
- **Added in the fix wave (not in the original plan):** IODIRB read-back brown-out detection in `Mcp23017Bank`; PCB doc support circuitry (RESET, A0-A2, decoupling) and corrected bring-up step 6.
- **Parked minors:** no tests for channels 16/31 or a range guard in `TileChannelMap`; `static_assert` allows 3-4 tiles but only `<8>`/`<16>` are instantiated; `Wire.begin()` result ignored; buttons live in `WirelessSetup` on the tile root; `RegisterWrite` is a global name in `FakeI2cPort.h`; no tests for post-init partial failure or the retry interval in `Mcp23017Bank`.
- Outstanding: PCB layout, hardware bring-up.

**Scope note:** KiCad schematic/layout is **not** part of this plan; Task 8 produces the netlist-level board docs a layout is built from.

## Global Constraints

- Bus: 100 kHz I2C, 10-pin IDC ribbon, pin order `5V, GND, SDA, GND, SCL, GND, INT, GND, 5V, GND`; `INT` unused in v1.
- Chip addresses: chip A = `0x20 + 2n`, chip B = `0x20 + 2n + 1`, tile `n` in 0–3; max 4 tiles / 32 turnouts per head.
- Chip A: GPA = inputs 1–8 (groups 1–4), GPB = outputs 1–8 (groups 1–4). Chip B: GPA = inputs 9–16, GPB = outputs 9–16 (groups 5–8). Chip B optional.
- Panel connectors follow the SRC8 pinout: signals on pins 1–4 and 7–10, ground pin 5, pin 6 left unconnected. Signal order `1t 1c 2t 2c - + 3t 3c 4t 4c`; "t" = throw button / thrown (red) LED, "c" = close button / closed (green) LED.
- Inputs are active-low (switch to ground); outputs are active-high (LED lit when the pin is high).
- Per-output resistor footprints on the tile: 0 Ω for existing SRC8 panels, ~470 Ω for bare-LED panels; never both.
- Two buttons per turnout using McsCore `TurnoutControl`; unconfirmed state is the existing red/green alternating blink (`IndependentLedPairDriver`).
- A bank fault makes its inputs read inactive, its stations call `clearIndicator()`, and logs one serial line per fault; on recovery the chip is reinitialized (IODIR/GPPU/output latch rewritten).
- MQTT client ID `"maltbee-tile-" + MAC4`; same `panel/<nodeId>/...` topics, one `nodeId`/`NodeConfig` per head.
- Basenames must stay unique across `lib/` libraries; cross-library includes are rooted (`"ports/Clock.h"`), same-library includes relative. `main.cpp` is a composition root only. New channel counts need explicit `template class` instantiation lines.
- Commit every task via the `commit` skill (Arlo notation).

## Review Focus

1. Chip stops answering mid-run, then answers again: inputs read inactive during the fault; on recovery the chip is reinitialized and the output latch rewritten (Task 2).
2. An output set before the first successful refresh is still flushed once the chip first answers (Task 2).
3. Throw and close pressed in the same tick: both commands are sent, throw first (Task 4).
4. Feedback for another turnout's address leaves this station's LEDs unchanged (Task 4).
5. The last channel of a 16-channel build maps to tile 1, chip B, bit 7, and `TILE_COUNT > 4` is a compile error (Tasks 5, 7).

---

### Task 1: `I2cPort` and `FakeI2cPort`

**Files:**
- Create: `lib/McsEsp32/src/ports/I2cPort.h`
- Create: `test/support/FakeI2cPort.h`

**Interfaces:**
- Produces: `class I2cPort { virtual bool writeRegister(uint8_t address, uint8_t reg, uint8_t value) = 0; virtual bool readRegister(uint8_t address, uint8_t reg, uint8_t& value) = 0; }` (virtual destructor; both return false on NACK/failure).
- Produces: `FakeI2cPort : I2cPort` with `bool failing = false` (when true both calls return false and change nothing), `std::map<std::pair<uint8_t,uint8_t>, uint8_t> registers`, `std::vector<RegisterWrite> writes` (`{address, reg, value}`), `int readCount`. A read of an unset register returns `0xFF`.

- [x] **Step 1: Create both headers** per the Interfaces block. No test: pure interface and test double, exercised by Task 2.
- [x] **Step 2: Commit** `[F] Add I2cPort and FakeI2cPort`

### Task 2: `Mcp23017Bank`

**Files:**
- Create: `lib/McsEsp32/src/adapters/Mcp23017Bank.h`, `Mcp23017Bank.cpp` (portable, no `#ifdef ARDUINO`)
- Test: `test/test_mcp23017_bank/test_main.cpp`

**Interfaces:**
- Consumes: `I2cPort` (Task 1), McsCore `Clock` (`"ports/Clock.h"`), `FakeClock` (`"testing/FakeClock.h"`, `advanceBy()`).
- Produces: `Mcp23017Bank(I2cPort& port, uint8_t address, Clock& clock, unsigned long refreshIntervalMs)`; `void refresh()`; `bool ok() const`; `bool inputActive(int bit) const` (GPA bit 0–7; true when the pin reads low and `ok()`); `void setOutput(int bit, bool on)` (GPB bit 0–7, marks latch dirty); `bool outputOn(int bit) const`.

Registers (BANK=0): IODIRA `0x00`, IODIRB `0x01`, GPPUA `0x0C`, GPIOA `0x12`, OLATB `0x15`.

- [x] **Step 1: Write failing tests** (one `TEST_CASE` each, FakeI2cPort + FakeClock, interval 5 ms):
  - `ok() is false before the first refresh and true after a successful one`.
  - `first refresh writes IODIRA=0xFF, IODIRB=0x00, GPPUA=0xFF and the output latch to OLATB`.
  - `inputActive(bit) is true when that GPIOA bit reads low and false when high`.
  - `refresh() within the interval does no I2C traffic; after advanceBy(interval) it reads again` (assert `readCount`).
  - `setOutput(3, true) is written to OLATB as 0x08 on the next refresh, and an unchanged latch is not rewritten`.
  - **Review Focus 2:** `an output set before the first refresh is flushed once the chip first answers` (`failing = true`, `setOutput(0,true)`, `refresh()`, assert `!ok()`; `failing = false`, advance, `refresh()`, assert OLATB == 0x01).
  - **Review Focus 1:** `a NACK makes ok() false and inputActive false even if the register says low; recovery rewrites IODIRA/IODIRB/GPPUA and the latch, then ok() is true`.
- [x] **Step 2: Run** `pio test -e native -f test_mcp23017_bank`. Expected: FAIL (header not found).
- [x] **Step 3: Implement `Mcp23017Bank`.** The first call to `refresh()` always runs; later calls run only when the interval has elapsed. State: `needsInit_` (true initially and after any failure), cached GPIOA byte (reset to `0xFF` on fault), `latch_`, `dirty_`. A run does: init writes if `needsInit_`, read GPIOA, flush OLATB if dirty (init always writes the latch). Any failed call sets `ok_ = false`, `needsInit_ = true`, resets the cache, and returns.
- [x] **Step 4: Run the same command.** Expected: all cases PASS.
- [x] **Step 5: Commit** `[F] Add Mcp23017Bank with fault recovery`

### Task 3: `ExpanderDigitalInput` / `ExpanderDigitalOutput`

**Files:**
- Create: `lib/McsEsp32/src/adapters/ExpanderDigitalInput.h/.cpp`, `ExpanderDigitalOutput.h/.cpp`
- Test: `test/test_expander_digital_io/test_main.cpp`

**Interfaces:**
- Consumes: `Mcp23017Bank` (Task 2), `DigitalInput`/`DigitalOutput` (`"ports/..."`).
- Produces: `ExpanderDigitalInput(Mcp23017Bank&, int bit)` (`isActive()` forwards to `inputActive(bit)`); `ExpanderDigitalOutput(Mcp23017Bank&, int bit)` (`set(a)` forwards to `setOutput`, `isSet()` to `outputOn`). Both `final`, mirroring `MatrixDigitalInput`.

- [x] **Step 1: Write failing tests:** `input reflects only its own bit` (two inputs on bits 1 and 2, only bit 1 low, after `refresh()`); `output set/isSet round-trips and does not affect a neighbouring bit`.
- [x] **Step 2: Run** `pio test -e native -f test_expander_digital_io`. Expected: FAIL.
- [x] **Step 3: Implement** both forwarding classes.
- [x] **Step 4: Run** the same command. Expected: PASS.
- [x] **Step 5: Commit** `[F] Add expander-backed DigitalInput and DigitalOutput`

### Task 4: `ExpanderTurnoutStation`

**Files:**
- Create: `lib/McsEsp32/src/adapters/ExpanderTurnoutStation.h/.cpp` (portable, no GPIO ownership)
- Test: `test/test_expander_turnout_station/test_main.cpp`

**Interfaces:**
- Consumes: McsCore `Button`, `Turnout`, `Indicator`, `TurnoutIndicator`, `TurnoutControl`, `TurnoutCommandPort`/`TurnoutFeedback`, `Clock`; McsEsp32 `IndependentLedPairDriver`, `IndependentLedPairOutput`, `LedPairColor`.
- Produces: `ExpanderTurnoutStation(int address, const char* name, DigitalInput& throwInput, DigitalInput& closeInput, DigitalOutput& closedLed, DigitalOutput& thrownLed, Clock& clock, TurnoutCommandPort& commandPort, unsigned long blinkIntervalMs, LedPairColor defaultColor)`; copy construction and assignment `= delete` (self-referential, same reason as `IndependentLedPairStation`); `void begin()`, `void update()`, `void applyFeedback(TurnoutFeedback)`, `void clearIndicator()`, `void setIdentifying(bool)`.

Wiring: `closedLed` is the green side and `thrownLed` the red side of one `IndependentLedPairDriver`; wrap its two `IndependentLedPairOutput`s in `Indicator`s for `TurnoutIndicator(thrown, closed)`. Buttons use a 30 ms debounce. `begin()` = `driver_.begin()` then `turnoutIndicator_.clear()`. `update()` = both `Button::update()`, `control_.update()`, `driver_.update()`.

- [x] **Step 1: Write failing tests** (blink 500, default Red, address 101, debounce 30 via `advanceBy`):
  - `a debounced throw press sends Thrown`; `a debounced close press sends Closed`.
  - **Review Focus 3:** `throw and close pressed in the same tick send both commands, Thrown first`.
  - `applyFeedback Thrown lights only the thrown LED; Closed lights only the closed LED`.
  - **Review Focus 4:** `feedback for another address leaves the LEDs unchanged`.
  - `after begin() with no feedback the LEDs alternate every blink interval, exactly one lit`.
  - `clearIndicator() after a Thrown feedback returns to the alternating blink`.
  - `setIdentifying(true) flashes at 150 ms regardless of the blink interval`.
- [x] **Step 2: Run** `pio test -e native -f test_expander_turnout_station`. Expected: FAIL.
- [x] **Step 3: Implement** per the wiring paragraph.
- [x] **Step 4: Run** the same command. Expected: PASS.
- [x] **Step 5: Commit** `[F] Add ExpanderTurnoutStation for two-button expander panels`

### Task 5: `TileChannelMap`

**Files:**
- Create: `lib/McsEsp32/src/domain/TileChannelMap.h` (header-only, `constexpr`)
- Test: `test/test_tile_channel_map/test_main.cpp`

**Interfaces:**
- Produces: `struct TileChannelSlot { int tile; int chip; int throwBit; int closeBit; }` (`chip` 0 = A, 1 = B; the same bit numbers apply to the GPA input and GPB output of that group); `constexpr TileChannelSlot tileChannelSlot(int channelIndex)` (0-based); `constexpr uint8_t tileChipAddress(int tile, int chip)` = `0x20 + 2*tile + chip`; `constexpr int tileBankIndex(const TileChannelSlot&)` = `tile*2 + chip`.

- [x] **Step 1: Write failing tests:** channel 0 → `{0,0,0,1}`; channel 3 → `{0,0,6,7}`; channel 4 → `{0,1,0,1}`; channel 7 → `{0,1,6,7}`; channel 8 → `{1,0,0,1}`; **Review Focus 5:** channel 15 → `{1,1,6,7}`; `tileChipAddress(0,0)==0x20`, `(0,1)==0x21`, `(3,1)==0x27`; `tileBankIndex` of channel 15 == 3.
  Check against the SRC8 order: group 4 = `4t 4c` on connector pins 9 and 10, which are signal bits 6 and 7.
- [x] **Step 2: Run** `pio test -e native -f test_tile_channel_map`. Expected: FAIL.
- [x] **Step 3: Implement.** Group = `channelIndex % 8`; `chip = group / 4`; `throwBit = 2 * (group % 4)`; `closeBit = throwBit + 1`.
- [x] **Step 4: Run** the same command. Expected: PASS.
- [x] **Step 5: Commit** `[F] Add TileChannelMap for SRC8-order channel to chip bit mapping`

### Task 6: Channel-count instantiations for N=8 and N=16

**Files:**
- Modify: `lib/McsEsp32/src/adapters/Loco2MqttTurnoutCommandAdapter.cpp:30-31`, `Loco2MqttFeedbackSource.cpp:31-32`, `NvsConfigStore.cpp:73-74`, `CaptivePortalServer.cpp:89-90` (add `template class ...<8>;` and `<16>;` after each existing pair)
- Test: `test/test_loco2mqtt_expander_counts/test_main.cpp`

**Interfaces:**
- Consumes: existing `BasicLoco2MqttTurnoutCommandAdapter<N>`, `BasicLoco2MqttFeedbackSource<N>`, `BasicNodeConfig<N>`. Headers need no change: the new root names `Basic<X><kChannels>` directly, so no `X8`/`X16` aliases are added.

- [x] **Step 1: Write failing tests** mirroring `test_loco2mqtt_turnout_command_adapter4` for N=16 only: `channel 16 publishes to loconet/turnout/<address>/set` and `channel 17 is rejected`; and for the feedback source: `a state message for channel 16's address becomes a TurnoutFeedback`. Add one N=8 case per class for `channel 9` rejected.
- [x] **Step 2: Run** `pio test -e native -f test_loco2mqtt_expander_counts`. Expected: FAIL (undefined symbols).
- [x] **Step 3: Add the eight instantiation lines** listed above.
- [x] **Step 4: Run** the same command, then `pio test -e native` (full suite). Expected: all PASS.
- [x] **Step 5: Commit** `[F] Instantiate Loco2MQTT and commissioning classes for 8 and 16 channels`

### Task 7: `TwoWireI2cPort`, composition root and environments

**Files:**
- Create: `lib/McsEsp32/src/adapters/TwoWireI2cPort.h/.cpp` (`#ifdef ARDUINO`-guarded, no native test, same precedent as `ArduinoDigitalInput`)
- Create: `src/esp32tile/main.cpp`
- Modify: `platformio.ini` (add two environments)

**Interfaces:**
- Produces: `TwoWireI2cPort(int sdaPin, int sclPin, unsigned long clockHz)` implementing `I2cPort` over `Wire` (`begin(sdaPin, sclPin)`, `setClock`; `endTransmission() == 0` → true); `void begin()`.

- [x] **Step 1: Add environments.** `[env:esp32tile8]` and `[env:esp32tile16]` each use `extends = env:esp32node4`, `build_src_filter = -<*> +<esp32tile/*>`, and `build_flags = ${env:esp32node4.build_flags} -DTILE_COUNT=1` (respectively `2`).
- [x] **Step 2: Implement `TwoWireI2cPort`.**
- [x] **Step 3: Write `src/esp32tile/main.cpp`** by copying `src/esp32node4/main.cpp`'s structure with these differences:
  - `constexpr int kTileCount = TILE_COUNT; static_assert(kTileCount >= 1 && kTileCount <= 4); constexpr int kChannels = 8 * kTileCount;` and use `Basic<X><kChannels>` types everywhere the node root uses `X4`.
  - Client ID and mDNS hostname prefix `"maltbee-tile-"`.
  - I2C pins SDA 21, SCL 22, 100000 Hz; keep SETUP button GPIO 16, BOOT GPIO 0, network LED 18, activity LED 17 (the node board's values; the head has no turnout GPIOs).
  - Remove `TURNOUT_CONFIGS`, `buttons[]`, `ledStations[]`, `ToggleTurnoutStation`; instead build `2 * kTileCount` `Mcp23017Bank`s (interval 5 ms, addresses via `tileChipAddress`), and per channel a `TileChannel` bundling two `ExpanderDigitalInput`s each wrapped in a `GatedDigitalInput`, two `ExpanderDigitalOutput`s, and one `ExpanderTurnoutStation` whose `address` is the channel number `i + 1` (the node root's `TURNOUT_CONFIGS` does the same; the command adapter maps channel to LocoNet address). Hold the channels in a `std::deque<TileChannel>` filled at global-init time (elements never relocate; stations are non-copyable).
  - No `bootModeIndicator`: `ExpanderTurnoutStation` has no driver accessor. Instead call `station.setIdentifying(bootMode == BootMode::WirelessSetup)` for every station once in `setup()` after `begin()`, and in the `WirelessSetup` loop branch call only bank refresh plus station `update()`.
  - `loop()` order each tick: `bank.refresh()` for every bank first, then existing node-root logic, with `station.clearIndicator()` when `!configValid || !mqttLink.connected() || collision || !bank.ok()` for that station's own bank (`tileBankIndex(tileChannelSlot(i))`), then identify loop, then `station.update()` loop, then the activity LED read last.
  - Log one serial line per bank fault edge (`static` bool per bank): `"I2C fault on tile <n> chip <A|B>"`.
- [x] **Step 4: Build.** Run `pio run -e esp32tile8` and `pio run -e esp32tile16`. Expected: `SUCCESS` for both. Then run `pio run -e esp32node4`, `pio run -e esp32dev`, `pio run -e megaatmega2560` and `pio test -e native`. Expected: all `SUCCESS`/PASS (no regressions).
- [x] **Step 5: Commit** `[F] Add esp32tile composition root and environments`

### Task 8: Board documentation and `CLAUDE.md`

**Files:**
- Create: `docs/pcb/turnout-tile-pcb-design.md`
- Modify: `CLAUDE.md` (a new sub-project section for the tile/head board, matching the style of the node-board sections; update the suite count and the new-library file lists)

- [x] **Step 1: Write the board doc** with: head-board block diagram and bus connector pinout (Global Constraints), tile block diagram, a table mapping each MCP23017 pin (GPA0–7, GPB0–7, both chips) to each SRC8 connector pin and signal name, the address-jumper table (tile 0–3), the 10 kΩ pull-up plus 100 Ω series input circuit, the resistor-footprint options (0 Ω vs ~470 Ω, never both, bench-check green brightness at 3.3 V), a 5 V budget note (full tile < 100 mA), and a bring-up checklist (power, chip ACK on `i2cdetect`-style scan, one button, one LED, collision, fault recovery by unplugging a tile).
- [x] **Step 2: Update `CLAUDE.md`** briefly: new classes, two environments, test suites added (`test_mcp23017_bank`, `test_expander_digital_io`, `test_expander_turnout_station`, `test_tile_channel_map`, `test_loco2mqtt_expander_counts`), 56 + 5 suites (re-count with `ls test | rg -c '^test_'` rather than trusting this sum), and the fact that PCB layout is outstanding.
- [x] **Step 3: Commit** `[d] Document SRC8-compatible tile and head board`

---

## Self-review

- **Spec coverage:** bus/pinout/addresses/chip split → Global Constraints, Tasks 2, 5, 8; two-button + `TurnoutControl` → Task 4; resistors footprint → Task 8; fault/recovery → Tasks 2, 7; channel counts → Task 6; envs/root → Task 7; identity/prefix → Task 7; docs → Task 8. Left to the builder per spec: PCB layout, connector parts, exact pin choices beyond the defaults named in Task 7, whether `Mcp23017Bank` moves libraries.
- **Types:** `tileBankIndex`, `tileChipAddress`, `TileChannelSlot` fields, bank method names and station signature are used identically in Tasks 2–7.
- **Review Focus** items 1–5 each land in a named task's tests.
