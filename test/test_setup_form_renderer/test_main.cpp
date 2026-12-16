#include <catch2/catch_test_macros.hpp>

#include "domain/FirmwareVersion.h"
#include "domain/SetupFormRenderer.h"
#include "domain/WifiScanFormatter.h"

namespace
{
    WebFormSubmission emptyValues()
    {
        WebFormSubmission form;
        return form;
    }
}

TEST_CASE("escapeHtml escapes each HTML-significant character")
{
    REQUIRE(SetupFormRenderer::escapeHtml("&") == "&amp;");
    REQUIRE(SetupFormRenderer::escapeHtml("<") == "&lt;");
    REQUIRE(SetupFormRenderer::escapeHtml(">") == "&gt;");
    REQUIRE(SetupFormRenderer::escapeHtml("\"") == "&quot;");
    REQUIRE(SetupFormRenderer::escapeHtml("'") == "&#39;");
}

TEST_CASE("escapeHtml leaves ordinary characters untouched")
{
    REQUIRE(SetupFormRenderer::escapeHtml("MyLayoutWifi123") == "MyLayoutWifi123");
}

TEST_CASE("render embeds the escaped wifi ssid value")
{
    WebFormSubmission form = emptyValues();
    form.wifiSsid = "My\"Wifi";

    const std::string html = SetupFormRenderer::render(form);

    REQUIRE(html.find("My&quot;Wifi") != std::string::npos);
}

TEST_CASE("render never embeds a wifi password, even when one is set")
{
    WebFormSubmission form = emptyValues();
    form.wifiPassword = "pass&word";

    const std::string html = SetupFormRenderer::render(form);

    REQUIRE(html.find("name='wifi_password' type='password' value=''") != std::string::npos);
    REQUIRE(html.find("pass&word") == std::string::npos);
    REQUIRE(html.find("pass&amp;word") == std::string::npos);
}

TEST_CASE("render includes a hint that a blank password keeps the current one")
{
    const std::string html = SetupFormRenderer::render(emptyValues());

    REQUIRE(html.find("Leave blank to keep the current password.") != std::string::npos);
}

TEST_CASE("render embeds the broker host and port values")
{
    WebFormSubmission form = emptyValues();
    form.brokerHost = "192.168.1.50";
    form.brokerPort = "1883";

    const std::string html = SetupFormRenderer::render(form);

    REQUIRE(html.find("192.168.1.50") != std::string::npos);
    REQUIRE(html.find("value='1883'") != std::string::npos);
}

TEST_CASE("render's id dropdown spans the full valid node id range")
{
    const std::string html = SetupFormRenderer::render(emptyValues());

    REQUIRE(html.find(">1</option>") != std::string::npos);
    REQUIRE(html.find(">99</option>") != std::string::npos);
    REQUIRE(html.find(">100</option>") == std::string::npos);
    REQUIRE(html.find(">0</option>") == std::string::npos);
}

TEST_CASE("render's selected node id is marked selected")
{
    WebFormSubmission form = emptyValues();
    form.nodeId = "7";

    const std::string html = SetupFormRenderer::render(form);

    REQUIRE(html.find("value='7' selected") != std::string::npos);
}

TEST_CASE("render includes a labeled input for each of the 12 turnout channels")
{
    WebFormSubmission form = emptyValues();
    form.channelTurnoutAddresses[0] = "5";
    form.channelTurnoutAddresses[11] = "600";

    const std::string html = SetupFormRenderer::render(form);

    REQUIRE(html.find("Turnout 1 Address") != std::string::npos);
    REQUIRE(html.find("name='t1_address'") != std::string::npos);
    REQUIRE(html.find("value='5'") != std::string::npos);
    REQUIRE(html.find("Turnout 12 Address") != std::string::npos);
    REQUIRE(html.find("name='t12_address'") != std::string::npos);
    REQUIRE(html.find("value='600'") != std::string::npos);
}

TEST_CASE("render displays the current firmware version")
{
    const std::string html = SetupFormRenderer::render(emptyValues());

    REQUIRE(html.find(kFirmwareVersion) != std::string::npos);
}

TEST_CASE("render's network dropdown includes an option for each scanned network")
{
    const std::vector<ScannedNetwork> networks = {{"MyLayoutWifi", -45}, {"NeighborNet", -68}};

    const std::string html = SetupFormRenderer::render(emptyValues(), networks);

    REQUIRE(html.find("<option value='MyLayoutWifi'>") != std::string::npos);
    REQUIRE(html.find(WifiScanFormatter::withSignalBars("MyLayoutWifi", -45)) != std::string::npos);
    REQUIRE(html.find("<option value='NeighborNet'>") != std::string::npos);
    REQUIRE(html.find(WifiScanFormatter::withSignalBars("NeighborNet", -68)) != std::string::npos);
}

TEST_CASE("render's network dropdown shows only the placeholder when no networks were scanned")
{
    const std::string html = SetupFormRenderer::render(emptyValues());

    REQUIRE(html.find("-- select a nearby network --") != std::string::npos);
    REQUIRE(html.find("<option value='MyLayoutWifi'>") == std::string::npos);
}

TEST_CASE("render escapes a scanned network name containing HTML-significant characters")
{
    const std::vector<ScannedNetwork> networks = {{"My\"Network", -50}};

    const std::string html = SetupFormRenderer::render(emptyValues(), networks);

    REQUIRE(html.find("My&quot;Network") != std::string::npos);
    REQUIRE(html.find("My\"Network") == std::string::npos);
}

TEST_CASE("render's existing wifi ssid text field is unaffected by the network dropdown")
{
    WebFormSubmission form = emptyValues();
    form.wifiSsid = "AlreadyConfiguredWifi";
    const std::vector<ScannedNetwork> networks = {{"SomeOtherNetwork", -50}};

    const std::string html = SetupFormRenderer::render(form, networks);

    REQUIRE(html.find("name='wifi_ssid' value='AlreadyConfiguredWifi'") != std::string::npos);
}

TEST_CASE("render includes a labeled input for each of the 4 turnout channels on the node variant")
{
    WebFormSubmission4 form;
    form.channelTurnoutAddresses[0] = "5";
    form.channelTurnoutAddresses[3] = "600";

    const std::string html = SetupFormRenderer::render(form);

    REQUIRE(html.find("Turnout 1 Address") != std::string::npos);
    REQUIRE(html.find("name='t1_address'") != std::string::npos);
    REQUIRE(html.find("value='5'") != std::string::npos);
    REQUIRE(html.find("Turnout 4 Address") != std::string::npos);
    REQUIRE(html.find("name='t4_address'") != std::string::npos);
    REQUIRE(html.find("value='600'") != std::string::npos);
    REQUIRE(html.find("Turnout 5 Address") == std::string::npos);
}

TEST_CASE("render includes an input-mode select for each channel with both modes")
{
    const std::string html = SetupFormRenderer::render(emptyValues());

    REQUIRE(html.find("Turnout 1 Mode") != std::string::npos);
    REQUIRE(html.find("<select name='t1_mode'>") != std::string::npos);
    REQUIRE(html.find("<select name='t12_mode'>") != std::string::npos);
    REQUIRE(html.find("<option value='two-button'") != std::string::npos);
    REQUIRE(html.find("<option value='toggle'") != std::string::npos);
}

TEST_CASE("render selects the channel's current mode, and two-button when the mode is blank")
{
    WebFormSubmission form = emptyValues();
    form.channelInputModes[2] = "toggle";

    const std::string html = SetupFormRenderer::render(form);

    const std::string channel3 = html.substr(html.find("name='t3_mode'"));
    REQUIRE(channel3.find("<option value='toggle' selected>") < channel3.find("</select>"));
    const std::string channel1 = html.substr(html.find("name='t1_mode'"));
    REQUIRE(channel1.find("<option value='two-button' selected>") < channel1.find("</select>"));
}
