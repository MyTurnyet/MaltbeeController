#pragma once

// How a tile channel's two panel inputs are used (decision D3). The values are
// stored in NVS, so never renumber them.
enum class ChannelInputMode
{
    TwoButton = 0,
    Toggle = 1
};
