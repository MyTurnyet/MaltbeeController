#pragma once

#include <cstdint>

#include "ports/Clock.h"
#include "../ports/I2cPort.h"

// One MCP23017 (BANK=0): GPA = 8 active-low inputs with pull-ups, GPB = 8 outputs.
class Mcp23017Bank
{
public:
    Mcp23017Bank(I2cPort& port, uint8_t address, Clock& clock, unsigned long refreshIntervalMs);

    void refresh();
    [[nodiscard]] bool ok() const;
    [[nodiscard]] bool inputActive(int bit) const;
    void setOutput(int bit, bool on);
    [[nodiscard]] bool outputOn(int bit) const;

private:
    bool initialize();
    void markFault();

    I2cPort& port_;
    uint8_t address_;
    Clock& clock_;
    unsigned long refreshIntervalMs_;
    bool hasRun_ = false;
    unsigned long lastRunMs_ = 0;
    bool ok_ = false;
    bool needsInit_ = true;
    uint8_t gpioa_ = 0xFF;
    uint8_t latch_ = 0x00;
    bool dirty_ = false;
};
