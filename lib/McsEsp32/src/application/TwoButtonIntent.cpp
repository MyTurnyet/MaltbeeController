#include "TwoButtonIntent.h"

TwoButtonIntent::TwoButtonIntent(const int address, TurnoutCommandPort& commandPort)
    : address_(address), commandPort_(commandPort)
{
}

void TwoButtonIntent::onPresses(const PanelPresses& presses, const ConfirmedPosition&)
{
    sendIf(presses.throwPressed, TurnoutPosition::Thrown);
    sendIf(presses.closePressed, TurnoutPosition::Closed);
}

void TwoButtonIntent::sendIf(const bool pressed, const TurnoutPosition position)
{
    if (pressed)
    {
        commandPort_.send(address_, position);
    }
}
