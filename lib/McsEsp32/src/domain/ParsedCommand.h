#pragma once

#include <string>

#include "ChannelInputMode.h"

enum class CommandKind
{
    Id,
    Wifi,
    Broker,
    TurnoutAddress,
    TurnoutMode,
    Show,
    Save,
    Reboot,
    Invalid
};

struct ParsedCommand
{
    CommandKind kind = CommandKind::Invalid;
    int intArg = 0;
    std::string stringArg1;
    std::string stringArg2;
    int intArg2 = 0;
    ChannelInputMode inputMode = ChannelInputMode::TwoButton;
    std::string errorMessage;
};
