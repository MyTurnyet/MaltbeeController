#ifdef ARDUINO

#include "TwoWireI2cPort.h"

#include <Wire.h>

TwoWireI2cPort::TwoWireI2cPort(const int sdaPin, const int sclPin, const unsigned long clockHz)
    : sdaPin_(sdaPin), sclPin_(sclPin), clockHz_(clockHz)
{
}

void TwoWireI2cPort::begin()
{
    Wire.begin(sdaPin_, sclPin_);
    Wire.setClock(clockHz_);
}

bool TwoWireI2cPort::writeRegister(const uint8_t address, const uint8_t reg, const uint8_t value)
{
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

bool TwoWireI2cPort::readRegister(const uint8_t address, const uint8_t reg, uint8_t& value)
{
    Wire.beginTransmission(address);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0)
    {
        return false;
    }
    if (Wire.requestFrom(address, static_cast<uint8_t>(1)) != 1)
    {
        return false;
    }
    value = static_cast<uint8_t>(Wire.read());
    return true;
}

#endif
