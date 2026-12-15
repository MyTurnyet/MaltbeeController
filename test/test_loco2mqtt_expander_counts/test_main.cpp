#include <catch2/catch_test_macros.hpp>

#include <array>

#include "adapters/Loco2MqttFeedbackSource.h"
#include "adapters/Loco2MqttTurnoutCommandAdapter.h"
#include "testing/FakeMqttTransport.h"

namespace
{
    template <int N>
    std::array<int, N> addressesWithChannel(int channel, int address)
    {
        std::array<int, N> addresses{};
        addresses[channel - 1] = address;
        return addresses;
    }

    // A command on the highest channel publishes to that turnout's /set topic.
    template <int N>
    void requireHighestChannelPublishes()
    {
        FakeMqttTransport transport;
        const auto addresses = addressesWithChannel<N>(N, 42);
        BasicLoco2MqttTurnoutCommandAdapter<N> adapter(transport, addresses);

        adapter.send(N, TurnoutPosition::Thrown);

        REQUIRE(transport.published.size() == 1);
        REQUIRE(transport.published[0].topic == "loconet/turnout/42/set");
        REQUIRE(transport.published[0].payload == "THROWN");
    }

    // The highest channel's state message reaches the poll as TurnoutFeedback.
    template <int N>
    void requireHighestChannelFeedback()
    {
        FakeMqttTransport transport;
        const auto addresses = addressesWithChannel<N>(N, 77);
        BasicLoco2MqttFeedbackSource<N> source(transport, addresses);

        transport.deliver("loconet/turnout/77/state", "CLOSED");

        TurnoutFeedback feedback{};
        REQUIRE(source.poll(feedback));
        REQUIRE(feedback.address == N);
        REQUIRE(feedback.position == TurnoutPosition::Closed);
    }
}

TEST_CASE("channel 16 publishes to loconet/turnout/<address>/set (N=16)")
{
    FakeMqttTransport transport;
    const auto addresses = addressesWithChannel<16>(16, 42);
    BasicLoco2MqttTurnoutCommandAdapter<16> adapter(transport, addresses);

    adapter.send(16, TurnoutPosition::Thrown);

    REQUIRE(transport.published.size() == 1);
    REQUIRE(transport.published[0].topic == "loconet/turnout/42/set");
    REQUIRE(transport.published[0].payload == "THROWN");
}

TEST_CASE("channel 17 is rejected (N=16)")
{
    FakeMqttTransport transport;
    const auto addresses = addressesWithChannel<16>(16, 42);
    BasicLoco2MqttTurnoutCommandAdapter<16> adapter(transport, addresses);

    adapter.send(17, TurnoutPosition::Closed);

    REQUIRE(transport.published.empty());
}

TEST_CASE("channel 9 is rejected (N=8, command adapter)")
{
    FakeMqttTransport transport;
    const auto addresses = addressesWithChannel<8>(8, 42);
    BasicLoco2MqttTurnoutCommandAdapter<8> adapter(transport, addresses);

    adapter.send(9, TurnoutPosition::Closed);

    REQUIRE(transport.published.empty());
}

TEST_CASE("construction subscribes only the 8 channels' state topics (N=8, feedback source)")
{
    FakeMqttTransport transport;
    const auto addresses = addressesWithChannel<8>(8, 42);

    BasicLoco2MqttFeedbackSource<8> source(transport, addresses);

    REQUIRE(transport.subscribedTopics.size() == 1);
    REQUIRE(transport.subscribedTopics[0] == "loconet/turnout/42/state");
}

TEST_CASE("a state message on a configured address becomes a pollable TurnoutFeedback (N=8, feedback source)")
{
    FakeMqttTransport transport;
    const auto addresses = addressesWithChannel<8>(5, 9);
    BasicLoco2MqttFeedbackSource<8> source(transport, addresses);

    transport.deliver("loconet/turnout/9/state", "THROWN");

    TurnoutFeedback feedback{};
    REQUIRE(source.poll(feedback));
    REQUIRE(feedback.address == 5);
    REQUIRE(feedback.position == TurnoutPosition::Thrown);
}

TEST_CASE("channel 16's state message becomes a pollable TurnoutFeedback (N=16, feedback source)")
{
    requireHighestChannelFeedback<16>();
}

TEST_CASE("channel 24 publishes to loconet/turnout/<address>/set (N=24, 3 tiles)")
{
    requireHighestChannelPublishes<24>();
}

TEST_CASE("channel 24's state message becomes a pollable TurnoutFeedback (N=24, 3 tiles)")
{
    requireHighestChannelFeedback<24>();
}

TEST_CASE("channel 32 publishes to loconet/turnout/<address>/set (N=32, 4 tiles)")
{
    requireHighestChannelPublishes<32>();
}

TEST_CASE("channel 32's state message becomes a pollable TurnoutFeedback (N=32, 4 tiles)")
{
    requireHighestChannelFeedback<32>();
}
