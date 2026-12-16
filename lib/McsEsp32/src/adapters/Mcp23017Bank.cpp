#include "Mcp23017Bank.h"

namespace
{
// BANK=0 register addresses: each A register is followed by its B twin.
constexpr uint8_t IODIR_BASE = 0x00;
constexpr uint8_t GPPU_BASE = 0x0C;
constexpr uint8_t GPIO_BASE = 0x12;
constexpr uint8_t OLAT_BASE = 0x14;

constexpr int indexOf(const Mcp23017Port port)
{
    return port == Mcp23017Port::A ? 0 : 1;
}

constexpr uint8_t registerFor(const uint8_t base, const Mcp23017Port port)
{
    return static_cast<uint8_t>(base + indexOf(port));
}
}

Mcp23017Bank::Mcp23017Bank(I2cPort& port, const uint8_t address, Clock& clock,
                           const unsigned long refreshIntervalMs)
    : port_(port), address_(address), clock_(clock), refreshIntervalMs_(refreshIntervalMs), pinMap_()
{
}

void Mcp23017Bank::refresh()
{
    if (!dueForRun())
    {
        return;
    }
    ok_ = runCycle();
    if (!ok_)
    {
        markFault();
    }
}

bool Mcp23017Bank::dueForRun()
{
    const unsigned long now = clock_.nowMilliseconds();
    if (hasRun_ && now - lastRunMs_ < refreshIntervalMs_)
    {
        return false;
    }
    hasRun_ = true;
    lastRunMs_ = now;
    return true;
}

bool Mcp23017Bank::runCycle()
{
    return ensureInitialized() && readInputs() && verifyStillConfigured() && flushDirtyLatches();
}

bool Mcp23017Bank::ensureInitialized()
{
    if (needsInit_)
    {
        needsInit_ = !(writeDirections() && writePullUps() && writeLatch(Mcp23017Port::A) &&
                       writeLatch(Mcp23017Port::B));
    }
    return !needsInit_;
}

bool Mcp23017Bank::writeDirections()
{
    return writePortRegister(IODIR_BASE, Mcp23017Port::A, pinMap_.directionMask(Mcp23017Port::A)) &&
           writePortRegister(IODIR_BASE, Mcp23017Port::B, pinMap_.directionMask(Mcp23017Port::B));
}

bool Mcp23017Bank::writePullUps()
{
    return writePortRegister(GPPU_BASE, Mcp23017Port::A, pinMap_.pullUpMask(Mcp23017Port::A)) &&
           writePortRegister(GPPU_BASE, Mcp23017Port::B, pinMap_.pullUpMask(Mcp23017Port::B));
}

bool Mcp23017Bank::readInputs()
{
    return readInput(Mcp23017Port::A) && readInput(Mcp23017Port::B);
}

bool Mcp23017Bank::readInput(const Mcp23017Port port)
{
    uint8_t value = 0xFF;
    const bool read = port_.readRegister(address_, registerFor(GPIO_BASE, port), value);
    inputs_[indexOf(port)] = value;
    return read;
}

// Brown-out detection: a chip that reset silently still ACKs but reverts
// both IODIR registers to 0xFF (every pin an input, outputs high-Z). Treat a
// mismatch on either as a fault so the next run re-initializes the chip and
// rewrites both output latches.
bool Mcp23017Bank::verifyStillConfigured()
{
    return directionStillSet(Mcp23017Port::A) && directionStillSet(Mcp23017Port::B);
}

bool Mcp23017Bank::directionStillSet(const Mcp23017Port port)
{
    uint8_t direction = 0xFF;
    return port_.readRegister(address_, registerFor(IODIR_BASE, port), direction) &&
           direction == pinMap_.directionMask(port);
}

bool Mcp23017Bank::flushDirtyLatches()
{
    return flushLatch(Mcp23017Port::A) && flushLatch(Mcp23017Port::B);
}

bool Mcp23017Bank::flushLatch(const Mcp23017Port port)
{
    return !dirty_[indexOf(port)] || writeLatch(port);
}

bool Mcp23017Bank::writeLatch(const Mcp23017Port port)
{
    const int index = indexOf(port);
    dirty_[index] = !writePortRegister(OLAT_BASE, port, latches_[index]);
    return !dirty_[index];
}

bool Mcp23017Bank::writePortRegister(const uint8_t base, const Mcp23017Port port, const uint8_t value)
{
    return port_.writeRegister(address_, registerFor(base, port), value);
}

void Mcp23017Bank::markFault()
{
    ok_ = false;
    needsInit_ = true;
    inputs_[0] = 0xFF;
    inputs_[1] = 0xFF;
}

bool Mcp23017Bank::ok() const
{
    return ok_;
}

bool Mcp23017Bank::inputActive(const int bit) const
{
    return ok_ && pinMap_.hasSignal(bit) && isLow(pinMap_.inputPin(bit));
}

void Mcp23017Bank::setOutput(const int bit, const bool on)
{
    if (!pinMap_.hasSignal(bit) || isLatched(pinMap_.outputPin(bit)) == on)
    {
        return;
    }
    const Mcp23017Pin pin = pinMap_.outputPin(bit);
    latches_[indexOf(pin.port())] ^= pin.mask();
    dirty_[indexOf(pin.port())] = true;
}

bool Mcp23017Bank::outputOn(const int bit) const
{
    return pinMap_.hasSignal(bit) && isLatched(pinMap_.outputPin(bit));
}

bool Mcp23017Bank::isLow(const Mcp23017Pin& pin) const
{
    return (inputs_[indexOf(pin.port())] & pin.mask()) == 0;
}

bool Mcp23017Bank::isLatched(const Mcp23017Pin& pin) const
{
    return (latches_[indexOf(pin.port())] & pin.mask()) != 0;
}
