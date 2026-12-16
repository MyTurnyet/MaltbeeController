# Tile per-channel Toggle mode and D7 completion — design

Status: approved scope from Paige's task brief (2026-12-16). Implements D3, D4
and D7 of `docs/pcb/tile-panel-controls-decision.md` and documents D2. Scope is
the `esp32tile` board family only; the 12-channel panel and node-4 roots keep
building and keep their behavior.

## D7: GPA7/GPB7 pin swap (finish)

Already on `main` (2026-12-15): `Mcp23017PinMap` maps SRC8 signals 0-7 to
physical pins (inputs GPA0-6 + GPB0, outputs GPA7 + GPB1-7) and `Mcp23017Bank`
configures, reads and writes both ports, with separate OLATA/OLATB latches.

**Deviation from the brief, kept on purpose:** the brief proposes that
`TileChannelSlot` carry four physical pins and that `ExpanderDigitalInput`/
`ExpanderDigitalOutput` address a port + bit. The shipped design keeps
`TileChannelSlot`'s logical SRC8 bit numbers (throw = 2k, close = 2k + 1) and
puts the logical-to-physical table inside the bank. Every physical pin the brief
lists comes out the same; only one class knows about ports, so the expander
adapters and station stay unaware of the swap.

Remaining work:

- Read back IODIRA as well as IODIRB after each successful refresh; a mismatch
  on either (`0x7F` / `0x01` expected) is a fault.
- Channel-level tests that go through `tileChannelSlot` and a real bank to the
  register bits the brief lists (channels 0, 1, 3, 4, 15).
- A fault test that covers a B-port input (signal 7 on GPB0) reading inactive.

## D3/D4: input modes

New, all in `lib/McsEsp32` (McsCore is untouched):

- `domain/ConfirmedPosition.h` — immutable value: Unknown (default constructor)
  or a `TurnoutPosition`. `toggleTarget()` returns Closed for Unknown and for
  Thrown, Thrown for Closed.
- `domain/ChannelInputMode.h` — `enum class ChannelInputMode { TwoButton = 0,
  Toggle = 1 }`, plus free functions `inputModeName()` ("two-button" /
  "toggle") and `parseInputMode()`.
- `ports/TurnoutIntent.h` — `onPresses(PanelPresses, ConfirmedPosition)`, where
  `PanelPresses` holds this tick's throw/close press edges.
- `application/TwoButtonIntent` — throw press sends Thrown, then close press
  sends Closed (same order as `TurnoutControl`).
- `application/ToggleIntent` — a throw press sends `confirmed.toggleTarget()`;
  the close input is ignored.
- `application/ChannelIntents` — owns one of each for an address and returns
  the one for a mode, so the composition root needs no conditional.

`ExpanderTurnoutStation` takes a `TurnoutIntent&` instead of building a
`TurnoutControl`/`Turnout`. It keeps a `ConfirmedPosition`: feedback for its own
address sets it and updates the LEDs; `begin()` and `clearIndicator()` reset it
to Unknown and blink. Its `name` parameter is dropped (only `Turnout` used it).

## D3: configuration

- `BasicNodeConfig<N>::channelInputModes` (`std::array<ChannelInputMode, N>`,
  default TwoButton) and `withChannelInputMode(channel, mode)` (1-based, out of
  range = unchanged copy).
- NVS: new int keys `md0`..`md<N-1>` in the existing `mcsnode` namespace. A
  missing key reads as `0` = TwoButton, so stored configs load unchanged; no
  existing key changes. To test this natively, the key mapping moves into
  `application/NodeConfigCodec<N>` over a new `ports/KeyValueStore.h`;
  `NvsConfigStore` becomes a Preferences-backed `KeyValueStore` plus the codec.
- Serial: `turnout <n> mode toggle|two-button` (new `CommandKind::TurnoutMode`);
  `show` appends each channel's mode, e.g. `turnout 3: 12 (toggle)`.
- Captive portal: a `t<n>_mode` select per channel, round-tripped through
  `BasicWebFormSubmission<N>::channelInputModes` and the adapter (a blank or
  unknown value submits `two-button`).
- These templates are shared, so the panel and node-4 serial `show` and form
  also show the field; their roots ignore it.

## D4 staleness timeout

Paige confirmed (2026-12-16) that Loco2MQTT publishes each turnout's state every
30 s and on change, not retained, so it is built:

- `domain/StateFreshness` (clock + window): `markFresh()` on each state message,
  `isStale()` once the window has passed since the last one; never stale before the
  first message; correct across a `millis()` wrap.
- `ExpanderTurnoutStation` marks freshness in `applyFeedback()` and, at the start of
  `update()` (before the intent sees the presses), clears its indicator when the
  confirmed position is known and stale. Applies in both input modes.
- The window, blink interval and default colour travel together in
  `ExpanderStationSettings`, keeping the constructor at eight parameters.
- `STATE_STALE_AFTER_MS = 75000` in `src/esp32tile/main.cpp`: 2.5 republish
  intervals, so one lost message is tolerated and two in a row mean unknown.

## Testing

TDD with hand-written fakes only. New suites: `test_confirmed_position`,
`test_turnout_intents`, `test_node_config_codec`; additions to
`test_mcp23017_bank`, `test_tile_channel_map`, `test_expander_turnout_station`,
`test_node_config`, `test_command_line_parser`, `test_commissioning_session`,
`test_web_form_commissioning_adapter`, `test_setup_form_renderer`.
