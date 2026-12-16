#pragma once

#include "ports/TurnoutCommandPort.h"
#include "../ports/TurnoutIntent.h"

// Toggle mode (decision D4): the throw input is the single button and sends the
// opposite of the confirmed position, or Closed when it is unknown. The
// command is always an absolute position, never "toggle". The close input is
// ignored.
class ToggleIntent final : public TurnoutIntent
{
public:
    ToggleIntent(int address, TurnoutCommandPort& commandPort);

    void onPresses(const PanelPresses& presses, const ConfirmedPosition& confirmed) override;

private:
    const int address_;
    TurnoutCommandPort& commandPort_;
};
