#pragma once

#include <string>

#include "../domain/NodeConfig.h"
#include "../ports/KeyValueStore.h"

// Maps a BasicNodeConfig<N> onto KeyValueStore keys. The key names are what
// NVS already holds, so never rename them. Input modes (md<index>) were added
// on 2026-12-16; a store written earlier has no md keys, and those channels
// load as TwoButton (decision D3) so a wired throw/close panel keeps working.
// A store that was never saved loads the default mode, Toggle.
template <int N>
class NodeConfigCodec
{
public:
    BasicNodeConfig<N> load(KeyValueStore& store) const
    {
        BasicNodeConfig<N> config = loadNetwork(store);
        for (int i = 0; i < N; ++i)
        {
            loadChannel(store, i, config);
        }
        return config;
    }

    bool save(KeyValueStore& store, const BasicNodeConfig<N>& config) const
    {
        bool ok = saveNetwork(store, config);
        for (int i = 0; i < N; ++i)
        {
            ok = saveChannel(store, i, config) && ok;
        }
        return ok;
    }

private:
    static constexpr int kDefaultBrokerPort = 1883;

    BasicNodeConfig<N> loadNetwork(KeyValueStore& store) const
    {
        return BasicNodeConfig<N>::factoryDefault()
            .withNodeId(store.getInt("nodeId", 0))
            .withWifi(store.getString("wifiSsid"), store.getString("wifiPw"))
            .withBroker(store.getString("brokerHost"), store.getInt("brokerPort", kDefaultBrokerPort));
    }

    void loadChannel(KeyValueStore& store, const int index, BasicNodeConfig<N>& config) const
    {
        config.channelTurnoutAddresses[index] = store.getInt(addressKey(index), 0);
        config.channelInputModes[index] = inputModeFromStored(store.getInt(modeKey(index), missingMode(config)));
    }

    // Only a validated config is ever saved, so a node id means a saved config.
    static int missingMode(const BasicNodeConfig<N>& config)
    {
        const bool everSaved = config.nodeId != 0;
        return static_cast<int>(everSaved ? ChannelInputMode::TwoButton : kDefaultInputMode);
    }

    bool saveNetwork(KeyValueStore& store, const BasicNodeConfig<N>& config) const
    {
        store.putString("wifiSsid", config.wifiSsid);
        store.putString("wifiPw", config.wifiPassword);
        store.putString("brokerHost", config.brokerHost);
        const bool idSaved = store.putInt("nodeId", config.nodeId);
        return store.putInt("brokerPort", config.brokerPort) && idSaved;
    }

    bool saveChannel(KeyValueStore& store, const int index, const BasicNodeConfig<N>& config) const
    {
        const bool addressSaved = store.putInt(addressKey(index), config.channelTurnoutAddresses[index]);
        const int mode = static_cast<int>(config.channelInputModes[index]);
        return store.putInt(modeKey(index), mode) && addressSaved;
    }

    std::string addressKey(const int index) const { return "ch" + std::to_string(index); }

    std::string modeKey(const int index) const { return "md" + std::to_string(index); }
};
