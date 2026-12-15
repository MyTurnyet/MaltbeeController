#pragma once

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "ports/I2cPort.h"

struct RegisterWrite
{
    uint8_t address;
    uint8_t reg;
    uint8_t value;
};

class FakeI2cPort : public I2cPort
{
public:
    bool failing = false;
    std::map<std::pair<uint8_t, uint8_t>, uint8_t> registers;
    std::vector<RegisterWrite> writes;
    int readCount = 0;

    bool writeRegister(uint8_t address, uint8_t reg, uint8_t value) override
    {
        if (failing)
        {
            return false;
        }
        registers[{address, reg}] = value;
        writes.push_back({address, reg, value});
        return true;
    }

    bool readRegister(uint8_t address, uint8_t reg, uint8_t& value) override
    {
        if (failing)
        {
            return false;
        }
        ++readCount;
        auto it = registers.find({address, reg});
        value = (it == registers.end()) ? 0xFF : it->second;
        return true;
    }
};
