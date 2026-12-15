#include "ExpanderDigitalInput.h"

ExpanderDigitalInput::ExpanderDigitalInput(Mcp23017Bank& bank, const int bit)
    : bank_(bank), bit_(bit)
{
}

bool ExpanderDigitalInput::isActive() const
{
    return bank_.inputActive(bit_);
}
