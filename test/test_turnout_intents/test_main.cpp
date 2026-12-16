#include <catch2/catch_test_macros.hpp>

#include "application/ChannelIntents.h"
#include "application/ToggleIntent.h"
#include "application/TwoButtonIntent.h"
#include "support/FakeTurnoutCommandPort.h"

namespace
{
    constexpr int ADDRESS = 7;
    constexpr PanelPresses NONE{false, false};
    constexpr PanelPresses THROW{true, false};
    constexpr PanelPresses CLOSE{false, true};
    constexpr PanelPresses BOTH{true, true};
    const ConfirmedPosition UNKNOWN{};
    const ConfirmedPosition CLOSED{TurnoutPosition::Closed};
    const ConfirmedPosition THROWN{TurnoutPosition::Thrown};

    void requireSent(const FakeTurnoutCommandPort& port, const TurnoutPosition position)
    {
        REQUIRE(port.sentCommands.size() == 1);
        REQUIRE(port.sentCommands[0].address == ADDRESS);
        REQUIRE(port.sentCommands[0].position == position);
    }
}

TEST_CASE("two-button: a throw press sends Thrown")
{
    FakeTurnoutCommandPort port;
    TwoButtonIntent intent(ADDRESS, port);
    intent.onPresses(THROW, CLOSED);
    requireSent(port, TurnoutPosition::Thrown);
}

TEST_CASE("two-button: a close press sends Closed")
{
    FakeTurnoutCommandPort port;
    TwoButtonIntent intent(ADDRESS, port);
    intent.onPresses(CLOSE, THROWN);
    requireSent(port, TurnoutPosition::Closed);
}

TEST_CASE("two-button: both presses in one tick send Thrown then Closed")
{
    FakeTurnoutCommandPort port;
    TwoButtonIntent intent(ADDRESS, port);
    intent.onPresses(BOTH, UNKNOWN);
    REQUIRE(port.sentCommands.size() == 2);
    REQUIRE(port.sentCommands[0].position == TurnoutPosition::Thrown);
    REQUIRE(port.sentCommands[1].position == TurnoutPosition::Closed);
}

TEST_CASE("two-button: no press sends nothing")
{
    FakeTurnoutCommandPort port;
    TwoButtonIntent intent(ADDRESS, port);
    intent.onPresses(NONE, UNKNOWN);
    REQUIRE(port.sentCommands.empty());
}

TEST_CASE("toggle: a press while unknown sends Closed")
{
    FakeTurnoutCommandPort port;
    ToggleIntent intent(ADDRESS, port);
    intent.onPresses(THROW, UNKNOWN);
    requireSent(port, TurnoutPosition::Closed);
}

TEST_CASE("toggle: a press while Closed sends Thrown")
{
    FakeTurnoutCommandPort port;
    ToggleIntent intent(ADDRESS, port);
    intent.onPresses(THROW, CLOSED);
    requireSent(port, TurnoutPosition::Thrown);
}

TEST_CASE("toggle: a press while Thrown sends Closed")
{
    FakeTurnoutCommandPort port;
    ToggleIntent intent(ADDRESS, port);
    intent.onPresses(THROW, THROWN);
    requireSent(port, TurnoutPosition::Closed);
}

TEST_CASE("toggle: the close input is ignored")
{
    FakeTurnoutCommandPort port;
    ToggleIntent intent(ADDRESS, port);
    intent.onPresses(CLOSE, CLOSED);
    REQUIRE(port.sentCommands.empty());
}

TEST_CASE("channel intents: TwoButton mode gives the two-button intent")
{
    FakeTurnoutCommandPort port;
    ChannelIntents intents(ADDRESS, port);
    intents.forMode(ChannelInputMode::TwoButton).onPresses(CLOSE, CLOSED);
    requireSent(port, TurnoutPosition::Closed);
}

TEST_CASE("channel intents: Toggle mode gives the toggle intent")
{
    FakeTurnoutCommandPort port;
    ChannelIntents intents(ADDRESS, port);
    intents.forMode(ChannelInputMode::Toggle).onPresses(THROW, CLOSED);
    requireSent(port, TurnoutPosition::Thrown);
}
