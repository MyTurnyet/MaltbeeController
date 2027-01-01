# Refactoring Recommendations: Preparing for Multiple Hardware Environments

> **Status (2027-01-01): historical — every item below is resolved.** This
> was a pre-ESP32 review written 2026-07-21, when there was one `src/main.cpp`.
> What happened to each finding:
>
> - **1.1** (pull-up/polarity split) — done as recommended.
> - **2.1** (multi-station wiring) — option (b) on both platforms: the Mega
>   used `TurnoutStation`; the ESP32 boards did *not* reuse it, and use
>   `ToggleTurnoutStation` (ports only, single toggle button) plus
>   `LedPairStation`/`IndependentLedPairStation` for the GPIO-owning LED side.
> - **3.1** (crowded `adapters/` folder) — solved by splitting code into
>   PlatformIO libraries by target (`lib/McsCore`, `lib/McsEsp32`, and a
>   since-removed `lib/McsLoconet`), not by subfolders; shared networking code
>   later moved out to the external `mcs-net` library (and `Clock` to
>   `mcs-core`).
> - **3.2** (one GPIO, two indicators) — solved by `LedPairDriver` plus two
>   `LedPairOutput`s sharing it, as anticipated.
> - `src/main.cpp` became per-target composition roots. Today there are three:
>   `src/esp32/main.cpp`, `src/esp32node4/main.cpp`, `src/esp32tile/main.cpp`.
> - The Mega 2560 target this review was written against was removed from the
>   project on 2027-01-01, together with `TurnoutStation`, `TurnoutControl`
>   and the other Mega-only classes mentioned below.
>
> The text below is unchanged from the original review, including its
> references to `src/main.cpp`, JMRI, and open questions that have since
> been answered. See `CLAUDE.md` for the current architecture.

## Context

We're about to add a second PlatformIO environment (`esp32dev`, see
`docs/ESP32_Turnout_Panel_Implementation.md`) alongside the existing
`megaatmega2560` environment. Before writing ESP32-specific code, this
document reviews the current `lib/McsCore` and `src/main.cpp` for things that
should change now — either because they'd cause a real bug on the new
hardware, or because doing them once, generically, now saves redoing the same
work twice.

**Scope:** review only, no code changes made. Findings are ordered by
priority.

---

## Priority 1 — Do before writing ESP32 code (real bug risk)

### 1.1 `ArduinoDigitalInput` conflates "active-low" with "use internal pull-up"

**Status (2026-07-21): DONE.** `ArduinoDigitalInput` now takes `(pin, activeLow, useInternalPullup)`; `begin()` calls `pinMode(pin_, useInternalPullup_ ? INPUT_PULLUP : INPUT)` independent of polarity. Both Mega call sites in `src/main.cpp` (throw/close buttons) updated to pass `useInternalPullup=true`, matching prior behavior. No native test exists or is possible for this class (`#ifdef ARDUINO`-guarded, no `Arduino.h` under `native`); verified instead by `pio run -e megaatmega2560` building cleanly and the full native suite staying green.

`lib/McsCore/src/adapters/ArduinoDigitalInput.cpp:14`:

```cpp
void ArduinoDigitalInput::begin()
{
    pinMode(pin_, activeLow_ ? INPUT_PULLUP : INPUT);
}
```

Today there's only one caller pattern (Mega buttons wired active-low with the
AVR's internal pull-up), so `activeLow` doing double duty as "and also enable
the internal pull-up" has never mattered.

It will matter on the ESP32: the planned button-matrix columns (GPIO 34, 35,
36, 39 — see the ESP32 doc's GPIO Assignment section) are **input-only pins
with no internal pull-up hardware at all**, and the design correctly calls
for external 10 kΩ pull-ups instead. But those columns are still read as
active-low (LOW = pressed). If `ArduinoDigitalInput(pin, /*activeLow=*/true)`
is reused as-is for a matrix column, `begin()` will request `INPUT_PULLUP` on
a pin that can't provide it — not a crash, but silently wrong configuration
that only *happens* to work because the external resistor is doing the real
job. It's a landmine for the day someone reuses this constructor on a
different ESP32 pin that *does* have an internal pull-up, or ports this code
to another board.

**Recommendation:** split the two concerns before building the matrix input
adapter:

```cpp
ArduinoDigitalInput(int pin, bool activeLow, bool useInternalPullup);
```

- Mega buttons: `activeLow=true, useInternalPullup=true` (current behavior,
  unchanged).
- ESP32 matrix columns: `activeLow=true, useInternalPullup=false` — `begin()`
  calls plain `pinMode(pin_, INPUT)`.

Small, contained change (one constructor, one `begin()` body, update the two
existing call sites in `src/main.cpp`). Doing it now means the ESP32 matrix
adapter work in Milestone 3 doesn't have to touch this class under time
pressure.

---

## Priority 2 — Decide before writing `src/esp32/main.cpp` (shapes the design)

### 2.1 No existing pattern for wiring more than one turnout

**Status (2026-07-21): DONE (Mega side).** Went with **(b)** — `TurnoutStation` (`lib/McsCore/src/adapters/TurnoutStation.{h,cpp}`) plus a `TurnoutConfig` POD struct, built as part of Mega Milestone 11 (multiple turnouts). Resolution of the "change Button/Indicator/TurnoutControl vs. wrap them" sub-question from above: wrap, unchanged — `TurnoutStation` owns them as value members (plus its own concrete `ArduinoDigitalInput`/`ArduinoDigitalOutput`), built entirely from `(TurnoutConfig, Clock&, TurnoutCommandPort&)`. `src/main.cpp` builds `TurnoutStation stations[4]` via an explicit array initializer (`{ TurnoutStation(configs[0], ...), TurnoutStation(configs[1], ...), ... }`) rather than a true runtime loop — deliberately chosen over a placement-new loop and over making `Button`/`Indicator`/`TurnoutControl` default-constructible, to avoid introducing either technique for what is, in practice, a small (4-12 station), compile-time-fixed panel. Because `TurnoutStation` owns concrete Arduino types, it's `#ifdef ARDUINO`-guarded and has no native test of its own — but it adds no decision logic beyond delegation, and everything it wires together was already independently tested. Whether the ESP32 panel can reuse `TurnoutStation` as-is is still open — its matrix-scanned, one-GPIO-per-LED-pair I/O model (see `ESP32_Turnout_Panel_Implementation.md`) doesn't map onto discrete `ArduinoDigitalInput`/`Output` pins the way the Mega's does, so this will need revisiting at ESP32 Milestone 3.

`Button`, `Indicator`, `TurnoutIndicator`, and `TurnoutControl` all take their
collaborators as C++ **references** in the constructor
(`lib/McsCore/src/application/TurnoutControl.h:11`,
`lib/McsCore/src/domain/Button.h:9`, etc.). `src/main.cpp` wires exactly one
turnout as a set of hand-declared global objects (lines 27–49). That's fine
for one turnout, but it doesn't extend to a loop or a config table — reference
members mean these objects aren't default-constructible, so you can't declare
`Button buttons[12];` and fill them in later; you'd have to hand-write 12
sets of the same 6+ object declarations (input, input, button, indicator ×2,
turnout, control) main.cpp currently has for one.

This isn't ESP32-specific — it's exactly the wall the Mega side will hit at
**Milestone 11 (multiple turnouts)** in the roadmap. The ESP32 panel needs it
immediately (12 turnouts on one board), so whichever pattern gets picked here
is very likely to become the pattern Milestone 11 reuses on the Mega side
too.

Contrast with `Turnout` itself (`lib/McsCore/src/domain/Turnout.h`): it's a
plain value type, default-constructible, holds no references, and is already
stored in a fixed array by `TurnoutCollection`
(`lib/McsCore/src/domain/TurnoutCollection.h:10`). That's the shape the other
classes would need to move toward to support array/loop construction.

**Recommendation:** before writing the ESP32 composition root, decide — and
this is a real design trade-off, not a mechanical fix — between:

- **(a) Keep reference-based construction, hand-unroll N stations.** Simplest
  change (none), matches current style, but means a 12-entry
  `TurnoutConfig[]`-driven design (as sketched in the ESP32 doc) can't
  actually drive construction in a loop — the 12 stations still have to be
  individually spelled out. Verbose but mechanical; low risk.
- **(b) Introduce a `TurnoutStation`-style aggregate** that owns/binds one
  turnout's worth of collaborators and can be default-constructed then
  `bind()`/`configure()`'d from a `TurnoutConfig` entry — closer to what a
  12-station, config-table-driven ESP32 panel wants, and reusable for Mega
  Milestone 11. Larger change: touches the constructor style of `Button`,
  `Indicator`, and `TurnoutControl` (or wraps them without changing them,
  using pointer members in the new aggregate instead of changing the
  existing classes).

Either is workable; the point is to choose deliberately now rather than
default into (a) by momentum and then redo it when Milestone 11 hits the same
problem on the Mega side.

---

## Priority 3 — Worth doing, not urgent

### 3.1 `lib/McsCore/src/adapters/` will get crowded

Currently a flat folder of 12 files mixing three concerns: generic Arduino
GPIO (`ArduinoClock`, `ArduinoDigitalInput`, `ArduinoDigitalOutput`),
LocoNet-specific (`Mrrwa*`, `PulsingLocoNetTransport`), and a placeholder
(`NullTurnoutCommandPort`). ESP32 work will add button-matrix, LED-pair, and
Wi-Fi/JMRI adapters on top of that. Recommend subfolders once the ESP32
adapters exist (e.g. `adapters/gpio/`, `adapters/loconet/`,
`adapters/esp32/`) purely for navigability — fine to do as part of Milestone
3 rather than as a separate pass now.

### 3.2 One GPIO representing two logical indicators (ESP32 LED pairs)

`DigitalOutput` (`lib/McsCore/src/ports/DigitalOutput.h`) models "one output
= one physical pin," and `TurnoutIndicator` already takes two independent
`Indicator&` (thrown/red, closed/green) — see
`lib/McsCore/src/domain/TurnoutIndicator.h:9`. No domain change is needed
here: the port and domain abstraction are already generic enough. The thing
to design carefully in Milestone 3 is the *adapter* — on the ESP32 one
physical GPIO drives both LEDs via complementary levels (HIGH = green,
LOW = red), so the two `DigitalOutput` instances backing "thrown indicator"
and "closed indicator" for a given turnout must share one underlying GPIO
resource and stay mutually exclusive (turning one on must be reflected as the
other going off), rather than being two independent
`ArduinoDigitalOutput(pin)` instances the way the Mega's separate-pin LEDs
are today. Flagging this now so it's not a surprise mid-Milestone-3; no
action needed before then.

---

## No action needed (confirmed fine as-is)

- **Hexagonal boundary holds up.** Every hardware touchpoint (`DigitalInput`,
  `DigitalOutput`, `Clock`, `TurnoutCommandPort`) is already behind a port,
  and the domain/application layer (`Button`, `Indicator`, `Turnout`,
  `TurnoutIndicator`, `TurnoutControl`, `TurnoutCollection`, `Route`,
  `RouteService`) has zero Arduino dependency. This is exactly what makes an
  ESP32 environment additive rather than a rewrite — expect to reuse all of
  `lib/McsCore/src/domain` and `lib/McsCore/src/application` unchanged.
- **`platformio.ini` already scopes hardware-specific libraries per
  environment** — `lib_deps = https://github.com/mrrwa/LocoNet.git#1.1.13` is
  declared only under `[env:megaatmega2560]`. This is the exact pattern to
  follow for the ESP32's Wi-Fi/JMRI client library under `[env:esp32dev]`
  (already captured as a task in the ESP32 doc's Milestone 0 — noted here
  only to confirm there's a working precedent, not a new finding).
- **Fixed-capacity domain types (`FixedString32`, `TurnoutCollection`'s
  `Turnout[64]`, `RouteService`'s `Route[32]`) don't need per-platform
  tuning.** These limits exist because of the Mega's 8 KB RAM (see
  CLAUDE.md's AVR/STL section), and the ESP32 has far more headroom, but
  sharing one conservative capacity across both targets is simpler than
  maintaining platform-specific limits and no real panel is likely to
  approach 64 turnouts on a single board anyway. Leave as-is.

---

## Suggested order of work

1. ✅ Fix 1.1 (`ArduinoDigitalInput` pull-up/polarity split) — small, isolated,
   removes a latent bug before matrix code depends on it. Done 2026-07-21.
2. ✅ Decide 2.1 (multi-station composition pattern) — this is a design
   decision, not code; make it before Milestone 0/3 implementation starts
   since it affects the shape of the config table and composition root.
   Decided and implemented 2026-07-21 on the Mega side (option b,
   `TurnoutStation` aggregate, Milestone 11). Whether the ESP32 panel can
   reuse it as-is is still open — see the 2.1 status note above.
3. Proceed with `docs/ESP32_Turnout_Panel_Implementation.md` Milestone 0
   (PlatformIO environment split) with 1.1 and 2.1 settled.
4. Address 3.1 and 3.2 inline during Milestone 3 (ESP32 hardware adapters) —
   no separate pass needed.
