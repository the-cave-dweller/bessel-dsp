#include "Core.h"
#include "Archive.h"
#include "DesktopConf.h"
#include "Files.h"
#include "Json.h"
#include "Paths.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <glib-object.h>

namespace fs = std::filesystem;

namespace app {

namespace {

Core* instance = nullptr;

// The settings that belong to the phone and not to an output.
const std::vector<std::string> kGlobal = {"powered_on"};

std::string fileName(const std::string& id)
{
    std::string out;
    for (unsigned char c : id)
        out += g_ascii_isalnum(c) || c == '.' || c == '-' || c == '_' ? (char)c : '_';
    // Two outputs that only differ in what was replaced keep apart.
    return out.substr(0, 80) + "-" + std::to_string(g_str_hash(id.c_str()) % 100000);
}

std::string outputName(const audio::Output& o)
{
    if (o.description.empty())
        return o.name;
    return o.portDescription.empty() ? o.description : o.portDescription + " · " + o.description;
}

jdsp::Settings indexOf(const std::string& folder)
{
    gchar* text = nullptr;
    jdsp::Settings index;
    if (g_file_get_contents((folder + "/index.conf").c_str(), &text, nullptr, nullptr)) {
        index = jdsp::Settings::parse(text);
        g_free(text);
    }
    return index;
}

void writeIndex(const std::string& folder, const jdsp::Settings& index)
{
    const std::string text = index.serialize();
    g_file_set_contents((folder + "/index.conf").c_str(), text.data(), (gssize)text.size(), nullptr);
}

const char* stateName(audio::State s)
{
    switch (s) {
    case audio::State::Off: return "off";
    case audio::State::Connecting: return "connecting";
    case audio::State::NoOutput: return "no output";
    case audio::State::Idle: return "idle";
    case audio::State::Running: return "running";
    case audio::State::Failed: return "failed";
    }
    return "";
}

} // namespace

const Values& appDefaults()
{
    static const Values defaults = {
        {"theme", "bessel"}, {"theme_mode", "system"}, {"pure_black", "false"}, {"show_icons", "true"},
        {"language", "system"}, {"editor_size", "13"},
        {"profiles", "false"}, {"studio_compact", "false"},
        {"bluetooth_codecs", "{}"}, {"output_device", ""}, {"latency", "1"}, {"idle_seconds", "5"}, {"keep_volume", "true"},
        {"excluded_apps", "[]"}, {"only_listed", "false"}, {"process_events", "false"},
        {"autostart", "false"}, {"background", "true"},
        // AutoEQ: the headphones and target chosen, and what the DDC effect had before it.
        {"autoeq_name", ""}, {"autoeq_by", ""}, {"autoeq_target", ""}, {"autoeq_target_name", ""},
        {"autoeq_gain", "6"}, {"autoeq_filters", "10"}, {"autoeq_restore", ""}, {"autoeq_relative", "false"},
        {"assets_version", ""}, {"window_width", "420"}, {"window_height", "780"},
    };
    return defaults;
}

Core& core() { return *instance; }

Core::Core()
    : dsp(dspDefaults()), app(appDefaults()), library_(paths::library()),
      engine_(library_, [this](const jdsp::Event& e) {
          std::lock_guard<std::mutex> lock(eventsLock_);
          // A script that prints in every block must not fill the memory.
          if (events_.size() > 400 && e.kind == jdsp::EventKind::LiveprogOutput)
              return;
          events_.push_back(e);
          if (!delivering_) {
              delivering_ = true;
              g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, deliver, this, nullptr);
          }
      }),
      service_(engine_, {[this] { onStatus(); }, [this] { emit(Topic::Apps); }, [this] { emit(Topic::Outputs); }})
{
    instance = this;
}

Core::~Core()
{
    stop();
    g_idle_remove_by_data(this);
    for (const Listener& l : listeners_)
        g_object_weak_unref(G_OBJECT(l.owner), ownerGone, this);
    instance = nullptr;
}

bool Core::start()
{
    if (!paths::prepare())
        return false;
    app.open(paths::config() + "/app.conf");
    dsp.open(paths::config() + "/audio.conf");
    if (app.get("assets_version") != APP_VERSION) {
        paths::installAssets(false);
        app.set("assets_version", APP_VERSION);
    }

    // Before there is sound this only stores them: the engine takes them
    // when the first stream configures it.
    jdsp::Settings first;
    for (const auto& entry : dsp.values())
        first.set(entry.first, entry.second);
    engine_.apply(first);
    worker_ = std::thread([this] { work(); });

    dsp.changed = [this] { post(); };
    dsp.watch({"powered_on","speaker_layout","sub_cutoff"}, [this] { service_.setOptions(options()); });
    app.changed = [this] { service_.setOptions(options()); };
    app.watch({"profiles"}, [this] {
        const audio::Status now = service_.status();
        if (app.flag("profiles")) {
            // Seed a new output only. Re-enabling profiles must restore saved settings.
            profile_ = now.output.id();
            if (!profile_.empty()) {
                rememberProfile(profile_, outputName(now.output));
                const auto path = profilePath(profile_);
                dsp.move(path, g_file_test(path.c_str(), G_FILE_TEST_EXISTS), kGlobal);
            }
        } else {
            profile_.clear();
            dsp.move(paths::config() + "/audio.conf", true, kGlobal);
        }
    });
    app.watch({"autostart"}, [this] { setAutostart(app.flag("autostart")); });

    started_ = true;
    service_.start(options());
    return true;
}

void Core::stop()
{
    if (!started_)
        return;
    started_ = false;
    service_.stop();
    {
        std::lock_guard<std::mutex> lock(workLock_);
        quit_ = true;
    }
    wake_.notify_all();
    if (worker_.joinable())
        worker_.join();
    dsp.flush();
    app.flush();
}

void Core::restartAudio()
{
    service_.stop();
    service_.start(options());
    post();
}

void Core::selectCodec(const std::string& device, const std::string& value)
{
    audio::CodecPolicy prefs(app.get("bluetooth_codecs"));
    if (prefs.select(status().codecs, device, value))
        app.set("bluetooth_codecs", prefs.dump());
}

audio::Options Core::options() const
{
    audio::Options o;
    o.powered = dsp.flag("powered_on");
    o.layout = dsp.get("speaker_layout");
    o.subCutoff = dsp.num("sub_cutoff");
    o.codecs = audio::CodecPolicy(app.get("bluetooth_codecs"));
    o.output = app.get("output_device");
    o.excluded = excluded();
    o.onlyListed = app.flag("only_listed");
    o.events = app.flag("process_events");
    o.latency = std::clamp((int)app.num("latency"), 0, 2);
    o.idleSeconds = std::clamp(app.num("idle_seconds"), 0.0, 3600.0);
    o.keepVolume = app.flag("keep_volume");
    return o;
}

// ------------------------------------------------------------ the engine
void Core::post(bool restartScript)
{
    jdsp::Settings s;
    for (const auto& entry : dsp.values())
        s.set(entry.first, entry.second);
    {
        std::lock_guard<std::mutex> lock(workLock_);
        // Only the last state matters, except for the pass that turns the
        // script off so that it starts again.
        if (!restartScript)
            while (!work_.empty() && work_.back().flag("liveprog_enable", false) == s.flag("liveprog_enable", false))
                work_.pop_back();
        if (restartScript) {
            jdsp::Settings off = s;
            off.set("liveprog_enable", "false");
            work_.push_back(off);
        }
        work_.push_back(s);
    }
    wake_.notify_one();
}

void Core::work()
{
    std::unique_lock<std::mutex> lock(workLock_);
    while (!quit_) {
        if (work_.empty()) {
            // While it plays, look now and then for a filter that diverged.
            if (running_)
                wake_.wait_for(lock, std::chrono::seconds(3));
            else
                wake_.wait(lock);
        }
        if (quit_)
            break;
        if (!work_.empty()) {
            jdsp::Settings s = std::move(work_.front());
            work_.pop_front();
            lock.unlock();
            engine_.apply(s);
            lock.lock();
        } else if (running_) {
            lock.unlock();
            engine_.recover();
            lock.lock();
        }
    }
}

void Core::rerunScript() { post(true); }

gboolean Core::deliver(void* data)
{
    auto* self = static_cast<Core*>(data);
    std::deque<jdsp::Event> events;
    {
        std::lock_guard<std::mutex> lock(self->eventsLock_);
        events.swap(self->events_);
        self->delivering_ = false;
    }
    for (jdsp::Event& e : events) {
        self->event_ = std::move(e);
        self->emit(Topic::Engine);
    }
    return G_SOURCE_REMOVE;
}

// ------------------------------------------------------------- listeners
void Core::listenFor(GObject* owner, Topic topic, Fn fn)
{
    listeners_.push_back({next_++, topic, std::move(fn), owner});
    g_object_weak_ref(owner, ownerGone, this);
}

unsigned Core::listen(Topic topic, Fn fn)
{
    listeners_.push_back({next_, topic, std::move(fn), nullptr});
    return next_++;
}

void Core::unlisten(unsigned id)
{
    listeners_.erase(std::remove_if(listeners_.begin(), listeners_.end(), [id](const Listener& l) { return l.id == id; }), listeners_.end());
}

void Core::ownerGone(void* data, GObject* where)
{
    auto& all = static_cast<Core*>(data)->listeners_;
    auto it = std::find_if(all.begin(), all.end(), [where](const Listener& l) { return l.owner == where; });
    if (it != all.end())
        all.erase(it);
}

void Core::emit(Topic topic)
{
    std::vector<unsigned> due;
    for (const Listener& l : listeners_)
        if (l.topic == topic)
            due.push_back(l.id);
    for (unsigned id : due) {
        auto it = std::find_if(listeners_.begin(), listeners_.end(), [id](const Listener& l) { return l.id == id; });
        if (it == listeners_.end())
            continue;
        Fn fn = it->fn;
        fn();
    }
}

void Core::filesChanged(const std::string& folder)
{
    folder_ = folder;
    emit(Topic::Files);
    post(); // the engine notices a file that changed by its date
}

// ----------------------------------------------------------------- sound
void Core::onStatus()
{
    const audio::Status now = service_.status();
    {
        std::lock_guard<std::mutex> lock(workLock_);
        running_ = now.state == audio::State::Running;
    }
    wake_.notify_one();
    followOutput(now);
    emit(Topic::Status);
}

std::string Core::profilePath(const std::string& id) const { return paths::profiles() + "/" + fileName(id) + ".conf"; }

void Core::rememberProfile(const std::string& id, const std::string& name)
{
    jdsp::Settings index = indexOf(paths::profiles());
    if (index.text(fileName(id)) == id + "\t" + name)
        return;
    index.set(fileName(id), id + "\t" + name);
    writeIndex(paths::profiles(), index);
}

void Core::followOutput(const audio::Status& now)
{
    if (!app.flag("profiles"))
        return;
    const std::string id = now.output.id();
    if (id.empty() || id == profile_)
        return;
    profile_ = id;
    rememberProfile(id, outputName(now.output));
    // An output seen for the first time starts with the default settings.
    dsp.move(profilePath(id), true, kGlobal);
}

std::vector<Profile> Core::profiles() const
{
    std::vector<Profile> list;
    const jdsp::Settings index = indexOf(paths::profiles());
    for (const auto& entry : index.values()) {
        std::error_code ec;
        if (!fs::is_regular_file(paths::profiles() + "/" + entry.first + ".conf", ec))
            continue;
        const size_t tab = entry.second.find('\t');
        if (tab == std::string::npos)
            continue;
        Profile p{entry.second.substr(0, tab), entry.second.substr(tab + 1), false};
        p.active = p.id == profile_;
        list.push_back(p);
    }
    std::sort(list.begin(), list.end(), [](const Profile& a, const Profile& b) { return a.name < b.name; });
    return list;
}

void Core::copyProfile(const std::string& from, const std::vector<std::string>& to)
{
    dsp.flush();
    std::error_code ec;
    for (const std::string& id : to) {
        if (id == from)
            continue;
        fs::copy_file(profilePath(from), profilePath(id), fs::copy_options::overwrite_existing, ec);
        if (id == profile_)
            dsp.move(profilePath(id), true, kGlobal);
    }
}

void Core::deleteProfiles(const std::vector<std::string>& ids)
{
    dsp.flush();
    jdsp::Settings index = indexOf(paths::profiles());
    std::error_code ec;
    for (const std::string& id : ids) {
        fs::remove(profilePath(id), ec);
        index.erase(fileName(id));
    }
    writeIndex(paths::profiles(), index);
    // The one in use starts again from the defaults.
    if (std::find(ids.begin(), ids.end(), profile_) != ids.end()) {
        const audio::Status now = service_.status();
        rememberProfile(profile_, outputName(now.output));
        dsp.move(profilePath(profile_), true, kGlobal);
    }
}

// ---------------------------------------------------------- applications
std::vector<std::string> Core::excluded() const
{
    std::vector<std::string> ids;
    Json list;
    if (Json::parse(app.get("excluded_apps"), list))
        for (const Json& item : list.items())
            if (!item.text().empty())
                ids.push_back(item.text());
    return ids;
}

void Core::setExcluded(const std::vector<std::string>& ids)
{
    Json list = Json::array();
    for (const std::string& id : ids)
        list.add(id);
    app.set("excluded_apps", list.dump());
}

// --------------------------------------------------- presets and backups
void Core::revert()
{
    Values values;
    for (const std::string& key : archive::presetKeys())
        values[key] = dsp.fallback(key);
    dsp.setAll(values);
}

bool Core::savePreset(const std::string& name, std::string* error)
{
    const bool ok = files::write("Presets", name + ".tar", archive::makePreset(dsp.values(), library_), true, error);
    if (ok)
        filesChanged("Presets");
    return ok;
}

bool Core::loadPreset(const std::string& name)
{
    std::string bytes;
    Values values = dsp.values();
    if (!files::read("Presets", name, bytes) || archive::applyPreset(bytes, library_, values) != archive::Error::None)
        return false;
    for (const std::string& key : kGlobal)
        values[key] = dsp.get(key);
    dsp.setAll(values);
    filesChanged("Liveprog"); // a preset carries its script
    return true;
}

bool Core::bringDesktop(const std::string& settingsName, int* presets, int* files)
{
    const std::string from = desktopconf::folder();
    if (from.empty())
        return false;
    const desktopconf::Brought brought = desktopconf::bringAll(from, library_, settingsName);
    *presets = brought.presets;
    *files = brought.files;
    if (brought.presets || brought.files)
        for (const auto& lib : archive::libraries())
            filesChanged(lib.folder);
    return true;
}

std::string Core::makeBackup()
{
    dsp.flush();
    std::vector<archive::Entry> profiles;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(paths::profiles(),ec)) {
        if (entry.is_symlink(ec) || !entry.is_regular_file(ec) || entry.path().extension()!=".conf") continue;
        gchar* text=nullptr;
        gsize len=0;
        if (!g_file_get_contents(entry.path().c_str(),&text,&len,nullptr)) return {};
        profiles.push_back({entry.path().filename().string(),std::string(text,len)});
        g_free(text);
    }
    if (ec) return {};
    return archive::makeBackup(dsp.values(), library_, profiles);
}

int Core::restoreBackup(const std::string& bytes, bool clean, int* written)
{
    Values values = dsp.values();
    dsp.flush();
    std::vector<archive::Entry> profiles;
    const archive::Error e = archive::restoreBackup(bytes, library_, clean, values, written, &profiles);
    if (e != archive::Error::None)
        return (int)e;
    // Keep local device bindings on conflicts. Preserve different incoming copies
    // separately, including their index, without replacing a live profile.
    if (!profiles.empty()) {
        const auto folder=paths::profiles();
        auto merged=indexOf(folder);
        std::string recovery;
        for (const auto& item:profiles) {
            if (item.name=="index.conf") {
                auto input=jdsp::Settings::parse(item.data);
                for (const auto& pair:input.values()) {
                    auto tab=pair.second.find('\t');
                    if (tab!=std::string::npos && fileName(pair.second.substr(0,tab))==pair.first && !merged.has(pair.first))
                        merged.set(pair.first,pair.second);
                }
                continue;
            }
            auto file=folder+"/"+item.name;
            if (g_file_test(file.c_str(),G_FILE_TEST_EXISTS)) {
                gchar* data=nullptr;
                if (g_file_get_contents(file.c_str(),&data,nullptr,nullptr)) {
                    const bool same=item.data==data;g_free(data);
                    if (same) continue;
                }
                if (recovery.empty()) {
                    recovery=folder+"/restored-"+std::to_string(g_get_real_time());
                    if (g_mkdir_with_parents(recovery.c_str(),0700)!=0) return (int)archive::Error::Io;
                }
                file=recovery+"/"+item.name;
            }
            if (!g_file_set_contents_full(file.c_str(),item.data.data(),item.data.size(),G_FILE_SET_CONTENTS_CONSISTENT,0600,nullptr))
                return (int)archive::Error::Io;
        }
        if (!recovery.empty()) for (const auto& item:profiles) if (item.name=="index.conf")
            g_file_set_contents((recovery+"/index.conf").c_str(),item.data.data(),item.data.size(),nullptr);
        writeIndex(folder,merged);
    }
    for (const std::string& key : kGlobal)
        values[key] = dsp.get(key);
    if (profiles.empty() || profile_.empty()) dsp.setAll(values);
    for (const auto& lib : archive::libraries())
        filesChanged(lib.folder);
    return 0;
}

int Core::repairAssets()
{
    const int written = paths::installAssets(true);
    for (const auto& lib : archive::libraries())
        filesChanged(lib.folder);
    return written;
}

void Core::setAutostart(bool on)
{
    const std::string file = paths::autostart();
    std::error_code ec;
    if (!on) {
        fs::remove(file, ec);
        return;
    }
    fs::create_directories(fs::path(file).parent_path(), ec);
    const std::string text = "[Desktop Entry]\nType=Application\nName=BesselDSP\nIcon=" APP_ID "\nExec=bessel-dsp --hidden\n"
                             "X-GNOME-Autostart-enabled=true\nNoDisplay=true\n";
    g_file_set_contents(file.c_str(), text.data(), (gssize)text.size(), nullptr);
}

std::string Core::report()
{
    const audio::Status s = service_.status();
    const audio::Meter m = service_.meter();
    std::string out;
    auto line = [&out](const std::string& name, const std::string& value) { out += name + ": " + value + "\n"; };
    line("BesselDSP", APP_VERSION);
    line("Sound server", s.server.empty() ? "?" : s.server);
    line("State", std::string(stateName(s.state)) + (s.detail.empty() ? "" : " (" + s.detail + ")"));
    line("Output", s.output.name.empty() ? "none" : s.output.description + " [" + s.output.id() + "], " + s.output.kind);
    if (!s.codecs.device.empty()) {
        line("Bluetooth codec", s.codecs.active);
        line("Preferred codec", s.codecs.preferred.empty() ? "system" : s.codecs.preferred);
    }
    line("Output rate", std::to_string(s.output.rate) + " Hz");
    line("Processing rate", s.rate ? std::to_string(s.rate) + " Hz" : "-");
    line("Added delay", formatNumber(s.delayMs, 1) + " ms");
    line("Latency setting", app.get("latency"));
    line("Processor time", formatNumber(m.load * 100.0, 1) + " % of a block");
    line("Dropouts", std::to_string(m.dropouts));
    line("Blocks skipped", std::to_string(engine_.skippedBlocks()));
    line("Profiles", app.flag("profiles") ? "on, " + profile_ : "off");
    line("Applications", std::to_string(service_.apps().size()));
    line("Outputs", std::to_string(service_.outputs().size()));
    line("Library", library_);
    line("Settings", paths::config());
    return out;
}

} // namespace app
