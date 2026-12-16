#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "adapters/ExpanderTurnoutStation.h"
#include "application/ChannelIntents.h"
#include "testing/FakeClock.h"
#include "support/FakeDigitalInput.h"
#include "support/FakeDigitalOutput.h"
#include "support/FakeTurnoutCommandPort.h"

namespace
{
    constexpr unsigned long DEBOUNCE_MS = 30;
    constexpr unsigned long BLINK_MS = 500;
    constexpr int ADDRESS = 101;
    constexpr unsigned long STALE_MS = 75000;

    struct Rig
    {
        explicit Rig(const ChannelInputMode mode = ChannelInputMode::TwoButton)
            : station{ADDRESS, throwInput, closeInput, closedLed, thrownLed, clock, intents.forMode(mode),
                      ExpanderStationSettings{BLINK_MS, LedPairColor::Red, STALE_MS}}
        {
            station.begin();
        }

        FakeDigitalInput throwInput;
        FakeDigitalInput closeInput;
        FakeDigitalOutput closedLed;
        FakeDigitalOutput thrownLed;
        FakeClock clock;
        FakeTurnoutCommandPort commandPort;
        ChannelIntents intents{ADDRESS, commandPort};
        ExpanderTurnoutStation station;

        void pressDebounced()
        {
            station.update();
            clock.advanceBy(DEBOUNCE_MS);
            station.update();
        }

        void pressThrowAndRelease()
        {
            throwInput.active = true;
            pressDebounced();
            throwInput.active = false;
            pressDebounced();
        }

        [[nodiscard]] TurnoutPosition lastSent() const { return commandPort.sentCommands.back().position; }

        [[nodiscard]] bool exactlyOneLit() const { return closedLed.isSet() != thrownLed.isSet(); }
    };
}

TEST_CASE("a debounced throw press sends Thrown")
{
    Rig rig;
    rig.throwInput.active = true;
    rig.pressDebounced();

    REQUIRE(rig.commandPort.sentCommands.size() == 1);
    REQUIRE(rig.commandPort.sentCommands[0].address == ADDRESS);
    REQUIRE(rig.commandPort.sentCommands[0].position == TurnoutPosition::Thrown);
}

TEST_CASE("a debounced close press sends Closed")
{
    Rig rig;
    rig.closeInput.active = true;
    rig.pressDebounced();

    REQUIRE(rig.commandPort.sentCommands.size() == 1);
    REQUIRE(rig.commandPort.sentCommands[0].address == ADDRESS);
    REQUIRE(rig.commandPort.sentCommands[0].position == TurnoutPosition::Closed);
}

TEST_CASE("throw and close pressed in the same tick send both commands, Thrown first")
{
    Rig rig;
    rig.throwInput.active = true;
    rig.closeInput.active = true;
    rig.pressDebounced();

    REQUIRE(rig.commandPort.sentCommands.size() == 2);
    REQUIRE(rig.commandPort.sentCommands[0].position == TurnoutPosition::Thrown);
    REQUIRE(rig.commandPort.sentCommands[1].position == TurnoutPosition::Closed);
}

TEST_CASE("applyFeedback Thrown lights only the thrown LED; Closed lights only the closed LED")
{
    Rig rig;

    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Thrown});
    REQUIRE(rig.thrownLed.isSet());
    REQUIRE_FALSE(rig.closedLed.isSet());

    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Closed});
    REQUIRE(rig.closedLed.isSet());
    REQUIRE_FALSE(rig.thrownLed.isSet());
}

TEST_CASE("feedback for another address leaves the LEDs unchanged")
{
    Rig rig;
    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Thrown});

    rig.station.applyFeedback({ADDRESS + 1, TurnoutPosition::Closed});

    REQUIRE(rig.thrownLed.isSet());
    REQUIRE_FALSE(rig.closedLed.isSet());
}

TEST_CASE("after begin() with no feedback the LEDs alternate every blink interval, exactly one lit")
{
    Rig rig;

    REQUIRE(rig.exactlyOneLit());
    const bool thrownFirst = rig.thrownLed.isSet();
    REQUIRE(thrownFirst); // default color Red

    rig.clock.advanceBy(BLINK_MS);
    rig.station.update();
    REQUIRE(rig.exactlyOneLit());
    REQUIRE(rig.closedLed.isSet());

    rig.clock.advanceBy(BLINK_MS);
    rig.station.update();
    REQUIRE(rig.exactlyOneLit());
    REQUIRE(rig.thrownLed.isSet());
}

TEST_CASE("clearIndicator() after a Thrown feedback returns to the alternating blink")
{
    Rig rig;
    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Thrown});

    rig.station.clearIndicator();
    REQUIRE(rig.exactlyOneLit());
    const bool thrownBefore = rig.thrownLed.isSet();

    rig.clock.advanceBy(BLINK_MS);
    rig.station.update();

    REQUIRE(rig.exactlyOneLit());
    REQUIRE(rig.thrownLed.isSet() != thrownBefore);
}

TEST_CASE("setIdentifying(true) flashes at 150 ms regardless of the blink interval")
{
    Rig rig;
    rig.station.setIdentifying(true);
    REQUIRE(rig.closedLed.isSet());

    rig.clock.advanceBy(150);
    rig.station.update();
    REQUIRE(rig.thrownLed.isSet());
    REQUIRE_FALSE(rig.closedLed.isSet());

    rig.clock.advanceBy(150);
    rig.station.update();
    REQUIRE(rig.closedLed.isSet());
    REQUIRE_FALSE(rig.thrownLed.isSet());
}

TEST_CASE("two-button: feedback for this address sets the confirmed position; clearIndicator forgets it")
{
    Rig rig;
    REQUIRE_FALSE(rig.station.confirmedPosition().isKnown());

    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Thrown});
    REQUIRE(rig.station.confirmedPosition() == ConfirmedPosition(TurnoutPosition::Thrown));

    rig.station.clearIndicator();
    REQUIRE_FALSE(rig.station.confirmedPosition().isKnown());
}

TEST_CASE("toggle: a press with no feedback since begin() sends Closed")
{
    Rig rig(ChannelInputMode::Toggle);
    rig.pressThrowAndRelease();

    REQUIRE(rig.commandPort.sentCommands.size() == 1);
    REQUIRE(rig.commandPort.sentCommands[0].address == ADDRESS);
    REQUIRE(rig.lastSent() == TurnoutPosition::Closed);
}

TEST_CASE("toggle: after Thrown feedback a press sends Closed; after Closed feedback a press sends Thrown")
{
    Rig rig(ChannelInputMode::Toggle);

    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Thrown});
    rig.pressThrowAndRelease();
    REQUIRE(rig.lastSent() == TurnoutPosition::Closed);

    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Closed});
    rig.pressThrowAndRelease();
    REQUIRE(rig.lastSent() == TurnoutPosition::Thrown);
}

TEST_CASE("toggle: two presses with no feedback in between send the same target twice")
{
    Rig rig(ChannelInputMode::Toggle);
    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Closed});

    rig.pressThrowAndRelease();
    rig.pressThrowAndRelease();

    REQUIRE(rig.commandPort.sentCommands.size() == 2);
    REQUIRE(rig.commandPort.sentCommands[0].position == TurnoutPosition::Thrown);
    REQUIRE(rig.commandPort.sentCommands[1].position == TurnoutPosition::Thrown);
}

TEST_CASE("toggle: holding the button sends nothing after the first command")
{
    Rig rig(ChannelInputMode::Toggle);
    rig.throwInput.active = true;
    rig.pressDebounced();
    for (int tick = 0; tick < 10; ++tick)
    {
        rig.clock.advanceBy(DEBOUNCE_MS);
        rig.station.update();
    }

    REQUIRE(rig.commandPort.sentCommands.size() == 1);
}

TEST_CASE("toggle: feedback for another address changes neither the LEDs nor the next target")
{
    Rig rig(ChannelInputMode::Toggle);
    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Closed});

    rig.station.applyFeedback({ADDRESS + 1, TurnoutPosition::Thrown});
    REQUIRE(rig.closedLed.isSet());
    REQUIRE_FALSE(rig.thrownLed.isSet());

    rig.pressThrowAndRelease();
    REQUIRE(rig.lastSent() == TurnoutPosition::Thrown);
}

TEST_CASE("toggle: after Thrown feedback then clearIndicator(), a press sends Closed and the LEDs blink")
{
    Rig rig(ChannelInputMode::Toggle);
    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Thrown});
    rig.station.clearIndicator();

    rig.pressThrowAndRelease();
    REQUIRE(rig.lastSent() == TurnoutPosition::Closed);

    REQUIRE(rig.exactlyOneLit());
    const bool thrownBefore = rig.thrownLed.isSet();
    rig.clock.advanceBy(BLINK_MS);
    rig.station.update();
    REQUIRE(rig.thrownLed.isSet() != thrownBefore);
}

TEST_CASE("toggle: the close input being active sends nothing")
{
    Rig rig(ChannelInputMode::Toggle);
    rig.closeInput.active = true;
    rig.pressDebounced();

    REQUIRE(rig.commandPort.sentCommands.empty());
}

TEST_CASE("a confirmed position is forgotten once no state message arrives within the stale window")
{
    Rig rig;
    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Thrown});
    rig.clock.advanceBy(STALE_MS - 1);
    rig.station.update();
    REQUIRE(rig.station.confirmedPosition() == ConfirmedPosition(TurnoutPosition::Thrown));

    rig.clock.advanceBy(1);
    rig.station.update();
    REQUIRE_FALSE(rig.station.confirmedPosition().isKnown());
}

TEST_CASE("a stale position falls back to the unconfirmed blink")
{
    Rig rig;
    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Thrown});
    rig.clock.advanceBy(STALE_MS);
    rig.station.update();
    const bool thrownBefore = rig.thrownLed.isSet();
    rig.clock.advanceBy(BLINK_MS);
    rig.station.update();

    REQUIRE(rig.thrownLed.isSet() != thrownBefore);
    REQUIRE(rig.exactlyOneLit());
}

TEST_CASE("each state message restarts the stale window")
{
    Rig rig;
    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Closed});
    rig.clock.advanceBy(STALE_MS - 1);
    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Closed});
    rig.clock.advanceBy(STALE_MS - 1);
    rig.station.update();

    REQUIRE(rig.station.confirmedPosition() == ConfirmedPosition(TurnoutPosition::Closed));
}

TEST_CASE("Toggle: a press after the position goes stale sends Closed")
{
    Rig rig(ChannelInputMode::Toggle);
    rig.station.applyFeedback({ADDRESS, TurnoutPosition::Closed});
    rig.clock.advanceBy(STALE_MS);
    rig.pressThrowAndRelease();

    REQUIRE(rig.lastSent() == TurnoutPosition::Closed);
}
