#pragma once

#include "ports/TurnoutCommandPort.h"
#include "../ports/TurnoutIntent.h"

// Two-button mode: the throw input sends Thrown, the close input sends Closed.
// Both in one tick send Thrown first, matching McsCore's TurnoutControl.
class TwoButtonIntent final : public TurnoutIntent
{
public:
    TwoButtonIntent(int address, TurnoutCommandPort& commandPort);

    void onPresses(const PanelPresses& presses, const ConfirmedPosition& confirmed) override;

private:
    void sendIf(bool pressed, TurnoutPosition position);

    const int address_;
    TurnoutCommandPort& commandPort_;
};
