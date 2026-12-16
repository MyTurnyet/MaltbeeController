#include "BankHealthMonitor.h"

BankHealthMonitor::BankHealthMonitor(const BankHealth& bank, const int bankIndex, UartPort& log)
    : bank_(bank), bankIndex_(bankIndex), log_(log)
{
}

void BankHealthMonitor::update()
{
    const bool ok = bank_.ok();
    if (ok == wasOk_)
    {
        return;
    }
    log_.write(std::string(ok ? "I2C recovered on " : "I2C fault on ") + location() + "\n");
    wasOk_ = ok;
}

std::string BankHealthMonitor::location() const
{
    return "tile " + std::to_string(bankIndex_ / 2) + " chip " + (bankIndex_ % 2 == 0 ? "A" : "B");
}
