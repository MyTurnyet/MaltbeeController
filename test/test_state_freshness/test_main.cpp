#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include <climits>

#include "domain/StateFreshness.h"
#include "testing/FakeClock.h"

namespace
{
    constexpr unsigned long WINDOW_MS = 100;
}

TEST_CASE("nothing is stale before the first state message")
{
    FakeClock clock;
    const StateFreshness freshness(clock, WINDOW_MS);
    clock.advanceBy(WINDOW_MS * 10);

    REQUIRE_FALSE(freshness.isStale());
}

TEST_CASE("a state message stays fresh until the window has elapsed")
{
    FakeClock clock;
    StateFreshness freshness(clock, WINDOW_MS);
    freshness.markFresh();
    clock.advanceBy(WINDOW_MS - 1);

    REQUIRE_FALSE(freshness.isStale());
}

TEST_CASE("a state message is stale once the window has elapsed")
{
    FakeClock clock;
    StateFreshness freshness(clock, WINDOW_MS);
    freshness.markFresh();
    clock.advanceBy(WINDOW_MS);

    REQUIRE(freshness.isStale());
}

TEST_CASE("a new state message restarts the window")
{
    FakeClock clock;
    StateFreshness freshness(clock, WINDOW_MS);
    freshness.markFresh();
    clock.advanceBy(WINDOW_MS - 1);
    freshness.markFresh();
    clock.advanceBy(WINDOW_MS - 1);

    REQUIRE_FALSE(freshness.isStale());
}

TEST_CASE("the window survives the millisecond counter wrapping")
{
    FakeClock clock;
    clock.setTo(ULONG_MAX - 10);
    StateFreshness freshness(clock, WINDOW_MS);
    freshness.markFresh();
    clock.advanceBy(20);

    REQUIRE_FALSE(freshness.isStale());
}
