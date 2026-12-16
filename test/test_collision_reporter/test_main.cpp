#include <catch2/catch_test_macros.hpp>

#include "application/CollisionReporter.h"
#include "domain/NodeIdentityGuard.h"
#include "support/FakeUartPort.h"

TEST_CASE("no collision logs nothing")
{
    NodeIdentityGuard guard("AB12");
    FakeUartPort uart;
    CollisionReporter reporter(guard, "AB12", "node", uart);

    reporter.update();

    REQUIRE(uart.written.empty());
}

TEST_CASE("seeing its own mac is not a collision and logs nothing")
{
    NodeIdentityGuard guard("AB12");
    FakeUartPort uart;
    CollisionReporter reporter(guard, "AB12", "node", uart);
    guard.onMacObserved("AB12");

    reporter.update();

    REQUIRE(uart.written.empty());
}

TEST_CASE("a collision logs both macs, using the board noun")
{
    NodeIdentityGuard guard("AB12");
    FakeUartPort uart;
    CollisionReporter reporter(guard, "AB12", "panel", uart);
    guard.onMacObserved("CD34");

    reporter.update();

    REQUIRE(uart.written ==
            "NodeId collision detected: this panel is AB12, another panel claiming this node id is CD34\n");
}

TEST_CASE("a collision is logged once, not on every update while it lasts")
{
    NodeIdentityGuard guard("AB12");
    FakeUartPort uart;
    CollisionReporter reporter(guard, "AB12", "node", uart);
    guard.onMacObserved("CD34");

    reporter.update();
    reporter.update();
    reporter.update();

    REQUIRE(uart.written ==
            "NodeId collision detected: this node is AB12, another node claiming this node id is CD34\n");
}

TEST_CASE("a collision that starts after earlier quiet updates is still logged")
{
    NodeIdentityGuard guard("AB12");
    FakeUartPort uart;
    CollisionReporter reporter(guard, "AB12", "node", uart);
    reporter.update();
    guard.onMacObserved("CD34");

    reporter.update();

    REQUIRE(uart.written ==
            "NodeId collision detected: this node is AB12, another node claiming this node id is CD34\n");
}

TEST_CASE("each reporter keeps its own logged state")
{
    NodeIdentityGuard guard("AB12");
    FakeUartPort first;
    FakeUartPort second;
    CollisionReporter firstReporter(guard, "AB12", "node", first);
    CollisionReporter secondReporter(guard, "AB12", "node", second);
    guard.onMacObserved("CD34");

    firstReporter.update();
    secondReporter.update();

    REQUIRE(first.written == second.written);
    REQUIRE_FALSE(second.written.empty());
}
