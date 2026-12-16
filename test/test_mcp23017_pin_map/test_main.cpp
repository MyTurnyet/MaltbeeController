#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

// Arduino.h defines this function-like macro on every ESP32 build. Defining it
// here makes the native test fail the way the ESP32 build would if the pin map
// ever names a member bit() again.
#define bit(b) (1UL << (b))
#include "domain/Mcp23017PinMap.h"

namespace
{
bool samePin(const Mcp23017Pin& actual, const Mcp23017Port port, const int bit)
{
    return actual.port() == port && actual.bitNumber() == bit;
}
}

TEST_CASE("logical inputs 0-6 are GPA0-GPA6")
{
    const Mcp23017PinMap map;
    for (int signal = 0; signal < 7; ++signal)
    {
        REQUIRE(samePin(map.inputPin(signal), Mcp23017Port::A, signal));
    }
}

TEST_CASE("logical input 7 (the 4c close button) is GPB0, because GPA7 is output-only")
{
    const Mcp23017PinMap map;
    REQUIRE(samePin(map.inputPin(7), Mcp23017Port::B, 0));
}

TEST_CASE("logical output 0 (the 1t thrown LED) is GPA7")
{
    const Mcp23017PinMap map;
    REQUIRE(samePin(map.outputPin(0), Mcp23017Port::A, 7));
}

TEST_CASE("logical outputs 1-7 are GPB1-GPB7")
{
    const Mcp23017PinMap map;
    for (int signal = 1; signal < 8; ++signal)
    {
        REQUIRE(samePin(map.outputPin(signal), Mcp23017Port::B, signal));
    }
}

TEST_CASE("a pin's mask is its bit within the port register")
{
    REQUIRE(Mcp23017Pin(Mcp23017Port::A, 7).mask() == 0x80);
    REQUIRE(Mcp23017Pin(Mcp23017Port::B, 0).mask() == 0x01);
}

TEST_CASE("direction masks: IODIRA 0x7F and IODIRB 0x01 (1 = input)")
{
    const Mcp23017PinMap map;
    REQUIRE(map.directionMask(Mcp23017Port::A) == 0x7F);
    REQUIRE(map.directionMask(Mcp23017Port::B) == 0x01);
}

TEST_CASE("pull-up masks: GPPUA 0x7F and GPPUB 0x01 (every input pulled up)")
{
    const Mcp23017PinMap map;
    REQUIRE(map.pullUpMask(Mcp23017Port::A) == 0x7F);
    REQUIRE(map.pullUpMask(Mcp23017Port::B) == 0x01);
}

TEST_CASE("signals 0-7 exist; anything outside that range does not")
{
    const Mcp23017PinMap map;
    REQUIRE(map.hasSignal(0));
    REQUIRE(map.hasSignal(7));
    REQUIRE_FALSE(map.hasSignal(-1));
    REQUIRE_FALSE(map.hasSignal(8));
}

TEST_CASE("the pin map is usable at compile time")
{
    constexpr Mcp23017PinMap map;
    static_assert(map.directionMask(Mcp23017Port::B) == 0x01, "IODIRB");
    static_assert(map.outputPin(0).mask() == 0x80, "1t LED on GPA7");
    SUCCEED();
}
