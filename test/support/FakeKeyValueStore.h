#pragma once

#include <map>
#include <string>

#include "ports/KeyValueStore.h"

class FakeKeyValueStore final : public KeyValueStore
{
public:
    std::map<std::string, int> ints;
    std::map<std::string, std::string> strings;
    bool failIntWrites = false;

    int getInt(const std::string& key, const int fallback) override
    {
        const auto found = ints.find(key);
        return found == ints.end() ? fallback : found->second;
    }

    std::string getString(const std::string& key) override
    {
        const auto found = strings.find(key);
        return found == strings.end() ? std::string() : found->second;
    }

    bool putInt(const std::string& key, const int value) override
    {
        if (failIntWrites)
        {
            return false;
        }
        ints[key] = value;
        return true;
    }

    void putString(const std::string& key, const std::string& value) override
    {
        strings[key] = value;
    }
};
