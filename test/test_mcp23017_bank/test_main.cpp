#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "adapters/Mcp23017Bank.h"
#include "domain/TileChannelMap.h"
#include "support/FakeI2cPort.h"
#include "testing/FakeClock.h"

namespace
{
constexpr uint8_t ADDR = 0x20;
constexpr unsigned long INTERVAL = 5;
constexpr uint8_t IODIRA = 0x00;
constexpr uint8_t IODIRB = 0x01;
constexpr uint8_t GPPUA = 0x0C;
constexpr uint8_t GPPUB = 0x0D;
constexpr uint8_t GPIOA = 0x12;
constexpr uint8_t GPIOB = 0x13;
constexpr uint8_t OLATA = 0x14;
constexpr uint8_t OLATB = 0x15;

uint8_t reg(FakeI2cPort& port, uint8_t r)
{
    return port.registers[{ADDR, r}];
}

int writesTo(const FakeI2cPort& port, uint8_t r)
{
    int count = 0;
    for (const RegisterWrite& write : port.writes)
    {
        count += (write.address == ADDR && write.reg == r) ? 1 : 0;
    }
    return count;
}

void requireConfigured(FakeI2cPort& port)
{
    REQUIRE(reg(port, IODIRA) == 0x7F);
    REQUIRE(reg(port, IODIRB) == 0x01);
    REQUIRE(reg(port, GPPUA) == 0x7F);
    REQUIRE(reg(port, GPPUB) == 0x01);
}

void runAgain(Mcp23017Bank& bank, FakeClock& clock)
{
    clock.advanceBy(INTERVAL);
    bank.refresh();
}

struct Pin
{
    uint8_t reg;
    uint8_t mask;
};

void requireInputOn(const int bit, const Pin pin)
{
    FakeI2cPort port;
    FakeClock clock;
    port.registers[{ADDR, pin.reg}] = static_cast<uint8_t>(~pin.mask);
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);
    bank.refresh();
    REQUIRE(bank.inputActive(bit));
}

void requireOutputOn(const int bit, const Pin pin)
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);
    bank.setOutput(bit, true);
    bank.refresh();
    REQUIRE(reg(port, pin.reg) == pin.mask);
}

struct ChannelPins
{
    Pin throwIn;
    Pin closeIn;
    Pin thrownOut;
    Pin closedOut;
};

void requireChannelPins(const int channel, const uint8_t chipAddress, const ChannelPins& pins)
{
    const TileChannelSlot slot = tileChannelSlot(channel);
    REQUIRE(tileChipAddress(slot.tile, slot.chip) == chipAddress);
    requireInputOn(slot.throwBit, pins.throwIn);
    requireInputOn(slot.closeBit, pins.closeIn);
    requireOutputOn(slot.throwBit, pins.thrownOut);
    requireOutputOn(slot.closeBit, pins.closedOut);
}

constexpr ChannelPins FIRST_GROUP{{GPIOA, 0x01}, {GPIOA, 0x02}, {OLATA, 0x80}, {OLATB, 0x02}};
constexpr ChannelPins FOURTH_GROUP{{GPIOA, 0x40}, {GPIOB, 0x01}, {OLATB, 0x40}, {OLATB, 0x80}};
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

TEST_CASE("first refresh writes IODIRA=0x7F, IODIRB=0x01, GPPUA=0x7F, GPPUB=0x01 and both output latches")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);

    bank.refresh();

    requireConfigured(port);
    REQUIRE(writesTo(port, OLATA) == 1);
    REQUIRE(writesTo(port, OLATB) == 1);
    REQUIRE(reg(port, OLATA) == 0x00);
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

TEST_CASE("logical inputs 0-6 come from GPIOA bits 0-6")
{
    for (int bit = 0; bit < 7; ++bit)
    {
        FakeI2cPort port;
        FakeClock clock;
        port.registers[{ADDR, GPIOA}] = static_cast<uint8_t>(~(1U << bit));
        Mcp23017Bank bank(port, ADDR, clock, INTERVAL);

        bank.refresh();

        for (int signal = 0; signal < 8; ++signal)
        {
            REQUIRE(bank.inputActive(signal) == (signal == bit));
        }
    }
}

TEST_CASE("logical input 7 (4c close button) comes from GPIOB bit 0")
{
    FakeI2cPort port;
    FakeClock clock;
    port.registers[{ADDR, GPIOB}] = 0xFE;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);

    bank.refresh();

    REQUIRE(bank.inputActive(7));
    REQUIRE_FALSE(bank.inputActive(0));
}

TEST_CASE("GPIOA bit 7 low (the 1t LED output pin) does not make any input active")
{
    FakeI2cPort port;
    FakeClock clock;
    port.registers[{ADDR, GPIOA}] = 0x7F;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);

    bank.refresh();

    for (int signal = 0; signal < 8; ++signal)
    {
        REQUIRE_FALSE(bank.inputActive(signal));
    }
}

TEST_CASE("GPIOB bits 1-7 low (output pins) do not make input 7 active")
{
    FakeI2cPort port;
    FakeClock clock;
    port.registers[{ADDR, GPIOB}] = 0x01;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);

    bank.refresh();

    REQUIRE_FALSE(bank.inputActive(7));
}

TEST_CASE("inputActive is false for a bit outside 0-7")
{
    FakeI2cPort port;
    FakeClock clock;
    port.registers[{ADDR, GPIOA}] = 0x00;
    port.registers[{ADDR, GPIOB}] = 0x00;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);

    bank.refresh();

    REQUIRE_FALSE(bank.inputActive(-1));
    REQUIRE_FALSE(bank.inputActive(8));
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

    runAgain(bank, clock);
    // each refresh reads GPIOA, GPIOB, plus IODIRA and IODIRB read-backs (brown-out detection)
    REQUIRE(port.readCount == readsAfterFirst + 4);
}

TEST_CASE("setOutput(3, true) is written to OLATB as 0x08 on the next refresh, and an unchanged latch is not rewritten")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);
    bank.refresh();

    bank.setOutput(3, true);
    REQUIRE(bank.outputOn(3));
    runAgain(bank, clock);
    REQUIRE(reg(port, OLATB) == 0x08);

    const size_t writes = port.writes.size();
    runAgain(bank, clock);
    REQUIRE(port.writes.size() == writes);
}

TEST_CASE("setOutput(0, true) (1t LED) writes OLATA 0x80 and does not rewrite OLATB")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);
    bank.refresh();

    bank.setOutput(0, true);
    runAgain(bank, clock);

    REQUIRE(bank.outputOn(0));
    REQUIRE(reg(port, OLATA) == 0x80);
    REQUIRE(writesTo(port, OLATB) == 1);
}

TEST_CASE("setOutput(7, true) writes OLATB 0x80 and does not rewrite OLATA")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);
    bank.refresh();

    bank.setOutput(7, true);
    runAgain(bank, clock);

    REQUIRE(bank.outputOn(7));
    REQUIRE(reg(port, OLATB) == 0x80);
    REQUIRE(writesTo(port, OLATA) == 1);
}

TEST_CASE("setting an output to the value it already has does not rewrite its latch")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);
    bank.setOutput(0, true);
    bank.setOutput(5, true);
    bank.refresh();
    const size_t writes = port.writes.size();

    bank.setOutput(0, true);
    bank.setOutput(5, true);
    runAgain(bank, clock);

    REQUIRE(port.writes.size() == writes);
}

TEST_CASE("setOutput clears a bit, and a bit outside 0-7 is ignored")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);
    bank.setOutput(4, true);
    bank.refresh();

    bank.setOutput(4, false);
    bank.setOutput(8, true);
    bank.setOutput(-1, true);
    runAgain(bank, clock);

    REQUIRE_FALSE(bank.outputOn(4));
    REQUIRE_FALSE(bank.outputOn(8));
    REQUIRE_FALSE(bank.outputOn(-1));
    REQUIRE(reg(port, OLATB) == 0x00);
    REQUIRE(reg(port, OLATA) == 0x00);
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
    runAgain(bank, clock);
    REQUIRE(bank.ok());
    REQUIRE(reg(port, OLATA) == 0x80);
}

TEST_CASE("a NACK makes ok() false and inputActive false even if the register says low; recovery rewrites config and latches")
{
    FakeI2cPort port;
    FakeClock clock;
    port.registers[{ADDR, GPIOA}] = 0xFE; // input 0 low
    port.registers[{ADDR, GPIOB}] = 0xFE; // input 7 low
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);
    bank.setOutput(0, true);
    bank.setOutput(1, true);
    bank.refresh();
    REQUIRE(bank.ok());
    REQUIRE(bank.inputActive(0));
    REQUIRE(bank.inputActive(7));

    port.failing = true;
    runAgain(bank, clock);
    REQUIRE_FALSE(bank.ok());
    REQUIRE_FALSE(bank.inputActive(0));
    REQUIRE_FALSE(bank.inputActive(7));

    // chip "power-cycled": config registers and latches lost
    port.registers[{ADDR, IODIRA}] = 0xFF;
    port.registers[{ADDR, IODIRB}] = 0xFF;
    port.registers[{ADDR, GPPUA}] = 0x00;
    port.registers[{ADDR, GPPUB}] = 0x00;
    port.registers[{ADDR, OLATA}] = 0x00;
    port.registers[{ADDR, OLATB}] = 0x00;
    port.failing = false;
    runAgain(bank, clock);

    REQUIRE(bank.ok());
    requireConfigured(port);
    REQUIRE(reg(port, OLATA) == 0x80);
    REQUIRE(reg(port, OLATB) == 0x02);
    REQUIRE(bank.inputActive(0));
    REQUIRE(bank.inputActive(7));
}

TEST_CASE("a silent chip reset (IODIRB back to 0xFF, no NACK) is detected as a fault and re-initialized on the next run")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);
    bank.setOutput(0, true);
    bank.setOutput(1, true);
    bank.refresh();
    REQUIRE(bank.ok());

    // brown-out: chip resets to power-on defaults but keeps answering
    port.registers[{ADDR, IODIRA}] = 0xFF;
    port.registers[{ADDR, IODIRB}] = 0xFF;
    port.registers[{ADDR, GPPUA}] = 0x00;
    port.registers[{ADDR, GPPUB}] = 0x00;
    port.registers[{ADDR, OLATA}] = 0x00;
    port.registers[{ADDR, OLATB}] = 0x00;
    runAgain(bank, clock);
    REQUIRE_FALSE(bank.ok());

    runAgain(bank, clock);
    REQUIRE(bank.ok());
    requireConfigured(port);
    REQUIRE(reg(port, OLATA) == 0x80);
    REQUIRE(reg(port, OLATB) == 0x02);
}

TEST_CASE("an IODIRA read-back mismatch (no NACK) is a fault and re-initializes on the next run")
{
    FakeI2cPort port;
    FakeClock clock;
    Mcp23017Bank bank(port, ADDR, clock, INTERVAL);
    bank.refresh();
    REQUIRE(bank.ok());

    port.registers[{ADDR, IODIRA}] = 0xFF;
    runAgain(bank, clock);
    REQUIRE_FALSE(bank.ok());

    runAgain(bank, clock);
    REQUIRE(bank.ok());
    requireConfigured(port);
}

TEST_CASE("channel 0: throw in GPA0, close in GPA1, thrown out GPA7, closed out GPB1 on tile 0 chip A")
{
    requireChannelPins(0, 0x20, FIRST_GROUP);
}

TEST_CASE("channel 1: throw in GPA2, close in GPA3, thrown out GPB2, closed out GPB3")
{
    requireChannelPins(1, 0x20, {{GPIOA, 0x04}, {GPIOA, 0x08}, {OLATB, 0x04}, {OLATB, 0x08}});
}

TEST_CASE("channel 3: throw in GPA6, close in GPB0, thrown out GPB6, closed out GPB7")
{
    requireChannelPins(3, 0x20, FOURTH_GROUP);
}

TEST_CASE("channel 4 uses channel 0's pins on tile 0 chip B")
{
    requireChannelPins(4, 0x21, FIRST_GROUP);
}

TEST_CASE("channel 15 uses channel 3's pins on tile 1 chip B")
{
    requireChannelPins(15, 0x23, FOURTH_GROUP);
}
