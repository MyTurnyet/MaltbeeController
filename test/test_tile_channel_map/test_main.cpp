#include <catch2/catch_test_macros.hpp>

#include "domain/TileChannelMap.h"

namespace
{
    void requireSlot(int channel, int tile, int chip, int throwBit, int closeBit)
    {
        const TileChannelSlot slot = tileChannelSlot(channel);
        REQUIRE(slot.tile == tile);
        REQUIRE(slot.chip == chip);
        REQUIRE(slot.throwBit == throwBit);
        REQUIRE(slot.closeBit == closeBit);
    }
}

TEST_CASE("channel 0 maps to tile 0 chip A bits 0 and 1")
{
    requireSlot(0, 0, 0, 0, 1);
}

TEST_CASE("channel 3 maps to tile 0 chip A bits 6 and 7")
{
    requireSlot(3, 0, 0, 6, 7);
}

TEST_CASE("channel 4 maps to tile 0 chip B bits 0 and 1")
{
    requireSlot(4, 0, 1, 0, 1);
}

TEST_CASE("channel 7 maps to tile 0 chip B bits 6 and 7")
{
    requireSlot(7, 0, 1, 6, 7);
}

TEST_CASE("channel 8 maps to tile 1 chip A bits 0 and 1")
{
    requireSlot(8, 1, 0, 0, 1);
}

TEST_CASE("channel 15 maps to tile 1 chip B bits 6 and 7")
{
    requireSlot(15, 1, 1, 6, 7);
}

TEST_CASE("chip addresses follow 0x20 + 2*tile + chip")
{
    REQUIRE(tileChipAddress(0, 0) == 0x20);
    REQUIRE(tileChipAddress(0, 1) == 0x21);
    REQUIRE(tileChipAddress(3, 1) == 0x27);
}

TEST_CASE("bank index of channel 15 is 3")
{
    REQUIRE(tileBankIndex(tileChannelSlot(15)) == 3);
}
