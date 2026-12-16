#pragma once

// Whether one I/O bank (an MCP23017 on a tile) is answering and configured.
class BankHealth
{
public:
    virtual ~BankHealth() = default;

    [[nodiscard]] virtual bool ok() const = 0;
};
