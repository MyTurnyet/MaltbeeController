#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "adapters/ExpanderDigitalInput.h"
#include "adapters/ExpanderDigitalOutput.h"
#include "support/FakeI2cPort.h"
#include "testing/FakeClock.h"

namespace
{
constexpr uint8_t ADDR = 0x20;
constexpr uint8_t GPIOA = 0x12;
constexpr uint8_t OLATB = 0x15;
}

TEST_CASE("input reflects only its own bit")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, 5);
    ExpanderDigitalInput input1(bank, 1);
    ExpanderDigitalInput input2(bank, 2);

    port.registers[{ADDR, GPIOA}] = 0xFD; // bit 1 low (active)
    bank.refresh();

    REQUIRE(input1.isActive());
    REQUIRE_FALSE(input2.isActive());
}

TEST_CASE("output set/isSet round-trips and does not affect a neighbouring bit")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, 5);
    ExpanderDigitalOutput out3(bank, 3);
    ExpanderDigitalOutput out4(bank, 4);

    out3.set(true);
    REQUIRE(out3.isSet());
    REQUIRE_FALSE(out4.isSet());

    bank.refresh();
    REQUIRE(port.registers[{ADDR, OLATB}] == 0x08);

    out3.set(false);
    REQUIRE_FALSE(out3.isSet());
}
