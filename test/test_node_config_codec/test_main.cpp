#include <catch2/catch_test_macros.hpp>

#include "application/NodeConfigCodec.h"
#include "support/FakeKeyValueStore.h"

namespace
{
    NodeConfig4 configuredNode()
    {
        return NodeConfig4::factoryDefault()
            .withNodeId(7)
            .withWifi("layout", "secret")
            .withBroker("10.0.0.2", 1884)
            .withChannelAddress(1, 101)
            .withChannelAddress(3, 103)
            .withChannelInputMode(3, ChannelInputMode::TwoButton);
    }
}

TEST_CASE("an empty store loads the factory default with broker port 1883 and every channel as Toggle")
{
    FakeKeyValueStore store;
    const NodeConfig4 config = NodeConfigCodec<4>().load(store);

    REQUIRE(config.nodeId == 0);
    REQUIRE(config.wifiSsid.empty());
    REQUIRE(config.brokerHost.empty());
    REQUIRE(config.brokerPort == 1883);
    REQUIRE(config.channelTurnoutAddresses[0] == 0);
    for (const ChannelInputMode mode : config.channelInputModes)
    {
        REQUIRE(mode == ChannelInputMode::Toggle);
    }
}

TEST_CASE("save then load round-trips every field, including input modes")
{
    FakeKeyValueStore store;
    const NodeConfigCodec<4> codec;
    const NodeConfig4 original = configuredNode();

    REQUIRE(codec.save(store, original));
    const NodeConfig4 loaded = codec.load(store);

    REQUIRE(loaded.nodeId == 7);
    REQUIRE(loaded.wifiSsid == "layout");
    REQUIRE(loaded.wifiPassword == "secret");
    REQUIRE(loaded.brokerHost == "10.0.0.2");
    REQUIRE(loaded.brokerPort == 1884);
    REQUIRE(loaded.channelTurnoutAddresses == original.channelTurnoutAddresses);
    REQUIRE(loaded.channelInputModes == original.channelInputModes);
}

TEST_CASE("save keeps the existing key names and stores each mode under md<index>")
{
    FakeKeyValueStore store;
    REQUIRE(NodeConfigCodec<4>().save(store, configuredNode()));

    REQUIRE(store.ints["nodeId"] == 7);
    REQUIRE(store.strings["wifiSsid"] == "layout");
    REQUIRE(store.strings["wifiPw"] == "secret");
    REQUIRE(store.strings["brokerHost"] == "10.0.0.2");
    REQUIRE(store.ints["brokerPort"] == 1884);
    REQUIRE(store.ints["ch0"] == 101);
    REQUIRE(store.ints["ch2"] == 103);
    REQUIRE(store.ints["md0"] == 1);
    REQUIRE(store.ints["md2"] == 0);
}

TEST_CASE("a config stored before input modes existed loads every channel as TwoButton and keeps its addresses")
{
    FakeKeyValueStore store;
    store.ints = {{"nodeId", 7}, {"brokerPort", 1883}, {"ch0", 101}, {"ch1", 102}, {"ch2", 103}, {"ch3", 104}};
    store.strings = {{"wifiSsid", "layout"}, {"wifiPw", "secret"}, {"brokerHost", "10.0.0.2"}};

    const NodeConfig4 config = NodeConfigCodec<4>().load(store);

    REQUIRE(config.validate().empty());
    REQUIRE(config.channelTurnoutAddresses[3] == 104);
    for (const ChannelInputMode mode : config.channelInputModes)
    {
        REQUIRE(mode == ChannelInputMode::TwoButton);
    }
}

TEST_CASE("an unknown stored mode value loads as TwoButton")
{
    FakeKeyValueStore store;
    store.ints = {{"md1", 9}};

    REQUIRE(NodeConfigCodec<4>().load(store).channelInputModes[1] == ChannelInputMode::TwoButton);
}

TEST_CASE("save reports failure when an int write fails")
{
    FakeKeyValueStore store;
    store.failIntWrites = true;

    REQUIRE_FALSE(NodeConfigCodec<4>().save(store, configuredNode()));
}
