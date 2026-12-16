#pragma once

#include <string>

// Persistent key/value storage, shaped after ESP32 Preferences (NVS). Missing
// keys read as the fallback (ints) or "" (strings).
class KeyValueStore
{
public:
    virtual ~KeyValueStore() = default;

    virtual int getInt(const std::string& key, int fallback) = 0;
    virtual std::string getString(const std::string& key) = 0;
    virtual bool putInt(const std::string& key, int value) = 0;
    // Unchecked: Preferences::putString() returns 0 both on failure and when
    // writing an empty string, so its result cannot be trusted.
    virtual void putString(const std::string& key, const std::string& value) = 0;
};
