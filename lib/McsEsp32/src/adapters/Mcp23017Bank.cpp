#include "Mcp23017Bank.h"

namespace
{
constexpr uint8_t IODIRA = 0x00;
constexpr uint8_t IODIRB = 0x01;
constexpr uint8_t GPPUA = 0x0C;
constexpr uint8_t GPIOA = 0x12;
constexpr uint8_t OLATB = 0x15;
}

Mcp23017Bank::Mcp23017Bank(I2cPort& port, const uint8_t address, Clock& clock,
                           const unsigned long refreshIntervalMs)
    : port_(port), address_(address), clock_(clock), refreshIntervalMs_(refreshIntervalMs)
{
}

void Mcp23017Bank::refresh()
{
    const unsigned long now = clock_.nowMilliseconds();
    if (hasRun_ && now - lastRunMs_ < refreshIntervalMs_)
    {
        return;
    }
    hasRun_ = true;
    lastRunMs_ = now;

    if (needsInit_ && !initialize())
    {
        markFault();
        return;
    }

    uint8_t value = 0xFF;
    if (!port_.readRegister(address_, GPIOA, value))
    {
        markFault();
        return;
    }
    gpioa_ = value;

    // Brown-out detection: a chip that reset silently still ACKs but reverts
    // IODIRB to 0xFF (all outputs high-Z). Treat that as a fault so the next
    // run re-initializes it and rewrites the output latch.
    uint8_t iodirb = 0xFF;
    if (!port_.readRegister(address_, IODIRB, iodirb) || iodirb != 0x00)
    {
        markFault();
        return;
    }

    if (dirty_)
    {
        if (!port_.writeRegister(address_, OLATB, latch_))
        {
            markFault();
            return;
        }
        dirty_ = false;
    }
    ok_ = true;
}

bool Mcp23017Bank::initialize()
{
    if (!port_.writeRegister(address_, IODIRA, 0xFF) || !port_.writeRegister(address_, IODIRB, 0x00) ||
        !port_.writeRegister(address_, GPPUA, 0xFF) || !port_.writeRegister(address_, OLATB, latch_))
    {
        return false;
    }
    needsInit_ = false;
    dirty_ = false;
    return true;
}

void Mcp23017Bank::markFault()
{
    ok_ = false;
    needsInit_ = true;
    gpioa_ = 0xFF;
}

bool Mcp23017Bank::ok() const
{
    return ok_;
}

bool Mcp23017Bank::inputActive(const int bit) const
{
    return ok_ && bit >= 0 && bit < 8 && ((gpioa_ >> bit) & 0x01) == 0;
}

void Mcp23017Bank::setOutput(const int bit, const bool on)
{
    if (bit < 0 || bit >= 8)
    {
        return;
    }
    const uint8_t mask = static_cast<uint8_t>(1U << bit);
    const uint8_t next = on ? (latch_ | mask) : (latch_ & static_cast<uint8_t>(~mask));
    if (next != latch_)
    {
        latch_ = next;
        dirty_ = true;
    }
}

bool Mcp23017Bank::outputOn(const int bit) const
{
    return bit >= 0 && bit < 8 && ((latch_ >> bit) & 0x01) != 0;
}
