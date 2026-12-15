#pragma once

#include "Mcp23017Bank.h"
#include "ports/DigitalInput.h"

class ExpanderDigitalInput final : public DigitalInput
{
public:
    ExpanderDigitalInput(Mcp23017Bank& bank, int bit);

    [[nodiscard]] bool isActive() const override;

private:
    Mcp23017Bank& bank_;
    int bit_;
};
