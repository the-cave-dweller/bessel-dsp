#pragma once
#include "Json.h"
#include <map>
#include <string>
#include <vector>

namespace audio {

struct Codecs {
    std::string device, active, preferred;
    std::vector<std::pair<std::string, std::string>> choices;
    bool failed = false;

    bool offers(const std::string& key) const
    {
        for (const auto& item : choices)
            if (item.first == key)
                return true;
        return false;
    }

    void readList(const char* data)
    {
        Json list;
        if (data && Json::parse(data, list))
            for (const auto& item : list.items()) {
                const auto& id = item["name"].text();
                const auto& name = item["description"].text();
                if (!id.empty() && !offers(id))
                    choices.emplace_back(id, name.empty() ? id : name);
            }
    }

    // BlueZ card names survive a change of sink, port or codec. Keep
    // PipeWire profile identifiers separate from PulseAudio codec names.
    static std::string key(const std::string& card, bool pipewire)
    {
        if (card.size() != 28 || card.compare(0, 11, "bluez_card.") != 0)
            return {};
        std::string address = card.substr(11);
        for (size_t i = 0; i < address.size(); ++i) {
            char& c = address[i];
            if (i % 3 == 2) {
                if (c != '_') return {};
            } else {
                if (c >= 'a' && c <= 'f') c -= 'a' - 'A';
                if (!(c >= 'A' && c <= 'F') && !(c >= '0' && c <= '9')) return {};
            }
        }
        return (pipewire ? "pw." : "pa.") + address;
    }

    std::string label() const
    {
        for (const auto& item : choices)
            if (item.first == active)
                return item.second;
        return active;
    }
};

struct CodecPolicy {
    std::map<std::string, std::string> saved;
    explicit CodecPolicy(const std::string& data = "{}")
    {
        Json obj;
        if (Json::parse(data, obj))
            for (const auto& item : obj.members())
                if (!item.second.text().empty())
                    saved.emplace(item.first, item.second.text());
    }
    std::string dump() const
    {
        Json obj = Json::object();
        for (const auto& item : saved)
            obj.set(item.first, item.second);
        return obj.dump();
    }
    std::string get(const std::string& device) const
    {
        auto i = saved.find(device);
        return i == saved.end() ? "" : i->second;
    }
    bool select(const Codecs& list, const std::string& device, const std::string& value)
    {
        if (device.empty() || device != list.device || (!value.empty() && !list.offers(value)))
            return false;
        if (value.empty()) saved.erase(device);
        else saved[device] = value;
        return true;
    }
};
}
