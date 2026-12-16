#include "ChannelIntents.h"

ChannelIntents::ChannelIntents(const int address, TurnoutCommandPort& commandPort)
    : twoButton_(address, commandPort), toggle_(address, commandPort)
{
}

TurnoutIntent& ChannelIntents::forMode(const ChannelInputMode mode)
{
    if (mode == ChannelInputMode::Toggle)
    {
        return toggle_;
    }
    return twoButton_;
}
