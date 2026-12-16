#pragma once

#include <string>

#include "../ports/BankHealth.h"
#include "../ports/UartPort.h"

// Watches one tile bank and writes one serial line each time its health
// changes. A bank starts "assumed healthy", so a tile that is missing at boot
// reports its fault on the first update. Bank index = tile * 2 + chip
// (chip A even, chip B odd), matching tileBankIndex().
class BankHealthMonitor
{
public:
    BankHealthMonitor(const BankHealth& bank, int bankIndex, UartPort& log);

    void update();

private:
    [[nodiscard]] std::string location() const;

    const BankHealth& bank_;
    const int bankIndex_;
    UartPort& log_;
    bool wasOk_ = true;
};
