#include <catch2/catch_test_macros.hpp>

#include "adapters/Mcp23017Bank.h"
#include "application/BankHealthMonitor.h"
#include "support/FakeBankHealth.h"
#include "support/FakeI2cPort.h"
#include "support/FakeUartPort.h"
#include "testing/FakeClock.h"

TEST_CASE("a bank that is healthy on its first check logs nothing")
{
    FakeBankHealth bank;
    FakeUartPort uart;
    BankHealthMonitor monitor(bank, 0, uart);

    monitor.update();

    REQUIRE(uart.written.empty());
}

TEST_CASE("a bank that is down on its first check logs a fault, because banks start assumed healthy")
{
    FakeBankHealth bank;
    bank.healthy = false;
    FakeUartPort uart;
    BankHealthMonitor monitor(bank, 0, uart);

    monitor.update();

    REQUIRE(uart.written == "I2C fault on tile 0 chip A\n");
}

TEST_CASE("a fault is logged once, not on every check while it lasts")
{
    FakeBankHealth bank;
    bank.healthy = false;
    FakeUartPort uart;
    BankHealthMonitor monitor(bank, 0, uart);

    monitor.update();
    monitor.update();
    monitor.update();

    REQUIRE(uart.written == "I2C fault on tile 0 chip A\n");
}

TEST_CASE("recovery is logged once")
{
    FakeBankHealth bank;
    bank.healthy = false;
    FakeUartPort uart;
    BankHealthMonitor monitor(bank, 0, uart);
    monitor.update();
    uart.written.clear();

    bank.healthy = true;
    monitor.update();
    monitor.update();

    REQUIRE(uart.written == "I2C recovered on tile 0 chip A\n");
}

TEST_CASE("a fault after a recovery is logged again")
{
    FakeBankHealth bank;
    FakeUartPort uart;
    BankHealthMonitor monitor(bank, 0, uart);
    bank.healthy = false;
    monitor.update();
    bank.healthy = true;
    monitor.update();
    uart.written.clear();

    bank.healthy = false;
    monitor.update();

    REQUIRE(uart.written == "I2C fault on tile 0 chip A\n");
}

TEST_CASE("the bank index names its tile and chip: even = chip A, odd = chip B")
{
    FakeBankHealth bank;
    bank.healthy = false;
    FakeUartPort uart;
    BankHealthMonitor chipB(bank, 3, uart);
    BankHealthMonitor chipA(bank, 6, uart);

    chipB.update();
    chipA.update();

    REQUIRE(uart.written == "I2C fault on tile 1 chip B\nI2C fault on tile 3 chip A\n");
}

TEST_CASE("each monitor tracks its own bank")
{
    FakeBankHealth healthyBank;
    FakeBankHealth downBank;
    downBank.healthy = false;
    FakeUartPort uart;
    BankHealthMonitor healthyMonitor(healthyBank, 0, uart);
    BankHealthMonitor downMonitor(downBank, 1, uart);

    healthyMonitor.update();
    downMonitor.update();

    REQUIRE(uart.written == "I2C fault on tile 0 chip B\n");
}

TEST_CASE("an MCP23017 bank that stops answering is reported through the BankHealth port")
{
    FakeI2cPort i2c;
    FakeClock clock;
    Mcp23017Bank bank(i2c, 0x21, clock, 5);
    FakeUartPort uart;
    BankHealthMonitor monitor(bank, 1, uart);
    i2c.failing = true;

    bank.refresh();
    monitor.update();

    REQUIRE(uart.written == "I2C fault on tile 0 chip B\n");
}
