#pragma once

#include <string>

// How a tile channel's two panel inputs are used (decision D3). The values are
// stored in NVS, so never renumber them.
enum class ChannelInputMode
{
    TwoButton = 0,
    Toggle = 1
};

// The word used for a mode in serial commands, `show` and the setup form.
inline const char* inputModeName(const ChannelInputMode mode)
{
    return mode == ChannelInputMode::Toggle ? "toggle" : "two-button";
}

// Sets mode and returns true for an exact name; otherwise leaves it unchanged.
inline bool parseInputMode(const std::string& text, ChannelInputMode& mode)
{
    for (const ChannelInputMode candidate : {ChannelInputMode::TwoButton, ChannelInputMode::Toggle})
    {
        if (text == inputModeName(candidate))
        {
            mode = candidate;
            return true;
        }
    }
    return false;
}

// A stored value that is missing (read as 0) or unknown loads as TwoButton.
inline ChannelInputMode inputModeFromStored(const int stored)
{
    return stored == static_cast<int>(ChannelInputMode::Toggle) ? ChannelInputMode::Toggle
                                                                 : ChannelInputMode::TwoButton;
}
