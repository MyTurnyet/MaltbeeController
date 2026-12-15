#pragma once

#include <cstdint>

class I2cPort
{
public:
    virtual ~I2cPort() = default;

    // Both return false on NACK/failure.
    virtual bool writeRegister(uint8_t address, uint8_t reg, uint8_t value) = 0;
    virtual bool readRegister(uint8_t address, uint8_t reg, uint8_t& value) = 0;
};
