#pragma once

#include <string>

#include "../ports/UartPort.h"
#include "domain/NodeIdentityGuard.h"

// Writes one serial line the first time the guard latches a nodeId
// collision. The guard's latch never clears, so neither does this.
// boardNoun names the board family in the message ("panel" or "node").
class CollisionReporter
{
public:
    CollisionReporter(const NodeIdentityGuard& guard, std::string ownMac, std::string boardNoun, UartPort& log);

    void update();

private:
    [[nodiscard]] std::string message() const;

    const NodeIdentityGuard& guard_;
    const std::string ownMac_;
    const std::string boardNoun_;
    UartPort& log_;
    bool logged_ = false;
};
