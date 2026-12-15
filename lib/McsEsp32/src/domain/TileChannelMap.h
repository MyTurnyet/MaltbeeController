#pragma once

#include <cstdint>

// Maps a 0-based channel index onto an expander tile's chips, in SRC8 order.
// chip 0 = A, 1 = B; the same bit numbers apply to the GPA input and GPB
// output of that group.
struct TileChannelSlot
{
    int tile;
    int chip;
    int throwBit;
    int closeBit;
};

constexpr TileChannelSlot tileChannelSlot(int channelIndex)
{
    const int group = channelIndex % 8;
    const int throwBit = 2 * (group % 4);
    return TileChannelSlot{channelIndex / 8, group / 4, throwBit, throwBit + 1};
}

constexpr uint8_t tileChipAddress(int tile, int chip)
{
    return static_cast<uint8_t>(0x20 + 2 * tile + chip);
}

constexpr int tileBankIndex(const TileChannelSlot &slot)
{
    return slot.tile * 2 + slot.chip;
}
