#pragma once

#include "../domain/ChannelInputMode.h"
#include "ToggleIntent.h"
#include "TwoButtonIntent.h"

// Owns one intent of each mode for a channel and hands out the one its stored
// mode selects, so the composition root needs no conditional.
class ChannelIntents
{
public:
    ChannelIntents(int address, TurnoutCommandPort& commandPort);

    ChannelIntents(const ChannelIntents&) = delete;
    ChannelIntents& operator=(const ChannelIntents&) = delete;

    TurnoutIntent& forMode(ChannelInputMode mode);

private:
    TwoButtonIntent twoButton_;
    ToggleIntent toggle_;
};
