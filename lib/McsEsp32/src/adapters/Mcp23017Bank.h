#pragma once

#include <cstdint>

#include "ports/Clock.h"
#include "../domain/Mcp23017PinMap.h"
#include "../ports/BankHealth.h"
#include "../ports/I2cPort.h"

// One MCP23017 (BANK=0) on a tile: 8 active-low inputs with pull-ups and 8
// outputs. The public bit numbers are logical signals 0-7 in SRC8 order;
// Mcp23017PinMap translates them to physical pins (inputs GPA0-6 + GPB0,
// outputs GPA7 + GPB1-7, because GPA7/GPB7 are output-only).
class Mcp23017Bank final : public BankHealth
{
public:
    Mcp23017Bank(I2cPort& port, uint8_t address, Clock& clock, unsigned long refreshIntervalMs);

    void refresh();
    [[nodiscard]] bool ok() const override;
    [[nodiscard]] bool inputActive(int bit) const;
    void setOutput(int bit, bool on);
    [[nodiscard]] bool outputOn(int bit) const;

private:
    bool dueForRun();
    bool runCycle();
    bool ensureInitialized();
    bool writeDirections();
    bool writePullUps();
    bool readInputs();
    bool readInput(Mcp23017Port port);
    bool verifyStillConfigured();
    bool directionStillSet(Mcp23017Port port);
    bool flushDirtyLatches();
    bool flushLatch(Mcp23017Port port);
    bool writeLatch(Mcp23017Port port);
    bool writePortRegister(uint8_t base, Mcp23017Port port, uint8_t value);
    [[nodiscard]] bool isLow(const Mcp23017Pin& pin) const;
    [[nodiscard]] bool isLatched(const Mcp23017Pin& pin) const;
    void markFault();

    I2cPort& port_;
    uint8_t address_;
    Clock& clock_;
    unsigned long refreshIntervalMs_;
    const Mcp23017PinMap pinMap_;
    bool hasRun_ = false;
    unsigned long lastRunMs_ = 0;
    bool ok_ = false;
    bool needsInit_ = true;
    uint8_t inputs_[2] = {0xFF, 0xFF};
    uint8_t latches_[2] = {0x00, 0x00};
    bool dirty_[2] = {false, false};
};
