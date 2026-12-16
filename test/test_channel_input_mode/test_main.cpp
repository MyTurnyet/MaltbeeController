#include <catch2/catch_test_macros.hpp>

#include "domain/ChannelInputMode.h"

TEST_CASE("input mode names are two-button and toggle")
{
    REQUIRE(std::string(inputModeName(ChannelInputMode::TwoButton)) == "two-button");
    REQUIRE(std::string(inputModeName(ChannelInputMode::Toggle)) == "toggle");
}

TEST_CASE("parseInputMode accepts each name and reports the mode")
{
    ChannelInputMode mode = ChannelInputMode::TwoButton;
    REQUIRE(parseInputMode("toggle", mode));
    REQUIRE(mode == ChannelInputMode::Toggle);
    REQUIRE(parseInputMode("two-button", mode));
    REQUIRE(mode == ChannelInputMode::TwoButton);
}

TEST_CASE("parseInputMode rejects anything else and leaves the mode unchanged")
{
    ChannelInputMode mode = ChannelInputMode::Toggle;
    REQUIRE_FALSE(parseInputMode("Toggle", mode));
    REQUIRE_FALSE(parseInputMode("", mode));
    REQUIRE_FALSE(parseInputMode("two", mode));
    REQUIRE(mode == ChannelInputMode::Toggle);
}

TEST_CASE("a stored value maps back to its mode; anything unknown is TwoButton")
{
    REQUIRE(inputModeFromStored(0) == ChannelInputMode::TwoButton);
    REQUIRE(inputModeFromStored(1) == ChannelInputMode::Toggle);
    REQUIRE(inputModeFromStored(7) == ChannelInputMode::TwoButton);
    REQUIRE(inputModeFromStored(-1) == ChannelInputMode::TwoButton);
}
