#include "ToggleIntent.h"

ToggleIntent::ToggleIntent(const int address, TurnoutCommandPort& commandPort)
    : address_(address), commandPort_(commandPort)
{
}

void ToggleIntent::onPresses(const PanelPresses& presses, const ConfirmedPosition& confirmed)
{
    if (presses.throwPressed)
    {
        commandPort_.send(address_, confirmed.toggleTarget());
    }
}
