#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "adapters/ExpanderTurnoutStation.h"
#include "testing/FakeClock.h"
#include "support/FakeDigitalInput.h"
#include "support/FakeDigitalOutput.h"
#include "support/FakeTurnoutCommandPort.h"

namespace
{
    constexpr unsigned long DEBOUNCE_MS = 30;
    constexpr unsigned long BLINK_MS = 500;
    constexpr int ADDRESS = 101;

    struct Rig
    {
        FakeDigitalInput throwInput;
        FakeDigitalInput closeInput;
        FakeDigitalOutput closedLed;
        FakeDigitalOutput thrownLed;
        FakeClock clock;
        FakeTurnoutCommandPort commandPort;
        ExpanderTurnoutStation station{ADDRESS, "Test Turnout", throwInput, closeInput, closedLed, thrownLed,
                                       clock, commandPort, BLINK_MS, LedPairColor::Red};

        Rig() { station.begin(); }

        void pressDebounced()
        {
            station.update();
            clock.advanceBy(DEBOUNCE_MS);
            station.update();
        }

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
