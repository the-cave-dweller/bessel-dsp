// A set of settings kept in a file, with the parts of the interface that
// show them. Everything in the main thread.
#pragma once
#include "Defaults.h"
#include <functional>
#include <glib-object.h>
#include <string>
#include <vector>

namespace app {

std::string formatNumber(double value, int digits = 6); // no trailing zeros, always with a dot

class Store {
public:
    using Fn = std::function<void()>;

    explicit Store(Values defaults);
    ~Store();
    Store(const Store&) = delete;
    Store& operator=(const Store&) = delete;

    // Reads the file; what it does not mention takes its default.
    void open(const std::string& path);
    // Changes the file behind the settings. With `load` the values come from
    // it (the defaults when it does not exist); without, the current values
    // are written to it. Keys in `keep` stay as they are in both cases.
    void move(const std::string& path, bool load, const std::vector<std::string>& keep = {});
    const std::string& path() const { return path_; }

    const std::string& get(const std::string& key) const;
    double num(const std::string& key) const;
    bool flag(const std::string& key) const;
    void set(const std::string& key, const std::string& value);
    void set(const std::string& key, const char* value) { set(key, std::string(value)); }
    void set(const std::string& key, double value) { set(key, formatNumber(value)); }
    void set(const std::string& key, bool value) { set(key, std::string(value ? "true" : "false")); }
    void setAll(const Values& values);
    const Values& values() const { return values_; }
    const Values& defaults() const { return defaults_; }
    const std::string& fallback(const std::string& key) const;

    // Calls fn now and whenever one of the keys changes, until the owner (a
    // GObject: a widget, usually) is destroyed. Returns the owner.
    template <class T> T* bind(T* owner, std::vector<std::string> keys, Fn fn)
    {
        bindTo(reinterpret_cast<GObject*>(owner), std::move(keys), std::move(fn));
        return owner;
    }
    // The same without an owner and without the first call.
    unsigned watch(std::vector<std::string> keys, Fn fn);
    void unwatch(unsigned id);

    // Called a moment after the last change, once for a burst of them.
    Fn changed;
    // Writes the file now if something is waiting.
    void flush();

private:
    struct Binding {
        unsigned id;
        std::vector<std::string> keys; // empty: every key
        Fn fn;
        GObject* owner;
    };
    void bindTo(GObject* owner, std::vector<std::string> keys, Fn fn);
    void notify(const std::vector<std::string>& keys);
    void touch();
    void checkpoint(const std::string& key);
    void clearHistory();
    Values sound() const;
    std::vector<Values> past_, future_;
    Values other_;
    bool replay_ = false, bankB_ = false;
    std::string lastKey_;
    gint64 edited_ = 0;
public:
    bool history(int direction);
    bool selectBank(bool b);
    const Values& alternate() const { return other_; }
    void attenuateAlternate(double amount);
    bool bankB() const { return bankB_; }
    void copyBank() { other_ = sound(); }
    bool canUndo() const { return !past_.empty(); }
    bool canRedo() const { return !future_.empty(); }
private:
    static void ownerGone(void* data, GObject* where);
    static gboolean onSettle(void* data);
    static gboolean onSave(void* data);

    Values defaults_, values_;
    std::string path_;
    std::vector<Binding> bindings_;
    unsigned next_ = 1, settle_ = 0, save_ = 0;
    bool dirty_ = false, preserveOriginal_ = false;
};

} // namespace app
