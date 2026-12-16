#pragma once

#include <cstdint>

// One of the MCP23017's two 8-bit GPIO ports.
enum class Mcp23017Port
{
    A,
    B
};

// One physical MCP23017 pin: a port and a bit within it.
class Mcp23017Pin
{
public:
    constexpr Mcp23017Pin(const Mcp23017Port port, const int bit) : port_(port), bit_(bit) {}

    [[nodiscard]] constexpr Mcp23017Port port() const { return port_; }
    [[nodiscard]] constexpr int bitNumber() const { return bit_; }
    [[nodiscard]] constexpr uint8_t mask() const { return static_cast<uint8_t>(1U << bit_); }
    [[nodiscard]] constexpr bool isOn(const Mcp23017Port port) const { return port_ == port; }

private:
    Mcp23017Port port_;
    int bit_;
};

// Logical-to-physical pin roles for one tile chip. Logical signals 0-7 are in
// SRC8 order (1t, 1c, 2t, 2c, 3t, 3c, 4t, 4c). GPA7 and GPB7 are output-only
// (datasheet DS20001952 rev D and later), so input 7 moves to GPB0 and output 0
// moves to GPA7; every other signal keeps GPA<n> in / GPB<n> out.
// See docs/pcb/turnout-tile-pcb-design.md section 3.2.
class Mcp23017PinMap
{
public:
    [[nodiscard]] constexpr bool hasSignal(const int signal) const { return signal >= 0 && signal < 8; }

    [[nodiscard]] constexpr Mcp23017Pin inputPin(const int signal) const
    {
        return signal == 7 ? Mcp23017Pin(Mcp23017Port::B, 0) : Mcp23017Pin(Mcp23017Port::A, signal);
    }

    [[nodiscard]] constexpr Mcp23017Pin outputPin(const int signal) const
    {
        return signal == 0 ? Mcp23017Pin(Mcp23017Port::A, 7) : Mcp23017Pin(Mcp23017Port::B, signal);
    }

    // IODIR value for a port: 1 = input.
    [[nodiscard]] constexpr uint8_t directionMask(const Mcp23017Port port) const
    {
        uint8_t mask = 0;
        for (int signal = 0; signal < 8; ++signal)
        {
            mask |= inputMaskOn(port, signal);
        }
        return mask;
    }

    // GPPU value for a port: every input gets its pull-up.
    [[nodiscard]] constexpr uint8_t pullUpMask(const Mcp23017Port port) const { return directionMask(port); }

private:
    [[nodiscard]] constexpr uint8_t inputMaskOn(const Mcp23017Port port, const int signal) const
    {
        return inputPin(signal).isOn(port) ? inputPin(signal).mask() : 0;
    }
};
