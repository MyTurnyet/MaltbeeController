#pragma once

#include <string>
#include <vector>

#include "FirmwareVersion.h"
#include "ChannelInputMode.h"
#include "NodeConfig.h"
#include "WebFormSubmission.h"
#include "WifiScanFormatter.h"

class SetupFormRenderer
{
public:
    static std::string escapeHtml(const std::string& text)
    {
        std::string escaped;
        escaped.reserve(text.size());
        for (char c : text)
        {
            switch (c)
            {
            case '&':
                escaped += "&amp;";
                break;
            case '<':
                escaped += "&lt;";
                break;
            case '>':
                escaped += "&gt;";
                break;
            case '"':
                escaped += "&quot;";
                break;
            case '\'':
                escaped += "&#39;";
                break;
            default:
                escaped += c;
            }
        }
        return escaped;
    }

    template <int N>
    static std::string render(const BasicWebFormSubmission<N>& values, const std::vector<ScannedNetwork>& networks = {})
    {
        std::string html;
        html += "<!DOCTYPE html><html><head>";
        html += "<meta charset='utf-8'>";
        html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
        html += "<style>" + kStyle + "</style></head><body>";
        html += "<div class='card'><h1>MaltBee Panel Setup</h1>";
        html += "<p class='subtitle'>Configure this panel's network settings</p>";
        html += "<p class='version'>Firmware v" + std::string(kFirmwareVersion) + "</p>";
        html += "<form method='POST' action='/submit'>";
        html += "<label>Node ID</label><select name='id'>" + renderIdOptions(values.nodeId) + "</select>";
        html += "<label>WiFi SSID</label>";
        html += "<select onchange=\"document.getElementsByName('wifi_ssid')[0].value=this.value\">"
            + renderNetworkOptions(networks) + "</select>";
        html += "<input name='wifi_ssid' value='" + escapeHtml(values.wifiSsid) + "'>";
        html += "<p class='hint'>Pick a network above, or type one in directly if it's not listed. "
            "<a href='/rescan'>Rescan</a></p>";
        html += "<label>WiFi Password</label><input name='wifi_password' type='password' value=''>";
        html += "<p class='hint'>Leave blank to keep the current password.</p>";
        html += "<label>Broker Host</label><input name='broker_host' value='" + escapeHtml(values.brokerHost) + "'>";
        html += "<label>Broker Port</label><input name='broker_port' type='number' value='"
            + escapeHtml(values.brokerPort) + "'>";
        html += "<details><summary>Turnout Addresses and Modes</summary>";
        html += "<p class='warning'>Leave a channel blank to leave it unconfigured.</p>";
        for (int i = 0; i < N; ++i)
        {
            html += renderChannelField(i + 1, values.channelTurnoutAddresses[i]);
            html += renderModeField(i + 1, values.channelInputModes[i]);
        }
        html += "</details>";
        html += "<button type='submit'>Save</button>";
        html += "</form></div></body></html>";
        return html;
    }

private:
    static std::string renderNetworkOptions(const std::vector<ScannedNetwork>& networks)
    {
        std::string options = "<option value='' disabled selected hidden>-- select a nearby network --</option>";
        for (const auto& network : networks)
        {
            const std::string label = WifiScanFormatter::withSignalBars(network.ssid, network.rssi);
            options += "<option value='" + escapeHtml(network.ssid) + "'>" + escapeHtml(label) + "</option>";
        }
        return options;
    }

    static std::string renderIdOptions(const std::string& selectedId)
    {
        std::string options;
        if (selectedId.empty())
        {
            options += "<option value='' disabled selected hidden>-- select --</option>";
        }
        for (int i = NodeConfig::kMinNodeId; i <= NodeConfig::kMaxNodeId; ++i)
        {
            const std::string value = std::to_string(i);
            options += "<option value='" + value + "'" + (value == selectedId ? " selected" : "") + ">" + value
                + "</option>";
        }
        return options;
    }

    static std::string renderChannelField(int channelNumber, const std::string& address)
    {
        const std::string fieldName = "t" + std::to_string(channelNumber) + "_address";
        std::string html;
        html += "<label>Turnout " + std::to_string(channelNumber) + " Address</label>";
        html += "<input name='" + fieldName + "' type='number' value='" + escapeHtml(address) + "'>";
        return html;
    }

    static std::string renderModeField(const int channelNumber, const std::string& mode)
    {
        const std::string selected = mode == inputModeName(ChannelInputMode::Toggle)
            ? inputModeName(ChannelInputMode::Toggle) : inputModeName(ChannelInputMode::TwoButton);
        std::string html = "<label>Turnout " + std::to_string(channelNumber) + " Mode</label>";
        html += "<select name='t" + std::to_string(channelNumber) + "_mode'>";
        html += renderModeOption(inputModeName(ChannelInputMode::TwoButton), selected);
        html += renderModeOption(inputModeName(ChannelInputMode::Toggle), selected);
        return html + "</select>";
    }

    static std::string renderModeOption(const std::string& value, const std::string& selected)
    {
        return "<option value='" + value + "'" + (value == selected ? " selected" : "") + ">" + value + "</option>";
    }

    static inline const std::string kStyle =
        "body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;"
        "background:#f2f4f7;margin:0;padding:24px 16px;color:#1f2933;}"
        ".card{max-width:420px;margin:0 auto;background:#fff;border-radius:12px;"
        "box-shadow:0 1px 3px rgba(0,0,0,0.1);padding:24px;}"
        "h1{font-size:1.25rem;margin:0 0 4px;}"
        ".subtitle{color:#6b7280;font-size:0.875rem;margin:0 0 20px;}"
        ".version{color:#9ca3af;font-size:0.7rem;margin:0 0 12px;}"
        "label{display:block;font-size:0.8rem;font-weight:600;color:#374151;margin:16px 0 4px;}"
        "input,select{width:100%;box-sizing:border-box;padding:8px 10px;border:1px solid #d1d5db;"
        "border-radius:6px;font-size:0.95rem;}"
        "button{margin-top:24px;width:100%;padding:10px;background:#2563eb;color:#fff;"
        "border:none;border-radius:6px;font-size:1rem;font-weight:600;cursor:pointer;}"
        "button:hover{background:#1d4ed8;}"
        "details{margin-top:20px;}"
        "summary{cursor:pointer;font-size:0.85rem;font-weight:600;color:#374151;}"
        ".warning{color:#b45309;font-size:0.8rem;margin:8px 0 0;}"
        ".hint{color:#6b7280;font-size:0.8rem;margin:4px 0 0;}";
};
