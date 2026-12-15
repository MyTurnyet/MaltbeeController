#pragma once

#include "Mcp23017Bank.h"
#include "ports/DigitalOutput.h"

class ExpanderDigitalOutput final : public DigitalOutput
{
public:
    ExpanderDigitalOutput(Mcp23017Bank& bank, int bit);

    void set(bool active) override;
    [[nodiscard]] bool isSet() const override;

private:
    Mcp23017Bank& bank_;
    int bit_;
};
