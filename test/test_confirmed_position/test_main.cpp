#include <catch2/catch_test_macros.hpp>

#include "domain/ConfirmedPosition.h"

TEST_CASE("a default confirmed position is unknown")
{
    REQUIRE_FALSE(ConfirmedPosition().isKnown());
}

TEST_CASE("a confirmed position built from a turnout position is known")
{
    REQUIRE(ConfirmedPosition(TurnoutPosition::Thrown).isKnown());
}

TEST_CASE("the toggle target of an unknown position is Closed")
{
    REQUIRE(ConfirmedPosition().toggleTarget() == TurnoutPosition::Closed);
}

TEST_CASE("the toggle target of Thrown is Closed")
{
    REQUIRE(ConfirmedPosition(TurnoutPosition::Thrown).toggleTarget() == TurnoutPosition::Closed);
}

TEST_CASE("the toggle target of Closed is Thrown")
{
    REQUIRE(ConfirmedPosition(TurnoutPosition::Closed).toggleTarget() == TurnoutPosition::Thrown);
}

TEST_CASE("confirmed positions compare equal when both are unknown or both hold the same position")
{
    REQUIRE(ConfirmedPosition() == ConfirmedPosition());
    REQUIRE(ConfirmedPosition(TurnoutPosition::Closed) == ConfirmedPosition(TurnoutPosition::Closed));
    REQUIRE_FALSE(ConfirmedPosition(TurnoutPosition::Closed) == ConfirmedPosition(TurnoutPosition::Thrown));
    REQUIRE_FALSE(ConfirmedPosition() == ConfirmedPosition(TurnoutPosition::Closed));
}
