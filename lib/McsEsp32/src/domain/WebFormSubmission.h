#pragma once

#include <array>
#include <string>

#include "NodeConfig.h"

template <int N>
struct BasicWebFormSubmission
{
    std::string nodeId;
    std::string wifiSsid;
    std::string wifiPassword;
    std::string brokerHost;
    std::string brokerPort;
    std::array<std::string, N> channelTurnoutAddresses;
    // "two-button" or "toggle"; anything else submits as the default, toggle.
    std::array<std::string, N> channelInputModes;
};

using WebFormSubmission = BasicWebFormSubmission<12>;
using WebFormSubmission4 = BasicWebFormSubmission<4>;
