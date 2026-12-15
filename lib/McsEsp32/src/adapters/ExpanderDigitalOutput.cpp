#include "ExpanderDigitalOutput.h"

ExpanderDigitalOutput::ExpanderDigitalOutput(Mcp23017Bank& bank, const int bit)
    : bank_(bank), bit_(bit)
{
}

void ExpanderDigitalOutput::set(const bool active)
{
    bank_.setOutput(bit_, active);
}

bool ExpanderDigitalOutput::isSet() const
{
    return bank_.outputOn(bit_);
}
