#include <Arduino.h>

#include <deque>
#include <string>

#include <nvs_flash.h>

#include "adapters/ActivityTrackingTurnoutCommandPort.h"
#include "adapters/ArduinoClock.h"
#include "adapters/ArduinoDigitalInput.h"
#include "adapters/ArduinoDigitalOutput.h"
#include "adapters/ButtonSetupModeTrigger.h"
#include "adapters/CaptivePortalServer.h"
#include "adapters/EitherActiveDigitalInput.h"
#include "adapters/EspDeviceIdentity.h"
#include "adapters/EspMdnsResolver.h"
#include "adapters/EspUartPort.h"
#include "adapters/ExpanderDigitalInput.h"
#include "adapters/ExpanderDigitalOutput.h"
#include "adapters/ExpanderTurnoutStation.h"
#include "adapters/GatedDigitalInput.h"
#include "adapters/Loco2MqttFeedbackSource.h"
#include "adapters/Loco2MqttTurnoutCommandAdapter.h"
#include "adapters/Mcp23017Bank.h"
#include "adapters/MqttLink.h"
#include "adapters/NvsConfigStore.h"
#include "adapters/NvsSetupModeRequestStore.h"
#include "adapters/SerialCommissioningAdapter.h"
#include "adapters/TwoWireI2cPort.h"
#include "adapters/WebFormCommissioningAdapter.h"
#include "adapters/WiFiLink.h"
#include "application/BankHealthMonitor.h"
#include "application/BrokerAddressResolver.h"
#include "application/ChannelIntents.h"
#include "application/CollisionReporter.h"
#include "application/CommissioningSession.h"
#include "application/MqttPresenceAnnouncer.h"
#include "domain/BootMode.h"
#include "domain/BootModeSelector.h"
#include "domain/IdentifyModeTimer.h"
#include "domain/LedPairDriver.h"
#include "domain/MacAddress.h"
#include "domain/NodeConfig.h"
#include "domain/NodeIdentityGuard.h"
#include "domain/PresenceTopics.h"
#include "domain/SetupApName.h"
#include "domain/StatusLedDriver.h"
#include "domain/TileChannelMap.h"

#ifndef TILE_COUNT
#error "TILE_COUNT must be defined by the build environment (esp32tile32)"
#endif

namespace
{
    constexpr int kTileCount = TILE_COUNT;
    static_assert(kTileCount >= 1 && kTileCount <= 4, "TILE_COUNT must be between 1 and 4");
    constexpr int kChannels = 8 * kTileCount;
    constexpr int kBankCount = 2 * kTileCount;

    constexpr unsigned long UART_BAUD_RATE = 115200;
    constexpr unsigned long SETUP_TRIGGER_HOLD_MS = 3000;
    constexpr unsigned long BLINK_INTERVAL_MS = 500;
    constexpr LedPairColor DEFAULT_LED_COLOR = LedPairColor::Red;
    // Loco2MQTT republishes every turnout's state every 30 s (not retained).
    // 2.5 intervals: one lost message is tolerated, two in a row mean unknown.
    constexpr unsigned long STATE_STALE_AFTER_MS = 75000;
    constexpr ExpanderStationSettings STATION_SETTINGS{BLINK_INTERVAL_MS, DEFAULT_LED_COLOR, STATE_STALE_AFTER_MS};
    constexpr unsigned long RETRY_INTERVAL_MS = 5000;
    constexpr unsigned long BROKER_RESOLVE_INTERVAL_MS = 60000;
    constexpr unsigned long IDENTIFY_DURATION_MS = 10000;
    constexpr int BOOT_BUTTON_GPIO = 0;
    constexpr int SETUP_BUTTON_GPIO = 16;
    constexpr int NETWORK_STATUS_LED_GPIO = 18;
    constexpr int ACTIVITY_LED_GPIO = 17;
    constexpr unsigned long NETWORK_LED_SLOW_BLINK_MS = 500;
    constexpr unsigned long NETWORK_LED_FAST_BLINK_MS = 150;
    constexpr unsigned long ACTIVITY_FLASH_DURATION_MS = 150;
    constexpr int I2C_SDA_GPIO = 21;
    constexpr int I2C_SCL_GPIO = 22;
    constexpr unsigned long I2C_CLOCK_HZ = 100000;
    constexpr unsigned long BANK_REFRESH_INTERVAL_MS = 5;
}

namespace
{
    struct NvsBootstrap
    {
        NvsBootstrap()
        {
            // ESP-IDF runs global constructors before app_main(), so Arduino's
            // initArduino() has not yet called nvs_flash_init() when the globals
            // below read NVS. Initialize it here (idempotent - initArduino()'s
            // later call returns ESP_OK) so this boot's config is the one
            // commissioning actually saved.
            esp_err_t err = nvs_flash_init();
            if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
            {
                nvs_flash_erase();
                nvs_flash_init();
            }
        }
    };

    // One turnout channel's expander wiring: throw/close inputs (gated so a
    // nodeId collision can suppress them), thrown/closed LED outputs, and the
    // station composing them. Self-referential, so never copied or moved -
    // held in a std::deque, which never relocates its elements.
    struct TileChannel
    {
        TileChannel(const int channelIndex, Mcp23017Bank& bank, Clock& clock, TurnoutCommandPort& commandPort,
                    const ChannelInputMode inputMode)
            : slot(tileChannelSlot(channelIndex))
            , throwRaw(bank, slot.throwBit)
            , closeRaw(bank, slot.closeBit)
            , throwGated(throwRaw)
            , closeGated(closeRaw)
            , thrownLed(bank, slot.throwBit)
            , closedLed(bank, slot.closeBit)
            , intents(channelIndex + 1, commandPort)
            , station(channelIndex + 1, throwGated, closeGated, closedLed, thrownLed, clock,
                      intents.forMode(inputMode), STATION_SETTINGS)
        {
        }

        TileChannel(const TileChannel&) = delete;
        TileChannel& operator=(const TileChannel&) = delete;

        TileChannelSlot slot;
        ExpanderDigitalInput throwRaw;
        ExpanderDigitalInput closeRaw;
        GatedDigitalInput throwGated;
        GatedDigitalInput closeGated;
        ExpanderDigitalOutput thrownLed;
        ExpanderDigitalOutput closedLed;
        ChannelIntents intents;
        ExpanderTurnoutStation station;
    };
}

NvsBootstrap nvsBootstrap;

ArduinoClock systemClock;

const MacAddress ownMac = EspDeviceIdentity().mac();

EspUartPort uartPort(UART_BAUD_RATE);
BasicNvsConfigStore<kChannels> configStore;
BasicCommissioningSession<kChannels> commissioningSession(configStore);
BasicSerialCommissioningAdapter<kChannels> serialCommissioningAdapter(uartPort, commissioningSession);
BasicWebFormCommissioningAdapter<kChannels> webFormAdapter(commissioningSession);
BasicCaptivePortalServer<kChannels> captivePortalServer(webFormAdapter);

NvsSetupModeRequestStore setupModeRequestStore;
BasicNodeConfig<kChannels> runningConfig = configStore.load();
const bool wirelessSetupRequested = setupModeRequestStore.consumeRequest();
const BootMode bootMode = BootModeSelector::select(runningConfig, wirelessSetupRequested);
const bool configValid = runningConfig.validate().empty();

ArduinoDigitalInput bootButton(BOOT_BUTTON_GPIO, /*activeLow=*/true, /*useInternalPullup=*/true);
ArduinoDigitalInput setupButton(SETUP_BUTTON_GPIO, /*activeLow=*/true, /*useInternalPullup=*/true);
EitherActiveDigitalInput setupTriggerInput(bootButton, setupButton);
ButtonSetupModeTrigger setupTrigger(setupTriggerInput, systemClock, SETUP_TRIGGER_HOLD_MS);

TwoWireI2cPort i2cPort(I2C_SDA_GPIO, I2C_SCL_GPIO, I2C_CLOCK_HZ);

// Bank index = tile * 2 + chip, matching tileBankIndex().
std::deque<Mcp23017Bank> banks = [] {
    std::deque<Mcp23017Bank> built;
    for (int tile = 0; tile < kTileCount; ++tile)
    {
        for (int chip = 0; chip < 2; ++chip)
        {
            built.emplace_back(i2cPort, tileChipAddress(tile, chip), systemClock, BANK_REFRESH_INTERVAL_MS);
        }
    }
    return built;
}();

// One health monitor per bank, in bank-index order. Must be declared after
// banks and uartPort: each monitor holds references into both.
std::deque<BankHealthMonitor> bankMonitors = [] {
    std::deque<BankHealthMonitor> built;
    for (int index = 0; index < kBankCount; ++index)
    {
        built.emplace_back(banks[index], index, uartPort);
    }
    return built;
}();

ArduinoDigitalOutput networkStatusLedGpio(NETWORK_STATUS_LED_GPIO, /*activeLow=*/false);
ArduinoDigitalOutput activityLedGpio(ACTIVITY_LED_GPIO, /*activeLow=*/false);
StatusLedDriver networkStatusLedDriver(networkStatusLedGpio, systemClock, NETWORK_LED_SLOW_BLINK_MS,
                                         NETWORK_LED_FAST_BLINK_MS);
IdentifyModeTimer activityFlashTimer(systemClock, ACTIVITY_FLASH_DURATION_MS);

WiFiLink wifiLink(systemClock, RETRY_INTERVAL_MS);

const std::string mqttClientId = "maltbee-tile-" + ownMac.lastFourHexDigits();
const std::string mqttWillTopic = PresenceTopics::statusTopic(runningConfig.nodeId);
const std::string mqttWillMessage = "offline";

EspMdnsResolver mdnsResolver("maltbee-tile-" + ownMac.lastFourHexDigits());
BrokerAddressResolver brokerAddressResolver(mdnsResolver, systemClock, BROKER_RESOLVE_INTERVAL_MS);
MqttLink mqttLink(systemClock, RETRY_INTERVAL_MS, mqttClientId, mqttWillTopic, mqttWillMessage, brokerAddressResolver);

NodeIdentityGuard identityGuard(ownMac.lastFourHexDigits());
CollisionReporter collisionReporter(identityGuard, ownMac.lastFourHexDigits(), "node", uartPort);
MqttPresenceAnnouncer presenceAnnouncer(mqttLink, systemClock, runningConfig.nodeId, ownMac.lastFourHexDigits());
IdentifyModeTimer identifyTimer(systemClock, IDENTIFY_DURATION_MS);

BasicLoco2MqttTurnoutCommandAdapter<kChannels> turnoutCommandPort(mqttLink, runningConfig.channelTurnoutAddresses);
BasicLoco2MqttFeedbackSource<kChannels> feedbackSource(mqttLink, runningConfig.channelTurnoutAddresses);

ActivityTrackingTurnoutCommandPort activityTrackingCommandPort(turnoutCommandPort, activityFlashTimer);

// Must be declared after banks and activityTrackingCommandPort: each channel
// holds references into both.
std::deque<TileChannel> channels = [] {
    std::deque<TileChannel> built;
    for (int i = 0; i < kChannels; ++i)
    {
        built.emplace_back(i, banks[tileBankIndex(tileChannelSlot(i))], systemClock, activityTrackingCommandPort,
                           runningConfig.channelInputModes[i]);
    }
    return built;
}();

namespace
{
    bool bankOkFor(const TileChannel& channel)
    {
        return banks[tileBankIndex(channel.slot)].ok();
    }

    void refreshBanks()
    {
        for (auto& bank : banks)
        {
            bank.refresh();
        }
    }

    // One serial line per bank health edge (see BankHealthMonitor).
    void logBankHealthEdges()
    {
        for (auto& monitor : bankMonitors)
        {
            monitor.update();
        }
    }
}

void setup()
{
    uartPort.begin();

    bootButton.begin();
    setupButton.begin();

    i2cPort.begin();

    for (auto& channel : channels)
    {
        channel.station.begin();
    }

    // No boot-mode indicator object: ExpanderTurnoutStation exposes no driver,
    // so wireless-setup mode is shown by the identify flash directly.
    for (auto& channel : channels)
    {
        channel.station.setIdentifying(bootMode == BootMode::WirelessSetup);
    }

    networkStatusLedGpio.begin();
    activityLedGpio.begin();
    networkStatusLedDriver.begin();

    if (bootMode == BootMode::WirelessSetup)
    {
        const std::string apName = SetupApName::from(ownMac);
        captivePortalServer.begin(apName);
        uartPort.write("MaltBee tile head in wireless setup mode. Connect to " + apName + "\n");
        return;
    }

    if (configValid)
    {
        wifiLink.begin(runningConfig.wifiSsid, runningConfig.wifiPassword);
        mqttLink.begin(runningConfig.brokerHost, runningConfig.brokerPort);
        mqttLink.subscribe(PresenceTopics::macTopic(runningConfig.nodeId),
                            [](const std::string& payload) { identityGuard.onMacObserved(payload); });
        mqttLink.subscribe(PresenceTopics::identifyTopic(runningConfig.nodeId),
                            [](const std::string&) { identifyTimer.trigger(); });
    }

    uartPort.write(configValid ? "MaltBee tile head ready (configured).\n"
                                : "MaltBee tile head needs commissioning. Type 'show'.\n");
}

void loop()
{
    // First every tick: inputs read below and outputs written last tick both
    // go through the banks' caches.
    refreshBanks();
    logBankHealthEdges();

    serialCommissioningAdapter.poll();
    if (serialCommissioningAdapter.rebootRequested())
    {
        Serial.flush();
        ESP.restart();
    }

    if (bootMode == BootMode::WirelessSetup)
    {
        captivePortalServer.poll();
        for (auto& channel : channels)
        {
            channel.station.update();
        }
        return;
    }

    setupTrigger.update();

    const bool collision = identityGuard.collisionDetected();
    collisionReporter.update();

    for (auto& channel : channels)
    {
        channel.throwGated.setSuppressed(collision);
        channel.closeGated.setSuppressed(collision);
    }

    if (setupTrigger.requested())
    {
        const bool stored = setupModeRequestStore.requestOnNextBoot();
        if (stored)
        {
            uartPort.write("Entering wireless setup...\n");
            Serial.flush();
            ESP.restart();
        }
        else
        {
            uartPort.write("Failed to persist wireless setup request; staying in normal mode.\n");
        }
    }

    if (configValid)
    {
        wifiLink.poll();
        if (wifiLink.connected())
        {
            mqttLink.poll();
        }
    }

    StatusLedDriver::State networkLedState;
    if (collision)
    {
        networkLedState = StatusLedDriver::State::FastBlink;
    }
    else if (!wifiLink.connected())
    {
        networkLedState = StatusLedDriver::State::Off;
    }
    else if (!mqttLink.connected())
    {
        networkLedState = StatusLedDriver::State::SlowBlink;
    }
    else
    {
        networkLedState = StatusLedDriver::State::On;
    }
    networkStatusLedDriver.setState(networkLedState);
    networkStatusLedDriver.update();

    presenceAnnouncer.update(mqttLink.connected());

    const bool feedbackLive = configValid && mqttLink.connected() && !collision;
    if (feedbackLive)
    {
        TurnoutFeedback feedback{};
        while (feedbackSource.poll(feedback))
        {
            activityFlashTimer.trigger();
            for (auto& channel : channels)
            {
                channel.station.applyFeedback(feedback);
            }
        }
    }

    // A faulted bank's LEDs must not keep showing a confirmed state, so a
    // station falls back to the unconfirmed blink on its own bank's fault
    // as well as on the panel-wide conditions.
    for (auto& channel : channels)
    {
        if (!feedbackLive || !bankOkFor(channel))
        {
            channel.station.clearIndicator();
        }
    }

    // Must run before the station.update() loop below (and after
    // mqttLink.poll(), which is where a fresh trigger() lands) so a new
    // identify activation takes visible effect the same tick it arrives.
    if (bootMode == BootMode::Normal)
    {
        const bool identifying = identifyTimer.isActive();
        for (auto& channel : channels)
        {
            channel.station.setIdentifying(identifying);
        }
    }

    for (auto& channel : channels)
    {
        channel.station.update();
    }

    // Must run after the station.update() loop above, where a same-tick send
    // actually reaches activityTrackingCommandPort and calls trigger().
    activityLedGpio.set(activityFlashTimer.isActive());
}
