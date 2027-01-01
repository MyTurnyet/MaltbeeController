# How this project connects to Loco2MQTT (reference for a new device)

> **Where the code lives (as of 2027-01-01):** the MQTT/WiFi/mDNS plumbing in §1-§2 and
> the `nodeId` collision latch in §5 are no longer in this repo — they live in the shared
> [`mcs-net`](https://github.com/MyTurnyet/mcs-net) library (pinned at `v0.5.0` in
> `platformio.ini`), with the `Clock` port in [`mcs-core`](https://github.com/MyTurnyet/mcs-core).
> A new device should depend on those libraries rather than copying the files. The `// path`
> labels below say which library each excerpt comes from.

## The big picture

Loco2MQTT is a companion ESP32 device that bridges LocoNet ↔ MQTT and runs its own on-device MQTT broker. Every panel/node in this project is an MQTT **client** of that broker. There is no JMRI, no computer — just WiFi + MQTT between the panel and Loco2MQTT.

Two topics per turnout, keyed by **LocoNet turnout address** (not a channel number, not a JMRI name):

```
loconet/turnout/<address>/set     <- commands you publish (CLOSED | THROWN)
loconet/turnout/<address>/state   <- feedback you subscribe to (CLOSED | THROWN)
```

```cpp
// lib/McsEsp32/src/domain/TopicScheme.h
class TopicScheme {
public:
    static std::string topicFor(int address) {
        return "loconet/turnout/" + std::to_string(address) + "/set";
    }
    static std::string stateTopicFor(int address) {
        return "loconet/turnout/" + std::to_string(address) + "/state";
    }
};

// lib/McsEsp32/src/domain/PayloadCodec.h
class PayloadCodec {
public:
    static std::string encode(TurnoutPosition position) {
        return position == TurnoutPosition::Closed ? "CLOSED" : "THROWN";
    }
    static std::optional<TurnoutPosition> decode(const std::string& payload) {
        if (payload == "CLOSED") return TurnoutPosition::Closed;
        if (payload == "THROWN") return TurnoutPosition::Thrown;
        return std::nullopt;
    }
};
```

That's the entire wire contract. Everything else below is plumbing to get a reliable MQTT connection to the thing that speaks it.

## 1. Broker discovery: mDNS first, manual fallback

Loco2MQTT advertises itself as `loco2mqtt.local`. Don't hard-code its IP — resolve it, with a fallback to a manually-configured host for networks where mDNS doesn't work:

```cpp
// mcs-net: ports/MdnsResolver.h — the abstraction
class MdnsResolver {
public:
    virtual ~MdnsResolver() = default;
    // hostname is bare, e.g. "loco2mqtt" (no ".local")
    virtual std::optional<std::string> resolveHost(const std::string& hostname) = 0;
};
```

```cpp
// mcs-net: adapters/EspMdnsResolver.cpp — the real ESP32 implementation
std::optional<std::string> EspMdnsResolver::resolveHost(const std::string& hostname) {
    const unsigned long waitStart = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - waitStart >= kWifiWaitTimeoutMs) return std::nullopt;  // 8s timeout
        delay(100);
    }
    if (!mdnsStarted_) {
        if (!MDNS.begin(selfHostname_.c_str())) return std::nullopt;
        mdnsStarted_ = true;
    }
    const IPAddress resolved = MDNS.queryHost(hostname.c_str());
    if (resolved == IPAddress(0, 0, 0, 0)) return std::nullopt;
    return std::string(resolved.toString().c_str());
}
```

**Important gotcha:** `resolveHost()` blocks (it `delay()`s waiting on WiFi, then blocks on `MDNS.queryHost()`). It is *not* cheap to call on every retry loop. `BrokerAddressResolver` throttles it:

```cpp
// mcs-net: application/BrokerAddressResolver.h/.cpp
// Throttles actual resolver_.resolveHost() calls to at most once per
// minResolveIntervalMs, returning the cached host (or the fallback,
// if mDNS has never resolved) on every call in between.
std::string BrokerAddressResolver::resolve(const std::string& mdnsHostname,
                                            const std::string& fallbackHost) {
    if (shouldQueryNow()) queryAndCache(mdnsHostname);
    return cachedResolvedHost_.value_or(fallbackHost);
}
```

Call `resolve()` on **every** connect attempt (not just once at boot) — that's what lets a Loco2MQTT IP change self-heal without a reboot.

## 2. The MQTT link itself

Thin wrapper over `PubSubClient`, implementing a tiny local `MqttTransport` port so the rest of the app never touches `PubSubClient`/`WiFiClient` directly:

```cpp
// mcs-net: ports/MqttTransport.h — what the app depends on
class MqttTransport {
public:
    virtual ~MqttTransport() = default;
    virtual void publish(const std::string& topic, const std::string& payload, bool retained) = 0;
    virtual void subscribe(const std::string& topic, std::function<void(const std::string&)> handler) = 0;
};
```

```cpp
// mcs-net: adapters/MqttLink.cpp — the real implementation (simplified)
void MqttLink::connect() {
    const std::string resolvedHost = brokerAddressResolver_.resolve(kMdnsHostname, fallbackHost_);
    client_.setServer(resolvedHost.c_str(), port_);
    client_.connect(clientId_.c_str(), willTopic_.c_str(), /*willQos=*/1, /*willRetain=*/true, willMessage_.c_str());
    lastAttemptMs_ = clock_.nowMilliseconds();

    // PubSubClient forgets subscriptions across a dropped session - replay
    // every topic this link has ever subscribed to on every successful reconnect.
    if (client_.connected()) {
        for (const auto& entry : handlers_) client_.subscribe(entry.first.c_str());
    }
}

void MqttLink::poll() {
    if (client_.connected()) { client_.loop(); return; }
    if (clock_.nowMilliseconds() - lastAttemptMs_ >= retryIntervalMs_) connect();
}
```

Three things worth copying exactly:
- **Non-blocking retry.** `poll()` only attempts to reconnect every `retryIntervalMs_` (5000ms in this project), driven by an injected `Clock`, not `delay()`.
- **Resubscribe-on-reconnect.** `handlers_` is the source of truth for subscriptions; every reconnect replays all of them.
- **LWT (Last Will and Testament).** Configured at `connect()` time: `willTopic` / `willMessage` publish automatically if this device drops off ungracefully — used here as `panel/<nodeId>/status` = `"offline"`.

**Client ID must be MAC-derived, not identity-derived** (e.g. not derived from a user-set node/station id). Two colliding devices with the same client ID get mutually kicked off the broker by MQTT's own duplicate-clientId rule, which silently breaks presence/collision detection (see §4). This project uses:

```cpp
const std::string mqttClientId = "maltbee-node4-" + ownMac.lastFourHexDigits();
```

Pick your own prefix for the new device type, keep the MAC suffix.

## 3. Wiring order in the composition root

From `src/esp32node4/main.cpp` (the smallest complete ESP32 root, so the cleanest reference; `src/esp32tile/main.cpp` wires the same stack):

```cpp
WiFiLink wifiLink(systemClock, RETRY_INTERVAL_MS);

const std::string mqttClientId   = "maltbee-node4-" + ownMac.lastFourHexDigits();
const std::string mqttWillTopic  = PresenceTopics::statusTopic(runningConfig.nodeId);
const std::string mqttWillMessage = "offline";

EspMdnsResolver mdnsResolver("maltbee-node4-" + ownMac.lastFourHexDigits());
BrokerAddressResolver brokerAddressResolver(mdnsResolver, systemClock, BROKER_RESOLVE_INTERVAL_MS);
MqttLink mqttLink(systemClock, RETRY_INTERVAL_MS, mqttClientId, mqttWillTopic, mqttWillMessage,
                  brokerAddressResolver);

Loco2MqttTurnoutCommandAdapter4 turnoutCommandPort(mqttLink, runningConfig.channelTurnoutAddresses);
Loco2MqttFeedbackSource4        feedbackSource(mqttLink, runningConfig.channelTurnoutAddresses);
```

`setup()`:

```cpp
if (configValid) {
    wifiLink.begin(runningConfig.wifiSsid, runningConfig.wifiPassword);
    mqttLink.begin(runningConfig.brokerHost, runningConfig.brokerPort);   // fallback host/port
    mqttLink.subscribe(PresenceTopics::macTopic(runningConfig.nodeId),
                        [](const std::string& payload) { identityGuard.onMacObserved(payload); });
    mqttLink.subscribe(PresenceTopics::identifyTopic(runningConfig.nodeId),
                        [](const std::string&) { identifyTimer.trigger(); });
}
```

`loop()`:

```cpp
if (configValid) {
    wifiLink.poll();
    if (wifiLink.connected()) mqttLink.poll();
}

if (configValid && mqttLink.connected() && !collision) {
    TurnoutFeedback feedback{};
    while (feedbackSource.poll(feedback)) {
        for (auto& station : stations) station.applyFeedback(feedback);
    }
} else {
    for (auto& station : stations) station.clearIndicator();   // fall back to "unconfirmed" blink
}
```

## 4. Translating your domain's channels ↔ LocoNet addresses

This project's devices have N physical channels (buttons/LEDs), each independently mapped by the user (via serial or web commissioning) to a LocoNet turnout address. If your new device is simpler (e.g. fixed 1:1, or not channel-based at all), you can skip this indirection and talk `TopicScheme`/`PayloadCodec` directly — but if you do have a channel concept, this is the pattern:

```cpp
// lib/McsEsp32/src/adapters/Loco2MqttTurnoutCommandAdapter.cpp — channel -> LocoNet address -> publish
template <int N>
void BasicLoco2MqttTurnoutCommandAdapter<N>::send(const int address, const TurnoutPosition position) {
    if (address < 1 || address > N) return;
    const int turnoutAddress = channelTurnoutAddresses_[address - 1];
    if (turnoutAddress == 0) return;   // unconfigured channel - don't publish garbage
    transport_.publish(TopicScheme::topicFor(turnoutAddress), PayloadCodec::encode(position), /*retained=*/false);
}
```

Feedback is handled by `mcs-net`'s `BasicLoco2MqttStateSource<N>`: given the transport and
the same `channelTurnoutAddresses` array, it subscribes to `loconet/turnout/<address>/state`
for each configured (non-zero) channel, queues each decoded update, and hands them out one at
a time from `poll()` as a `Loco2MqttStateUpdate{channel, position}`. This repo wraps it in a
thin adapter that converts to its own `TurnoutFeedback`:

```cpp
// lib/McsEsp32/src/adapters/Loco2MqttFeedbackSource.cpp — mcs-net state source -> TurnoutFeedback
template <int N>
bool BasicLoco2MqttFeedbackSource<N>::poll(TurnoutFeedback& outFeedback) {
    Loco2MqttStateUpdate update{};
    if (!stateSource_.poll(update)) return false;
    outFeedback = TurnoutFeedback{update.channel, toTurnoutPosition(update.position)};
    return true;
}
```

Updates arrive via the MQTT callback (inside `mqttLink.poll()`'s `client_.loop()`), get
queued, and are applied to domain state on the next `loop()` tick rather than mutated
directly from inside the MQTT callback. If your device has its own domain types, write the
same kind of thin adapter over `BasicLoco2MqttStateSource<N>`. A new `N` also needs an
explicit instantiation in `mcs-net` (v0.5.0 has 4, 8, 12, 16, 24 and 32).

**Never publish `retained=true` on the `/set` command topic**, and never subscribe with the expectation of a retained `/state` value meaning anything at boot — commands shouldn't replay to Loco2MQTT on every reconnect.

## 5. Optional: presence/collision detection and identify (copy if useful)

Not required for basic turnout control, but worth having if two of the new devices might accidentally get the same node/station id:

- Publish `panel/<nodeId>/status` = `"online"` and `panel/<nodeId>/mac` = your own MAC's last 4 hex digits, both **non-retained**, on every connect and every 30s thereafter (`MqttPresenceAnnouncer`).
- Subscribe to your own `panel/<nodeId>/mac` topic; if you ever observe a MAC that isn't your own, a second device is claiming your id (`NodeIdentityGuard`) — this only works because, per §2, your client ID is MAC-derived so both devices can stay connected simultaneously to see each other.
- Subscribe to `panel/<nodeId>/identify`; any message (payload ignored) triggers a visual "flash this device" for 10s (`IdentifyModeTimer` + whatever LED mechanism your device has).

```cpp
// lib/McsEsp32/src/domain/PresenceTopics.h
static std::string statusTopic(int nodeId)   { return "panel/" + std::to_string(nodeId) + "/status"; }
static std::string macTopic(int nodeId)      { return "panel/" + std::to_string(nodeId) + "/mac"; }
static std::string identifyTopic(int nodeId) { return "panel/" + std::to_string(nodeId) + "/identify"; }
```

## 6. PlatformIO setup

```ini
[env:your_new_env]
platform = espressif32
board = esp32dev          ; or whatever your MCU is
framework = arduino
build_unflags = -std=gnu++11   ; the ESP32 Arduino core defaults to gnu++11
build_flags = -std=gnu++17
lib_deps =
    knolleary/PubSubClient@^2.8
```

Add the shared libraries to `lib_deps`, pinned by tag as this repo does:

```ini
    https://github.com/MyTurnyet/mcs-core.git#v0.1.0
    https://github.com/MyTurnyet/mcs-net.git#v0.5.0
```

That brings in `MqttTransport`, `MdnsResolver`, `MqttLink`, `WiFiLink`, `EspMdnsResolver`,
`BrokerAddressResolver`, `NodeIdentityGuard` and the Loco2MQTT state source, plus test fakes
(`testing/FakeMqttTransport.h` and others). `PubSubClient` must still be listed explicitly.
The command side (`TopicScheme`, `PayloadCodec`, the channel → address command adapter) is
still in this repo's `lib/McsEsp32`; reuse it directly or copy those few headers.

## Minimal checklist for the new device

1. WiFi connects (non-blocking retry).
2. `BrokerAddressResolver` + `EspMdnsResolver` resolve `loco2mqtt.local`, falling back to a configured host.
3. `MqttLink` connects with a **MAC-derived** client ID and an LWT.
4. For each turnout you control: publish `CLOSED`/`THROWN` to `loconet/turnout/<address>/set`; subscribe to `loconet/turnout/<address>/state` and apply what comes back to your own indicator/state — don't assume a command you sent is true until the state topic echoes it.
5. Treat "WiFi down," "MQTT down," and "no state echo yet" as three different, distinguishable situations when you're bringing it up on the bench (this project's bring-up notes call this out repeatedly — it's the single most common point of confusion).
