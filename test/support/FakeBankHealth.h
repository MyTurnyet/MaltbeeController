#pragma once

#include "ports/BankHealth.h"

class FakeBankHealth final : public BankHealth
{
public:
    bool healthy = true;

    [[nodiscard]] bool ok() const override
    {
        return healthy;
    }
};
