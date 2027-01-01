# Hardware Bring-Up Checklist

All three firmware targets (12-turnout ESP32 panel, 4-turnout ESP32 node
board, ESP32 head board + I2C tiles) are programming-complete and merged to
`main`, verified via `pio test -e native` and the three hardware build
environments. The head board + tiles has its own
bring-up checklist in `docs/pcb/turnout-tile-pcb-design.md` §5 and isn't
repeated here. Nothing below requires writing or changing code — it's the
physical verification pass that's been deferred since each
milestone/sub-project was built. Work through whichever panel you have
hardware for; they are independent.

This doc doesn't repeat pin tables that already live elsewhere — it
points to them and tells you what to *do* with them, in what order, and
what a working result looks like. If you hit something these docs don't
explain, or a step behaves differently than described, that's real
signal — come back and we'll fix the code or the docs, not just the wiring.

---

## Part 1: ESP32 / MQTT Panel

**Reference:** `docs/ESP32_Turnout_Panel_Implementation.md` for GPIO
tables, wiring diagrams, and the MQTT topic scheme; `src/esp32/main.cpp`
for the exact composition. This panel has substantially more surface area
than a plain button/LED panel (wireless commissioning, presence, collision
detection, identify-blink all layered on top of basic turnout control) —
work through the sections below roughly in order, since later ones
assume earlier ones already work.

**Status as of 2026-09-02** (predates sub-project #9a's JMRI→Loco2MQTT
migration — this verification was against the original JMRI setup and has
not been re-run against Loco2MQTT; §1.1/§1.2/§1.3 below now describe the
current Loco2MQTT-based procedure, not what was actually exercised on
this date): two real ESP32 boards were built and commissioned against a
live MQTT broker/JMRI. Confirmed working: 1.1 (broker running, real JMRI
names assigned), 1.2 (flash/boot/commissioning), 1.3 (button → LED → JMRI
turnout control, including the GPIO 4 LED pair (turnout 1 in
`TURNOUT_CONFIGS`; recorded at the time as "turnout 12") — wired, working, and
power-cycled multiple times with no boot-time LED glitch), and 1.4 (the
BOOT-button wireless setup gesture, including joining the now-open setup
AP and submitting the form). One board also ran entirely off 5V/VIN with
no USB connected, confirming the external-power open question. **Still
outstanding:** 1.5 (presence/collision — feasible now with two boards,
just not yet exercised) and 1.6 (identify-blink), plus **re-verifying
1.1-1.3 against the current Loco2MQTT procedure**, which has not been
tested on real hardware yet.

### 1.1 Prerequisites

- A Loco2MQTT device (see its own project documentation) running and
  reachable from the ESP32 panel's WiFi network — either discoverable via
  mDNS as `loco2mqtt.local`, or its IP/port known for manual configuration
  as a fallback.
- LocoNet turnout addresses decided for at least a few channels (the panel
  doesn't require all 12 to be configured to boot — partial commissioning
  is explicitly supported).
- The ELEGOO ESP32 board wired per `docs/ESP32_Turnout_Panel_Implementation.md`'s
  GPIO Assignment section (3×4 button matrix, 12 LED pairs) — wire
  however many turnouts you're bringing up. The wireless-setup gesture
  (1.4) uses the board's own onboard BOOT button, not any turnout wiring,
  so no turnout needs to be wired first just to exercise it.

### 1.2 Flash, boot, and bench-serial commissioning

```bash
pio run -e esp32dev --target upload
pio device monitor
```

At 115200 baud, expect one of two startup lines: `"MaltBee panel ready
(configured)."` or `"MaltBee panel needs commissioning. Type 'show'."` —
a factory-fresh board should show the latter. Commission it over serial:

```
id 5
wifi <your-ssid> <your-password>
broker <broker-host-or-ip> 1883
turnout 1 address 5
show
save
```

`save` validates and persists to NVS; `reboot` (or a manual reset) applies
it. After reboot, confirm the panel connects — watch for MQTT activity on
your broker (e.g. `mosquitto_sub -t 'panel/#' -v` shows `panel/5/status`
go `online` — not retained as of sub-project #9b, so if you subscribe right after boot you may briefly see nothing until the next 30s heartbeat).

**If commissioning behaves unexpectedly:** the exact command syntax and
every response string are in `lib/McsEsp32/src/application/CommissioningSession.h`
and covered by `test/test_commissioning_session/` — check there before
assuming the hardware is at fault.

### 1.3 Matrix buttons, LEDs, and turnout control

For each turnout channel you've wired and addressed in commissioning:

- Press its button. LED should update once Loco2MQTT confirms the state
  (not optimistically on press) — expect a brief delay, not instant.
- Confirm the LED blinks (unconfirmed/disconnected state) if you
  temporarily stop Loco2MQTT, and resumes normal display once it's back.
- Confirm two different turnouts' buttons don't cross-trigger each other.

### 1.4 Wireless setup (captive portal)

This is the escape hatch a technician uses without a serial cable —
worth verifying even though you *do* have serial access right now, since
it's the only path once panels are deployed.

1. Hold the ESP32 board's **BOOT button for 3 seconds**, then release.
   Serial should log `"Entering wireless setup..."` and the panel reboots.
2. Once it reboots into wireless setup mode, confirm every LED pair
   you've wired flashes green/red in unison — this is the same fast
   flash MQTT identify-blink uses (`docs/ESP32_Turnout_Panel_Implementation.md`'s
   "Identifying a Physical Panel" section), reused here since the two
   states can never overlap.
3. On a phone or laptop, look for a WiFi network named `MaltBee-Setup-XXXX`
   (last 4 hex digits of the chip's MAC) and join it — no password
   required (documented in `docs/ESP32_Turnout_Panel_Implementation.md`'s
   "Wireless Setup Access Point" section).
4. A captive-portal prompt should appear automatically (or navigate to
   any HTTP address — all DNS is redirected). Confirm the form pre-fills
   already-commissioned values (node ID, SSID, channel addresses) — but
   never the real WiFi password, which should always show blank.
5. Submit a change (e.g. a new channel address) and confirm the panel
   reboots and applies it.
6. Confirm normal turnout operation and buttons are completely unaffected
   by being in this mode — while the AP is up, turnout control is
   intentionally suspended (see `BootMode::WirelessSetup` in
   `src/esp32/main.cpp`); confirm it resumes normally after the reboot in
   step 5, and confirm the LED flash from step 2 stops at the same time.

**If wireless setup ever triggers without anyone pressing BOOT** while
`pio device monitor` is open, check the USB-to-serial chip's DTR/RTS
auto-reset wiring to GPIO0 first — a steady monitor session shouldn't
hold the pin low for 3 seconds, but that circuit is the first place to
look before suspecting a firmware bug.

### 1.5 Presence and collision detection (requires two panels)

Skip this section if you only have one ESP32 board — it needs two panels
to exercise. Reference: `CLAUDE.md`'s "Presence + collision detection"
section.

1. With one panel commissioned and running, subscribe to `panel/<nodeId>/mac`
   on your broker — confirm you see the panel's own MAC (last 4 hex
   digits) within 30 seconds. As of sub-project #9b this is a periodic
   heartbeat, not a retained value, so an immediate subscribe right after
   boot may briefly show nothing until the next heartbeat.
2. Commission a **second** panel with the **same nodeId** as the first
   (deliberately — this is testing the collision path). Boot it.
3. Within 30 seconds (the heartbeat interval), confirm via serial monitor
   on *both* panels: the log line `"NodeId collision detected: this panel
   is <mac>, another panel claiming this node id is <mac>"` — each should
   report the other's MAC, not its own. Detection works because each
   panel's MQTT client ID is derived from its own MAC (sub-project #9b),
   so colliding panels no longer kick each other off the broker and both
   stay connected long enough to observe each other's periodic MAC
   publish — see `CLAUDE.md` if it doesn't happen as described.
4. Confirm all 12 buttons and turnout feedback stop responding on
   whichever panel(s) show the collision — this is expected suppression,
   not a hang.
5. Recommission one panel with a different nodeId and reboot. Confirm
   both panels return to normal operation.

### 1.6 Identify-blink (requires access to a broker CLI/tool)

```bash
mosquitto_pub -t panel/5/identify -n
```

(`-n` sends an empty, non-retained message — see `docs/ESP32_Turnout_Panel_Implementation.md`'s
"Identifying a Physical Panel" section for why non-retained matters.)

Confirm the target panel's 12 LEDs flash green/red in unison for 10
seconds, then automatically return to normal display. Confirm buttons and
turnout feedback are completely unaffected while it's flashing. Re-publish
partway through the window and confirm it extends the flash rather than
restarting a second, independent one.

### 1.7 Done when

- At least a few turnout channels: button → confirmed LED, matching Loco2MQTT.
- Wireless setup (1.4) completes a full commission-and-apply cycle.
- If you have two boards: collision detection (1.5) fires and clears
  correctly.
- Identify-blink (1.6) is visually obvious and auto-stops.

---

## Part 2: ESP32 4-Turnout Node Board

**No hardware exists yet** — the PCB is still at the design stage (see
`docs/pcb/turnout-node-4ch-pcb-design.md`, §11 for open verification
items). The firmware (`pio run -e esp32node4`, `src/esp32node4/main.cpp`)
is complete, and its behaviour is the panel's (Part 1) except where the
hardware differs, so Part 1's procedure applies with these changes:

- **Buttons and LEDs:** four direct-GPIO buttons and two GPIOs per LED
  pair — pin map in the PCB doc §4 (also in `CLAUDE.md`'s "Turnout station
  wiring (sub-project #4)" section). There is no matrix.
- **Setup gesture:** hold **either** the kit's BOOT button (GPIO 0) or the
  board's SETUP button (GPIO 16) for 3 seconds, then release. The setup AP
  name and form are the same as the panel's, with 4 channel fields.
- **Status LEDs** (no panel equivalent): the network LED (GPIO 18) is off
  with no WiFi, slow-blinks with WiFi but no broker, is solid when both
  are connected, and fast-blinks during a `nodeId` collision. The activity
  LED (GPIO 17) flashes for 150 ms on every button command *attempted*
  and every feedback message received — not proof the broker got the
  message. Both LEDs stay off in wireless setup mode.
- **Collisions are cross-family:** the node board uses the same
  `panel/<nodeId>/...` presence and identify topics as the panel, so a
  node board and a panel commissioned with the same `nodeId` will detect
  each other as a collision.
- **Serial lines say "node" instead of "panel":** `"MaltBee node ready
  (configured)."` / `"MaltBee node needs commissioning. Type 'show'."`,
  and `"NodeId collision detected: this node is <mac>, ..."`. Commissioning
  takes `turnout <1-4> address <n>`.

---

## Cross-cutting notes

- **Serial monitor, not print debugging, is the primary diagnostic tool
  for every board** — every state transition this project cares about
  (boot mode, commissioning responses, collision detection, wireless
  setup) already logs a line. If something's silent where you'd expect a
  log line, that's itself informative.
- **Nothing in this checklist should require a code change to pass.** If
  a step genuinely can't be made to work as described, that's a real bug
  or a real design gap — not something to work around by editing the
  firmware to match what actually happened. Bring it back.
- Flash use on the ESP32 builds is about 84-86% (`esp32dev` 84.4%,
  `esp32node4` 84.4%, `esp32tile32` 86.3%, measured 2027-01-01; the full
  table is in `CLAUDE.md`'s esp32tile section). Keep an eye on them if the
  firmware grows further.
