#ifdef ARDUINO

#include "NvsConfigStore.h"

#include <Preferences.h>

#include "../application/NodeConfigCodec.h"
#include "PreferencesKeyValueStore.h"

namespace
{
    constexpr const char* kNamespace = "mcsnode";
}

template <int N>
BasicNodeConfig<N> BasicNvsConfigStore<N>::load()
{
    Preferences prefs;
    prefs.begin(kNamespace, true);
    PreferencesKeyValueStore store(prefs);
    const BasicNodeConfig<N> config = NodeConfigCodec<N>().load(store);
    prefs.end();
    return config;
}

template <int N>
bool BasicNvsConfigStore<N>::save(const BasicNodeConfig<N>& config)
{
    Preferences prefs;
    const bool opened = prefs.begin(kNamespace, false);
    PreferencesKeyValueStore store(prefs);
    const bool saved = NodeConfigCodec<N>().save(store, config);
    prefs.end();
    return opened && saved;
}

template class BasicNvsConfigStore<12>;
template class BasicNvsConfigStore<4>;
template class BasicNvsConfigStore<32>;

#endif
