#include <catch2/catch_test_macros.hpp>

#include "domain/CommandLineParser.h"

TEST_CASE("parses id command")
{
    const ParsedCommand command = CommandLineParser::parse("id 5");

    REQUIRE(command.kind == CommandKind::Id);
    REQUIRE(command.intArg == 5);
}

TEST_CASE("id command with a non-numeric argument is invalid")
{
    const ParsedCommand command = CommandLineParser::parse("id abc");

    REQUIRE(command.kind == CommandKind::Invalid);
    REQUIRE_FALSE(command.errorMessage.empty());
}

TEST_CASE("id command with no argument is invalid")
{
    const ParsedCommand command = CommandLineParser::parse("id");

    REQUIRE(command.kind == CommandKind::Invalid);
}

TEST_CASE("parses wifi command")
{
    const ParsedCommand command = CommandLineParser::parse("wifi MyLayoutWifi hunter2");

    REQUIRE(command.kind == CommandKind::Wifi);
    REQUIRE(command.stringArg1 == "MyLayoutWifi");
    REQUIRE(command.stringArg2 == "hunter2");
}

TEST_CASE("wifi command with a missing password is invalid")
{
    const ParsedCommand command = CommandLineParser::parse("wifi MyLayoutWifi");

    REQUIRE(command.kind == CommandKind::Invalid);
}

TEST_CASE("parses broker command")
{
    const ParsedCommand command = CommandLineParser::parse("broker 192.168.1.50 1883");

    REQUIRE(command.kind == CommandKind::Broker);
    REQUIRE(command.stringArg1 == "192.168.1.50");
    REQUIRE(command.intArg2 == 1883);
}

TEST_CASE("broker command with a non-numeric port is invalid")
{
    const ParsedCommand command = CommandLineParser::parse("broker 192.168.1.50 abc");

    REQUIRE(command.kind == CommandKind::Invalid);
}

TEST_CASE("parses turnout address command")
{
    const ParsedCommand command = CommandLineParser::parse("turnout 3 address 17");

    REQUIRE(command.kind == CommandKind::TurnoutAddress);
    REQUIRE(command.intArg == 3);
    REQUIRE(command.intArg2 == 17);
}

TEST_CASE("turnout command missing the address keyword is invalid")
{
    const ParsedCommand command = CommandLineParser::parse("turnout 3 17");

    REQUIRE(command.kind == CommandKind::Invalid);
}

TEST_CASE("turnout command with a non-numeric channel is invalid")
{
    const ParsedCommand command = CommandLineParser::parse("turnout x address 17");

    REQUIRE(command.kind == CommandKind::Invalid);
}

TEST_CASE("turnout command with a non-numeric address is invalid")
{
    const ParsedCommand command = CommandLineParser::parse("turnout 3 address xyz");

    REQUIRE(command.kind == CommandKind::Invalid);
}

TEST_CASE("parses show command")
{
    const ParsedCommand command = CommandLineParser::parse("show");

    REQUIRE(command.kind == CommandKind::Show);
}

TEST_CASE("parses save command")
{
    const ParsedCommand command = CommandLineParser::parse("save");

    REQUIRE(command.kind == CommandKind::Save);
}

TEST_CASE("parses reboot command")
{
    const ParsedCommand command = CommandLineParser::parse("reboot");

    REQUIRE(command.kind == CommandKind::Reboot);
}

TEST_CASE("unknown command is invalid")
{
    const ParsedCommand command = CommandLineParser::parse("frobnicate");

    REQUIRE(command.kind == CommandKind::Invalid);
    REQUIRE_FALSE(command.errorMessage.empty());
}

TEST_CASE("empty line is invalid")
{
    const ParsedCommand command = CommandLineParser::parse("");

    REQUIRE(command.kind == CommandKind::Invalid);
}

TEST_CASE("blank line (whitespace only) is invalid")
{
    const ParsedCommand command = CommandLineParser::parse("   ");

    REQUIRE(command.kind == CommandKind::Invalid);
}

TEST_CASE("parses turnout mode toggle")
{
    const ParsedCommand command = CommandLineParser::parse("turnout 3 mode toggle");

    REQUIRE(command.kind == CommandKind::TurnoutMode);
    REQUIRE(command.intArg == 3);
    REQUIRE(command.inputMode == ChannelInputMode::Toggle);
}

TEST_CASE("parses turnout mode two-button")
{
    const ParsedCommand command = CommandLineParser::parse("turnout 12 mode two-button");

    REQUIRE(command.kind == CommandKind::TurnoutMode);
    REQUIRE(command.intArg == 12);
    REQUIRE(command.inputMode == ChannelInputMode::TwoButton);
}

TEST_CASE("turnout mode with an unknown mode word is invalid and names the choices")
{
    const ParsedCommand command = CommandLineParser::parse("turnout 3 mode single");

    REQUIRE(command.kind == CommandKind::Invalid);
    REQUIRE(command.errorMessage == "turnout mode must be toggle or two-button");
}

TEST_CASE("turnout mode with a non-numeric channel is invalid")
{
    const ParsedCommand command = CommandLineParser::parse("turnout x mode toggle");

    REQUIRE(command.kind == CommandKind::Invalid);
}

TEST_CASE("a turnout command with neither address nor mode shows both usages")
{
    const ParsedCommand command = CommandLineParser::parse("turnout 3 colour red");

    REQUIRE(command.kind == CommandKind::Invalid);
    REQUIRE(command.errorMessage == "usage: turnout <n> address <address> | turnout <n> mode toggle|two-button");
}
