# Tile per-channel Toggle mode Implementation Plan

**Goal:** Finish D7 and add per-channel TwoButton/Toggle input modes (D3, D4) to
the `esp32tile` firmware.

**Spec:** `docs/superpowers/specs/2026-12-16-tile-toggle-mode-design.md`

**Global constraints:** TDD, hand-written fakes only, methods at most 8 lines,
no statics, McsCore behavior unchanged, unique basenames, rooted cross-library
includes. Commits use Arlo notation.

## Tasks

- [x] **1. D7 completion.** IODIRA read-back fault; channel-level pin tests
  (channels 0, 1, 3, 4, 15); fault test with a B-port input. Checkpoint 1:
  native suite.
- [x] **2. ConfirmedPosition.** Value type and `toggleTarget()`.
- [x] **3. Intents.** `TurnoutIntent`, `PanelPresses`, `TwoButtonIntent`,
  `ToggleIntent`, `ChannelIntents`.
- [x] **4. Station.** `ExpanderTurnoutStation` composes an injected intent and
  keeps a `ConfirmedPosition`; Toggle-mode station tests; existing cases moved to
  `TwoButtonIntent` with no assertion weakened. `main.cpp` passes
  `ChannelIntents::forMode(TwoButton)`. Checkpoint 2: native suite.
- [x] **5. Config field.** `ChannelInputMode`, `channelInputModes`,
  `withChannelInputMode`.
- [x] **6. NVS.** `KeyValueStore` port, `NodeConfigCodec<N>` (backward
  compatibility test), `NvsConfigStore` rewired.
- [x] **7. Serial.** `turnout <n> mode ...` and mode in `show`.
- [x] **8. Web form.** Mode select, submission field, adapter round trip.
- [x] **9. Root.** `src/esp32tile/main.cpp` picks each channel's intent from
  the stored mode. Checkpoint 3: native suite; ESP32 builds run by Paige.
- [x] **10. Staleness timeout.** Gated on Paige's answer; confirmed 30 s republish, built with a 75 s window.
- [x] **11. Docs.** D2 wiring and mode setting in the board doc, decision-record
  link, `CLAUDE.md`.
