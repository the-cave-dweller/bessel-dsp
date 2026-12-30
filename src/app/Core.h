// What the interface talks to: the settings, the engine and the sound
// service. It lives as long as the program; the window comes and goes.
#pragma once
#include "Engine.h"
#include "Pulse.h"
#include "Store.h"
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

namespace app {

const Values& appDefaults();

enum class Topic { Status, Apps, Outputs, Engine, Files, Count };

struct Profile {
    std::string id, name;
    bool active = false;
};

class Core {
public:
    using Fn = std::function<void()>;

    Core();
    ~Core();
    Core(const Core&) = delete;
    Core& operator=(const Core&) = delete;

    // False when the folders of the user cannot be written.
    bool start();
    void stop();

    Store dsp, app;
    const std::string& pluginPath() const { return pluginPath_; }
    bool setPlugin(const std::string& path) {
        if (!engine_.setPlugin(path)) return false;
        pluginPath_=path;
        return true;
    }

    audio::Status status() { return service_.status(); }
    std::vector<audio::App> apps() { return service_.apps(); }
    std::vector<audio::Output> outputs() { return service_.outputs(); }
    audio::Meter meter() { return service_.meter(); }
    void restartAudio();
    void selectCodec(const std::string& device, const std::string& value);

    // fn runs on every event of the topic until the owner (a GObject: a
    // widget, usually) is destroyed. Returns the owner.
    template <class T> T* listen(T* owner, Topic topic, Fn fn)
    {
        listenFor(reinterpret_cast<GObject*>(owner), topic, std::move(fn));
        return owner;
    }
    // The same without an owner, until unlisten().
    unsigned listen(Topic topic, Fn fn);
    void unlisten(unsigned id);
    const jdsp::Event& event() const { return event_; }    // during Topic::Engine
    const std::string& folder() const { return folder_; }  // during Topic::Files

    // A file of the library was written, renamed or deleted.
    void filesChanged(const std::string& folder);
    // Compiles the active script again even when its file did not change.
    void rerunScript();

    // Applications left out of the effects (or the only ones processed).
    std::vector<std::string> excluded() const;
    void setExcluded(const std::vector<std::string>& ids);

    // Settings of each output.
    std::vector<Profile> profiles() const;
    void copyProfile(const std::string& from, const std::vector<std::string>& to);
    void deleteProfiles(const std::vector<std::string>& ids);

    void revert();
    bool savePreset(const std::string& name, std::string* error = nullptr);
    bool loadPreset(const std::string& name);
    // What JamesDSP for Linux has in this account, into the library: its presets, its
    // settings as the preset `settingsName` and its files. False when it has nothing here.
    bool bringDesktop(const std::string& settingsName, int* presets, int* files);
    std::string makeBackup();
    // 0 good, else the archive::Error. files: how many library files it wrote.
    int restoreBackup(const std::string& bytes, bool clean, int* files);
    int repairAssets();
    void setAutostart(bool on);
    std::string report();

private:
    struct Listener {
        unsigned id;
        Topic topic;
        Fn fn;
        GObject* owner;
    };
    void listenFor(GObject* owner, Topic topic, Fn fn);
    void emit(Topic topic);
    void post(bool restartScript = false);
    void work();
    audio::Options options() const;
    void onStatus();
    void followOutput(const audio::Status& status);
    std::string profilePath(const std::string& id) const;
    void rememberProfile(const std::string& id, const std::string& name);
    static void ownerGone(void* data, GObject* where);
    static gboolean deliver(void* data);

    std::string library_;
    std::string pluginPath_;
    jdsp::Engine engine_;
    audio::Service service_;
    bool started_ = false;
    std::string profile_; // id of the output whose settings are loaded, empty without profiles

    std::vector<Listener> listeners_;
    unsigned next_ = 1;
    jdsp::Event event_{};
    std::string folder_;

    // Events of the engine arrive from its threads.
    std::mutex eventsLock_;
    std::deque<jdsp::Event> events_;
    bool delivering_ = false;

    // The engine is configured away from the interface: loading an impulse
    // response takes a moment.
    std::thread worker_;
    std::mutex workLock_;
    std::condition_variable wake_;
    std::deque<jdsp::Settings> work_;
    bool quit_ = false, running_ = false;
};

Core& core();

} // namespace app
