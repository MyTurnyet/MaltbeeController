#pragma once

#ifdef ARDUINO

#include <Preferences.h>

#include "../ports/KeyValueStore.h"

// KeyValueStore over an already-opened ESP32 Preferences namespace. The caller
// owns begin()/end().
class PreferencesKeyValueStore final : public KeyValueStore
{
public:
    explicit PreferencesKeyValueStore(Preferences& prefs) : prefs_(prefs) {}

    int getInt(const std::string& key, const int fallback) override { return prefs_.getInt(key.c_str(), fallback); }

    std::string getString(const std::string& key) override { return prefs_.getString(key.c_str(), "").c_str(); }

    bool putInt(const std::string& key, const int value) override { return prefs_.putInt(key.c_str(), value) > 0; }

    void putString(const std::string& key, const std::string& value) override
    {
        prefs_.putString(key.c_str(), value.c_str());
    }

private:
    Preferences& prefs_;
};

#endif
