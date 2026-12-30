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
    clearHistory();
    path_ = path;
    preserveOriginal_=true;
    Values read = defaults_;
    gchar* text = nullptr;
    if (g_file_get_contents(path.c_str(), &text, nullptr, nullptr)) {
        const jdsp::Settings parsed = jdsp::Settings::parse(text);
        if (defaults_.count("peq_engine") && !parsed.has("peq_engine")) read["peq_engine"]="legacy";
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
    if (dirty_) return; // Never discard a profile that failed to save.
    clearHistory();
    if (!load && !g_file_test(path.c_str(),G_FILE_TEST_EXISTS)) {
        path_ = path;
        dirty_ = true;
        flush();
        return;
    }
    const auto previousPath=path_;
    Values kept;
    for (const std::string& key : keep)
        kept[key] = get(key);
    path_ = path;
    preserveOriginal_=true;
    Values read = defaults_;
    gchar* text = nullptr;
    if (g_file_get_contents(path.c_str(), &text, nullptr, nullptr)) {
        const jdsp::Settings parsed = jdsp::Settings::parse(text);
        if (defaults_.count("peq_engine") && !parsed.has("peq_engine")) read["peq_engine"]="legacy";
        for (const auto& entry : parsed.values())
            read[entry.first] = entry.second;
        g_free(text);
    }
    else if (g_file_test(path.c_str(),G_FILE_TEST_EXISTS)) {
        path_=previousPath;
        g_warning("Could not open the destination profile");
        return;
    }
    for (const auto& entry : kept)
        read[entry.first] = entry.second;
    std::vector<std::string> keys;
    for (const auto& v : read)
        if (!values_.count(v.first) || values_.at(v.first)!=v.second) keys.push_back(v.first);
    for (const auto& v : values_) if (!read.count(v.first)) keys.push_back(v.first);
    values_ = std::move(read);
    // A visit alone must not rewrite an existing profile.
    if (!g_file_test(path.c_str(), G_FILE_TEST_EXISTS)) {
        dirty_ = true;
        flush();
    }
    if (keys.empty()) keys.push_back("peq_engine");
    notify(keys);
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
    checkpoint(key);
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
        if (keys.empty()) checkpoint({});
        values_[entry.first] = entry.second;
        keys.push_back(entry.first);
    }
    if (keys.empty())
        return;
    touch();
    notify(keys);
}

Values Store::sound() const
{
    Values snapshot;
    for (const auto& e : defaults_) if (e.first!="powered_on") snapshot[e.first]=get(e.first);
    return snapshot;
}
void Store::clearHistory()
{
    past_.clear(); future_.clear(); other_.clear(); lastKey_.clear(); bankB_=false;
}
void Store::checkpoint(const std::string& key)
{
    if (replay_ || key=="powered_on" || !defaults_.count("peq_engine")) return;
    const gint64 now=g_get_monotonic_time();
    if (key.empty() || key!=lastKey_ || now-edited_>450000 || !future_.empty()) {
        if (past_.size()>=50) past_.erase(past_.begin());
        past_.push_back(sound());
    }
    future_.clear(); lastKey_=key; edited_=now;
}
bool Store::history(int direction)
{
    auto& take=direction<0 ? past_ : future_;
    auto& put=direction<0 ? future_ : past_;
    if (take.empty()) return false;
    put.push_back(sound());
    auto v=std::move(take.back()); take.pop_back();
    lastKey_.clear(); replay_=true; setAll(v); replay_=false;
    return true;
}
void Store::attenuateAlternate(double amount)
{
    double db=0;
    if (!other_.empty() && jdsp::parseNumber(other_.at("studio_trim"),db))
        other_["studio_trim"]=formatNumber(std::clamp(db+amount,-60.,0.));
}
bool Store::selectBank(bool b)
{
    if (bankB_==b) return false;
    auto v=sound();
    if (other_.empty()) other_=v;
    v.swap(other_);
    bankB_=b;
    past_.clear(); future_.clear(); lastKey_.clear();
    replay_=true; setAll(v); replay_=false;
    return true;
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
    // Preserve the original bytes, including comments and unknown fields, once.
    if (preserveOriginal_ && defaults_.count("peq_engine") && g_file_test(path_.c_str(),G_FILE_TEST_IS_REGULAR)) {
        auto original=path_+".pre-studio";
        if (!g_file_test(original.c_str(),G_FILE_TEST_EXISTS)) {
            gchar* before=nullptr;
            gsize bytes=0;
            if (!g_file_get_contents(path_.c_str(),&before,&bytes,nullptr)) {
                g_warning("Could not read the previous profile");return;
            }
            bool old=!jdsp::Settings::parse(std::string(before,bytes)).has("peq_engine");
            bool saved=!old || g_file_set_contents_full(original.c_str(),before,bytes,G_FILE_SET_CONTENTS_CONSISTENT,0600,nullptr);
            g_free(before);
            if (!saved) { g_warning("Could not preserve the previous profile");return; }
        }
    }
    jdsp::Settings out;
    for (const auto& entry : values_)
        out.set(entry.first, entry.second);
    const std::string text = out.serialize();
    dirty_ = !g_file_set_contents_full(path_.c_str(), text.data(), (gssize)text.size(),
        G_FILE_SET_CONTENTS_CONSISTENT, 0600, nullptr);
    if (dirty_) g_warning("Could not save the settings");
    else preserveOriginal_=false;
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
