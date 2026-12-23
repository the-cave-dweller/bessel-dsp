// What a bridge listens to in the core, dropped with the bridge.
#pragma once
#include "Core.h"
#include <functional>
#include <string>
#include <utility>
#include <vector>

class Watches {
public:
    using Fn = std::function<void()>;

    Watches() = default;
    ~Watches()
    {
        for (const auto& entry : stores_)
            entry.first->unwatch(entry.second);
        for (unsigned id : topics_)
            app::core().unlisten(id);
    }
    Watches(const Watches&) = delete;
    Watches& operator=(const Watches&) = delete;

    // fn runs when one of the keys changes; without keys, when any does. It
    // does not run now.
    void keys(app::Store& store, std::vector<std::string> keys, Fn fn)
    {
        const unsigned id = store.watch(std::move(keys), std::move(fn));
        stores_.push_back({&store, id});
    }
    void topic(app::Topic topic, Fn fn) { topics_.push_back(app::core().listen(topic, std::move(fn))); }

private:
    std::vector<std::pair<app::Store*, unsigned>> stores_;
    std::vector<unsigned> topics_;
};
