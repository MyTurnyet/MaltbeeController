#pragma once

#include <cstdint>

#include "../ports/I2cPort.h"

// I2cPort over the Arduino Wire library. Hardware shim: no native test,
// same precedent as ArduinoDigitalInput.
class TwoWireI2cPort final : public I2cPort
{
public:
    TwoWireI2cPort(int sdaPin, int sclPin, unsigned long clockHz);

    void begin();

    bool writeRegister(uint8_t address, uint8_t reg, uint8_t value) override;
    bool readRegister(uint8_t address, uint8_t reg, uint8_t& value) override;

private:
    int sdaPin_;
    int sclPin_;
    unsigned long clockHz_;
};
