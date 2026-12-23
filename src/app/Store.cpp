#include "Store.h"
#include "Settings.h"
#include <algorithm>
#include <charconv>

namespace app {

std::string formatNumber(double value, int digits)
{
    char text[64];
    auto r = std::to_chars(text, text + sizeof text, value, std::chars_format::fixed, digits);
    std::string s(text, r.ptr);
    if (s.find('.') != std::string::npos) {
        while (s.back() == '0')
            s.pop_back();
        if (s.back() == '.')
            s.pop_back();
    }
    return s == "-0" ? "0" : s;
}

Store::Store(Values defaults) : defaults_(std::move(defaults)), values_(defaults_) {}

Store::~Store()
{
    flush();
    if (settle_)
        g_source_remove(settle_);
    for (const Binding& b : bindings_)
        if (b.owner)
            g_object_weak_unref(G_OBJECT(b.owner), ownerGone, this);
}

void Store::open(const std::string& path)
{
    path_ = path;
    Values read = defaults_;
    gchar* text = nullptr;
    if (g_file_get_contents(path.c_str(), &text, nullptr, nullptr)) {
        const jdsp::Settings parsed = jdsp::Settings::parse(text);
        for (const auto& entry : parsed.values())
            read[entry.first] = entry.second;
        g_free(text);
    }
    std::vector<std::string> keys;
    for (const auto& entry : read)
        if (values_[entry.first] != entry.second)
            keys.push_back(entry.first);
    values_ = std::move(read);
    notify(keys);
}

void Store::move(const std::string& path, bool load, const std::vector<std::string>& keep)
{
    flush();
    if (!load) {
        path_ = path;
        dirty_ = true;
        flush();
        return;
    }
    Values kept;
    for (const std::string& key : keep)
        kept[key] = get(key);
    path_ = path;
    Values read = defaults_;
    gchar* text = nullptr;
    if (g_file_get_contents(path.c_str(), &text, nullptr, nullptr)) {
        const jdsp::Settings parsed = jdsp::Settings::parse(text);
        for (const auto& entry : parsed.values())
            read[entry.first] = entry.second;
        g_free(text);
    }
    for (const auto& entry : kept)
        read[entry.first] = entry.second;
    setAll(read);
    dirty_ = true;
    flush();
}

const std::string& Store::fallback(const std::string& key) const
{
    static const std::string none;
    auto it = defaults_.find(key);
    return it == defaults_.end() ? none : it->second;
}

const std::string& Store::get(const std::string& key) const
{
    auto it = values_.find(key);
    return it == values_.end() ? fallback(key) : it->second;
}

double Store::num(const std::string& key) const
{
    double v = 0;
    if (jdsp::parseNumber(get(key), v) || jdsp::parseNumber(fallback(key), v))
        return v;
    return 0;
}

bool Store::flag(const std::string& key) const { return get(key) == "true"; }

void Store::set(const std::string& key, const std::string& value)
{
    auto it = values_.find(key);
    if (it != values_.end() && it->second == value)
        return;
    values_[key] = value;
    touch();
    notify({key});
}

void Store::setAll(const Values& values)
{
    std::vector<std::string> keys;
    for (const auto& entry : values) {
        auto it = values_.find(entry.first);
        if (it != values_.end() && it->second == entry.second)
            continue;
        values_[entry.first] = entry.second;
        keys.push_back(entry.first);
    }
    if (keys.empty())
        return;
    touch();
    notify(keys);
}

void Store::touch()
{
    dirty_ = true;
    // The engine hears a slider while it moves; the file waits for it to stop.
    if (!settle_)
        settle_ = g_timeout_add(25, onSettle, this);
    if (save_)
        g_source_remove(save_);
    save_ = g_timeout_add(600, onSave, this);
}

gboolean Store::onSettle(void* data)
{
    auto* self = static_cast<Store*>(data);
    self->settle_ = 0;
    if (self->changed)
        self->changed();
    return G_SOURCE_REMOVE;
}

gboolean Store::onSave(void* data)
{
    auto* self = static_cast<Store*>(data);
    self->save_ = 0;
    self->flush();
    return G_SOURCE_REMOVE;
}

void Store::flush()
{
    if (save_) {
        g_source_remove(save_);
        save_ = 0;
    }
    if (!dirty_ || path_.empty())
        return;
    dirty_ = false;
    jdsp::Settings out;
    for (const auto& entry : values_)
        out.set(entry.first, entry.second);
    const std::string text = out.serialize();
    g_file_set_contents(path_.c_str(), text.data(), (gssize)text.size(), nullptr); // atomic: a rename
}

void Store::bindTo(GObject* owner, std::vector<std::string> keys, Fn fn)
{
    bindings_.push_back({next_++, std::move(keys), fn, owner});
    g_object_weak_ref(owner, ownerGone, this);
    fn();
}

unsigned Store::watch(std::vector<std::string> keys, Fn fn)
{
    bindings_.push_back({next_, std::move(keys), std::move(fn), nullptr});
    return next_++;
}

void Store::unwatch(unsigned id)
{
    bindings_.erase(std::remove_if(bindings_.begin(), bindings_.end(), [id](const Binding& b) { return b.id == id; }),
                    bindings_.end());
}

void Store::ownerGone(void* data, GObject* where)
{
    auto* self = static_cast<Store*>(data);
    auto& all = self->bindings_;
    // One weak reference was taken for each binding and this call spends one.
    auto it = std::find_if(all.begin(), all.end(), [where](const Binding& b) { return b.owner == where; });
    if (it != all.end())
        all.erase(it);
}

void Store::notify(const std::vector<std::string>& keys)
{
    if (keys.empty())
        return;
    // A function may bind or unbind others, or change more keys.
    std::vector<unsigned> due;
    for (const Binding& b : bindings_) {
        bool hit = b.keys.empty();
        for (const std::string& key : b.keys)
            hit = hit || std::find(keys.begin(), keys.end(), key) != keys.end();
        if (hit)
            due.push_back(b.id);
    }
    for (unsigned id : due) {
        auto it = std::find_if(bindings_.begin(), bindings_.end(), [id](const Binding& b) { return b.id == id; });
        if (it == bindings_.end())
            continue;
        Fn fn = it->fn;
        fn();
    }
}

} // namespace app
