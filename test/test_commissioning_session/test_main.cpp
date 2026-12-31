#include <catch2/catch_test_macros.hpp>

#include "application/CommissioningSession.h"
#include "support/FakeConfigStore.h"

TEST_CASE("id command updates the draft and confirms")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    ParsedCommand command;
    command.kind = CommandKind::Id;
    command.intArg = 5;

    const std::string response = session.apply(command);

    REQUIRE(response == "OK\n");
}

TEST_CASE("wifi command updates the draft and confirms")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    ParsedCommand command;
    command.kind = CommandKind::Wifi;
    command.stringArg1 = "MyLayoutWifi";
    command.stringArg2 = "hunter2";

    const std::string response = session.apply(command);

    REQUIRE(response == "OK\n");
}

TEST_CASE("show reports an unconfigured factory-default draft")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    ParsedCommand command;
    command.kind = CommandKind::Show;

    const std::string response = session.apply(command);

    REQUIRE(response.find("id: 0") != std::string::npos);
    REQUIRE(response.find("(unconfigured)") != std::string::npos);
}

TEST_CASE("show reports a configured turnout address")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    ParsedCommand addressCommand;
    addressCommand.kind = CommandKind::TurnoutAddress;
    addressCommand.intArg = 1;
    addressCommand.intArg2 = 5;
    session.apply(addressCommand);

    ParsedCommand showCommand;
    showCommand.kind = CommandKind::Show;
    const std::string response = session.apply(showCommand);

    REQUIRE(response.find("turnout 1: 5") != std::string::npos);
}

TEST_CASE("an out-of-range turnout channel reports an error and stores nothing")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    ParsedCommand addressCommand;
    addressCommand.kind = CommandKind::TurnoutAddress;
    addressCommand.intArg = 13;
    addressCommand.intArg2 = 99;

    const std::string response = session.apply(addressCommand);

    REQUIRE(response.rfind("error:", 0) == 0);

    ParsedCommand showCommand;
    showCommand.kind = CommandKind::Show;
    const std::string showResponse = session.apply(showCommand);

    REQUIRE(showResponse.find("99") == std::string::npos);
}

TEST_CASE("save refuses a draft with an out-of-range turnout address and does not persist")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    ParsedCommand idCommand;
    idCommand.kind = CommandKind::Id;
    idCommand.intArg = 1;
    session.apply(idCommand);

    ParsedCommand wifiCommand;
    wifiCommand.kind = CommandKind::Wifi;
    wifiCommand.stringArg1 = "MyLayoutWifi";
    wifiCommand.stringArg2 = "hunter2";
    session.apply(wifiCommand);

    ParsedCommand brokerCommand;
    brokerCommand.kind = CommandKind::Broker;
    brokerCommand.stringArg1 = "192.168.1.50";
    brokerCommand.intArg2 = 1883;
    session.apply(brokerCommand);

    ParsedCommand addressCommand;
    addressCommand.kind = CommandKind::TurnoutAddress;
    addressCommand.intArg = 1;
    addressCommand.intArg2 = 9999;
    session.apply(addressCommand);

    ParsedCommand saveCommand;
    saveCommand.kind = CommandKind::Save;
    const std::string response = session.apply(saveCommand);

    REQUIRE(response.find("invalid config") != std::string::npos);
    REQUIRE(response.find("channel 1 address must be between 1 and 2048") != std::string::npos);
    REQUIRE(store.saveCount == 0);
}

TEST_CASE("save persists a valid draft to the config store")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    ParsedCommand idCommand;
    idCommand.kind = CommandKind::Id;
    idCommand.intArg = 1;
    session.apply(idCommand);

    ParsedCommand wifiCommand;
    wifiCommand.kind = CommandKind::Wifi;
    wifiCommand.stringArg1 = "MyLayoutWifi";
    wifiCommand.stringArg2 = "hunter2";
    session.apply(wifiCommand);

    ParsedCommand brokerCommand;
    brokerCommand.kind = CommandKind::Broker;
    brokerCommand.stringArg1 = "192.168.1.50";
    brokerCommand.intArg2 = 1883;
    session.apply(brokerCommand);

    ParsedCommand saveCommand;
    saveCommand.kind = CommandKind::Save;
    const std::string response = session.apply(saveCommand);

    REQUIRE(response == "saved\n");
    REQUIRE(store.saveCount == 1);
    REQUIRE(store.load().nodeId == 1);
}

TEST_CASE("save refuses an invalid draft and does not persist")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    ParsedCommand saveCommand;
    saveCommand.kind = CommandKind::Save;
    const std::string response = session.apply(saveCommand);

    REQUIRE(response.find("invalid config") != std::string::npos);
    REQUIRE(store.saveCount == 0);
}

TEST_CASE("save reports a failure when the config store cannot persist")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    ParsedCommand idCommand;
    idCommand.kind = CommandKind::Id;
    idCommand.intArg = 1;
    session.apply(idCommand);

    ParsedCommand wifiCommand;
    wifiCommand.kind = CommandKind::Wifi;
    wifiCommand.stringArg1 = "MyLayoutWifi";
    wifiCommand.stringArg2 = "hunter2";
    session.apply(wifiCommand);

    ParsedCommand brokerCommand;
    brokerCommand.kind = CommandKind::Broker;
    brokerCommand.stringArg1 = "192.168.1.50";
    brokerCommand.intArg2 = 1883;
    session.apply(brokerCommand);

    store.failNextSave = true;

    ParsedCommand saveCommand;
    saveCommand.kind = CommandKind::Save;
    const std::string response = session.apply(saveCommand);

    REQUIRE(response == "save failed: could not write to storage\n");
    REQUIRE(store.saveCount == 0);
}

TEST_CASE("reboot sets rebootRequested and confirms")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    REQUIRE_FALSE(session.rebootRequested());

    ParsedCommand rebootCommand;
    rebootCommand.kind = CommandKind::Reboot;
    const std::string response = session.apply(rebootCommand);

    REQUIRE(response == "rebooting\n");
    REQUIRE(session.rebootRequested());
}

TEST_CASE("an invalid parsed command echoes its error message")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    ParsedCommand invalidCommand;
    invalidCommand.kind = CommandKind::Invalid;
    invalidCommand.errorMessage = "usage: id <n>";

    const std::string response = session.apply(invalidCommand);

    REQUIRE(response == "error: usage: id <n>\n");
}

TEST_CASE("a fresh session loads the store's existing config as its draft")
{
    FakeConfigStore store;
    store.save(NodeConfig::factoryDefault().withNodeId(7));

    CommissioningSession session(store);

    ParsedCommand showCommand;
    showCommand.kind = CommandKind::Show;
    const std::string response = session.apply(showCommand);

    REQUIRE(response.find("id: 7") != std::string::npos);
}

TEST_CASE("draft reflects the current in-progress config, including after a mutation")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    REQUIRE(session.draft().nodeId == 0);

    ParsedCommand idCommand;
    idCommand.kind = CommandKind::Id;
    idCommand.intArg = 5;
    session.apply(idCommand);

    REQUIRE(session.draft().nodeId == 5);
}

TEST_CASE("turnout mode sets the channel's input mode in the draft")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    ParsedCommand command;
    command.kind = CommandKind::TurnoutMode;
    command.intArg = 2;
    command.inputMode = ChannelInputMode::Toggle;

    REQUIRE(session.apply(command) == "OK\n");
    REQUIRE(session.draft().channelInputModes[1] == ChannelInputMode::Toggle);
}

TEST_CASE("turnout mode with an out-of-range channel reports an error and changes nothing")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    ParsedCommand command;
    command.kind = CommandKind::TurnoutMode;
    command.intArg = 13;
    command.inputMode = ChannelInputMode::TwoButton;

    REQUIRE(session.apply(command) == "error: turnout channel must be between 1 and 12\n");
    for (const ChannelInputMode mode : session.draft().channelInputModes)
    {
        REQUIRE(mode == ChannelInputMode::Toggle);
    }
}

TEST_CASE("show prints each channel's input mode after its address")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    ParsedCommand address;
    address.kind = CommandKind::TurnoutAddress;
    address.intArg = 1;
    address.intArg2 = 5;
    session.apply(address);
    ParsedCommand mode;
    mode.kind = CommandKind::TurnoutMode;
    mode.intArg = 2;
    mode.inputMode = ChannelInputMode::TwoButton;
    session.apply(mode);

    ParsedCommand show;
    show.kind = CommandKind::Show;
    const std::string response = session.apply(show);

    REQUIRE(response.find("turnout 1: 5 (toggle)\n") != std::string::npos);
    REQUIRE(response.find("turnout 2: (unconfigured) (two-button)\n") != std::string::npos);
}
