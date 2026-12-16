#pragma once

#include "../domain/ConfirmedPosition.h"

// This tick's debounced press edges on a channel's two panel inputs.
struct PanelPresses
{
    bool throwPressed;
    bool closePressed;
};

// Turns a channel's panel presses into turnout commands. One implementation per
// input mode (decision D3), chosen per channel at composition time.
class TurnoutIntent
{
public:
    virtual ~TurnoutIntent() = default;

    virtual void onPresses(const PanelPresses& presses, const ConfirmedPosition& confirmed) = 0;
};
