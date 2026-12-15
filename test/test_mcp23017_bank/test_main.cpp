#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "adapters/Mcp23017Bank.h"
#include "support/FakeI2cPort.h"
#include "testing/FakeClock.h"

namespace
{
constexpr uint8_t ADDR = 0x20;
constexpr unsigned long INTERVAL = 5;
constexpr uint8_t IODIRA = 0x00;
constexpr uint8_t IODIRB = 0x01;
constexpr uint8_t GPPUA = 0x0C;
constexpr uint8_t GPIOA = 0x12;
constexpr uint8_t OLATB = 0x15;

uint8_t reg(FakeI2cPort& port, uint8_t r)
{
    return port.registers[{ADDR, r}];
}
}

TEST_CASE("ok() is false before the first refresh and true after a successful one")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);

    REQUIRE_FALSE(bank.ok());
    bank.refresh();
    REQUIRE(bank.ok());
}

TEST_CASE("first refresh writes IODIRA=0xFF, IODIRB=0x00, GPPUA=0xFF and the output latch to OLATB")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);

    bank.refresh();

    REQUIRE(reg(port, IODIRA) == 0xFF);
    REQUIRE(reg(port, IODIRB) == 0x00);
    REQUIRE(reg(port, GPPUA) == 0xFF);
    REQUIRE(port.registers.count({ADDR, OLATB}) == 1);
    REQUIRE(reg(port, OLATB) == 0x00);
}

TEST_CASE("inputActive(bit) is true when that GPIOA bit reads low and false when high")
{
    FakeI2cPort port;
    FakeClock clock;
    port.registers[{ADDR, GPIOA}] = 0xFB; // bit 2 low
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);

    bank.refresh();

    REQUIRE(bank.inputActive(2));
    REQUIRE_FALSE(bank.inputActive(3));
}

TEST_CASE("refresh() within the interval does no I2C traffic; after advanceBy(interval) it reads again")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);

    bank.refresh();
    const int readsAfterFirst = port.readCount;
    const size_t writesAfterFirst = port.writes.size();

    bank.refresh();
    REQUIRE(port.readCount == readsAfterFirst);
    REQUIRE(port.writes.size() == writesAfterFirst);

    clock.advanceBy(INTERVAL);
    bank.refresh();
    // each refresh reads GPIOA plus an IODIRB read-back (brown-out detection)
    REQUIRE(port.readCount == readsAfterFirst + 2);
}

TEST_CASE("setOutput(3, true) is written to OLATB as 0x08 on the next refresh, and an unchanged latch is not rewritten")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);
    bank.refresh();

    bank.setOutput(3, true);
    REQUIRE(bank.outputOn(3));
    clock.advanceBy(INTERVAL);
    bank.refresh();
    REQUIRE(reg(port, OLATB) == 0x08);

    const size_t writes = port.writes.size();
    clock.advanceBy(INTERVAL);
    bank.refresh();
    REQUIRE(port.writes.size() == writes);
}

TEST_CASE("an output set before the first refresh is flushed once the chip first answers")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);

    port.failing = true;
    bank.setOutput(0, true);
    bank.refresh();
    REQUIRE_FALSE(bank.ok());

    port.failing = false;
    clock.advanceBy(INTERVAL);
    bank.refresh();
    REQUIRE(bank.ok());
    REQUIRE(reg(port, OLATB) == 0x01);
}

TEST_CASE("a NACK makes ok() false and inputActive false even if the register says low; recovery rewrites config and latch")
{
    FakeI2cPort port;
    FakeClock clock;
    port.registers[{ADDR, GPIOA}] = 0xFE; // bit 0 low
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);
    bank.setOutput(1, true);
    bank.refresh();
    REQUIRE(bank.ok());
    REQUIRE(bank.inputActive(0));

    port.failing = true;
    clock.advanceBy(INTERVAL);
    bank.refresh();
    REQUIRE_FALSE(bank.ok());
    REQUIRE_FALSE(bank.inputActive(0));

    // chip "power-cycled": config registers lost
    port.registers[{ADDR, IODIRA}] = 0x00;
    port.registers[{ADDR, IODIRB}] = 0xFF;
    port.registers[{ADDR, GPPUA}] = 0x00;
    port.registers[{ADDR, OLATB}] = 0x00;
    port.failing = false;
    clock.advanceBy(INTERVAL);
    bank.refresh();

    REQUIRE(bank.ok());
    REQUIRE(reg(port, IODIRA) == 0xFF);
    REQUIRE(reg(port, IODIRB) == 0x00);
    REQUIRE(reg(port, GPPUA) == 0xFF);
    REQUIRE(reg(port, OLATB) == 0x02);
    REQUIRE(bank.inputActive(0));
}

TEST_CASE("a silent chip reset (IODIRB back to 0xFF, no NACK) is detected as a fault and re-initialized on the next run")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);
    bank.setOutput(1, true);
    bank.refresh();
    REQUIRE(bank.ok());

    // brown-out: chip resets to power-on defaults but keeps answering
    port.registers[{ADDR, IODIRA}] = 0xFF;
    port.registers[{ADDR, IODIRB}] = 0xFF;
    port.registers[{ADDR, GPPUA}] = 0x00;
    port.registers[{ADDR, OLATB}] = 0x00;
    clock.advanceBy(INTERVAL);
    bank.refresh();
    REQUIRE_FALSE(bank.ok());

    clock.advanceBy(INTERVAL);
    bank.refresh();
    REQUIRE(bank.ok());
    REQUIRE(reg(port, IODIRB) == 0x00);
    REQUIRE(reg(port, GPPUA) == 0xFF);
    REQUIRE(reg(port, OLATB) == 0x02);
}
