// The effects on PulseAudio, and on PipeWire through its PulseAudio server.
//
// A virtual sink receives the applications. Its monitor is recorded, run
// through the engine and played on the real output:
//
//   applications -> bessel_dsp_sink -> monitor -> engine -> output sink
//
// What it takes from the PipeWire flavour of JDSP4Linux, which the PulseAudio
// one lacked:
//  - The sound is processed in the callback of the stream, with no GStreamer
//    pipeline in between.
//  - The output follows the default of the system, or one the user chose,
//    while it runs: plugging headphones or connecting Bluetooth moves it.
//  - The list of excluded applications applies at once, in both directions.
//  - Nothing runs while nothing plays: the streams are paused, so the sound
//    card can sleep. Turning the effects off removes the virtual sink.
//  - The virtual sink does not outlive the program (see Guardian.h).
//
// Threads: everything here runs in the thread of the PulseAudio main loop,
// under its lock. The public functions take that lock and may be called from
// the main thread; the callbacks are delivered in the main thread.
#pragma once
#include "Codecs.h"
#include "DriftBuffer.h"
#include "Engine.h"
#include "Speakers.h"
#include "Guardian.h"
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <pulse/pulseaudio.h>
#include <string>
#include <vector>

namespace audio {

enum class State {
    Off,        // effects turned off: no virtual sink, nothing is touched
    Connecting, // waiting for the sound server
    NoOutput,   // the server has no output to play on
    Idle,       // ready, nothing is playing
    Running,
    Failed,     // detail says why
};

struct Output {
    uint32_t index = PA_INVALID_INDEX;
    std::string name;            // of the sink
    std::string description;
    std::string port;            // active port, empty when it has none
    std::string portDescription;
    std::string kind;            // speaker, headphones, bluetooth, usb, hdmi, other
    unsigned rate = 0;
    bool isDefault = false;
    // One per place the sound comes out of: a sink and its port.
    std::string id() const { return port.empty() ? name : name + ":" + port; }
};

struct App {
    std::string id;      // what the exclusion list holds
    std::string name;
    std::string icon;
    bool processed = false; // at least one of its streams goes through the effects
    bool playing = false;
    unsigned streams = 0;
    unsigned rate = 0;      // of the stream that plays, else of the first one
    unsigned channels = 0;
    std::string format;
};

struct Options {
    CodecPolicy codecs;
    bool powered = true;
    std::string output;                // sink name; empty follows the default of the system
    std::vector<std::string> excluded; // application ids
    bool onlyListed = false;           // the list names the only applications processed
    bool events = false;               // notification and interface sounds too
    std::string layout = "stereo";
    double subCutoff = 80;
    int latency = 1;                   // 0 short, 1 balanced, 2 long: fewer wake-ups
    double idleSeconds = 5;            // pause after this long with nothing playing; 0 never pauses
    bool keepVolume = true;            // the virtual sink stays at 100 %
    bool route = true;                 // move the streams of the applications
    std::string sinkName = "bessel_dsp_sink";
};

struct Status {
    Codecs codecs;
    State state = State::Connecting;
    std::string detail;
    std::string server;   // name of the sound server
    Output output;        // where it plays, or would play
    unsigned rate = 0;    // of the processing, 0 while there is none
    double delayMs = 0;   // added by the effects path
};

struct Meter {
    float peak = 0;       // since the last call
    float load = 0;       // share of the time of a block, smoothed
    unsigned dropouts = 0;
};

class Service {
public:
    struct Callbacks {
        std::function<void()> status, apps, outputs;
    };

    Service(jdsp::Engine& engine, Callbacks callbacks);
    ~Service();
    Service(const Service&) = delete;
    Service& operator=(const Service&) = delete;

    void start(const Options& options);
    // Gives the streams back, removes the virtual sink and disconnects.
    void stop();
    void setOptions(const Options& options);

    Status status();
    std::vector<App> apps();
    std::vector<Output> outputs();
    Meter meter();

private:
    struct Sink {
        uint32_t card = PA_INVALID_INDEX;
        std::string codec;
        uint32_t index = PA_INVALID_INDEX, module = PA_INVALID_INDEX;
        std::string name, description, monitor, port, portDescription, kind;
        unsigned rate = 0, channels = 0;
        pa_channel_map map{};
        bool hardware = false, loud = true;
    };
    struct Input {
        uint32_t index = PA_INVALID_INDEX, client = PA_INVALID_INDEX, sink = PA_INVALID_INDEX;
        std::string id, name, icon, role, format;
        unsigned rate = 0, channels = 0;
        bool corked = false, ours = false, fresh = true;
    };
    struct Lock;

    // Sound server
    void connect();
    void disconnect();
    void onReady();
    void onLost(const char* why);
    void query();
    void evaluate();
    const Sink* findSink(const std::string& name) const;
    const Sink* pickOutput() const;
    void setState(State state, const std::string& detail = {});
    void notify(unsigned what);

    // Virtual sink
    void loadSink(unsigned rate, bool norewinds);
    void unloadSink();
    void checkModule(uint32_t module);

    // Streams
    void createStreams(const Sink& own, const Sink& out);
    void destroyStreams();
    void restartClock();
    void movePlayback(const Sink& out);
    void updateActivity();
    void resume();
    void pause();
    void armIdle(bool on);
    void read(pa_stream* stream);
    void write(pa_stream* stream, size_t bytes);

    // Applications
    bool wanted(const Input& input) const;
    void route(bool all);
    void release(const Sink* out);
    void moveInput(uint32_t index, uint32_t sink);

    static void contextState(pa_context*, void*);
    static void subscribed(pa_context*, pa_subscription_event_type_t, uint32_t, void*);
    static void serverInfo(pa_context*, const pa_server_info*, void*);
    static void sinkInfo(pa_context*, const pa_sink_info*, int, void*);
    static void sinkListed(pa_context*, const pa_sink_info*, int, void*);
    static void inputInfo(pa_context*, const pa_sink_input_info*, int, void*);
    static void moduleInfo(pa_context*, const pa_module_info*, int, void*);
    static void moduleLoaded(pa_context*, uint32_t, void*);
    static void moduleUnloaded(pa_context*, int, void*);
    static void streamState(pa_stream*, void*);
    static void streamRead(pa_stream*, size_t, void*);
    static void streamWrite(pa_stream*, size_t, void*);
    static void streamMoved(pa_stream*, void*);
    static void streamUnderflow(pa_stream*, void*);
    static void playbackMoved(pa_context*, int, void*);
    static void idleTimer(pa_mainloop_api*, pa_time_event*, const struct timeval*, void*);
    static void retryTimer(pa_mainloop_api*, pa_time_event*, const struct timeval*, void*);
    static void firstTurn(pa_mainloop_api*, pa_defer_event*, void*);
    static int dispatch(void*);

    jdsp::Engine& engine_;
    Callbacks callbacks_;
    Options opt_;
    Guardian guardian_;

    pa_threaded_mainloop* loop_ = nullptr;
    pa_context* context_ = nullptr;
    pa_time_event* idle_ = nullptr;
    pa_time_event* retry_ = nullptr;
    bool ready_ = false, haveServer_ = false, haveSinks_ = false, stopping_ = false;
    std::string defaultSink_, server_;
    std::map<uint32_t, Sink> sinks_;
    std::map<uint32_t, Input> inputs_;

    uint32_t module_ = PA_INVALID_INDEX; // of the virtual sink, once known to be ours
    bool loading_ = false, unloading_ = false, checking_ = false, foreign_ = false, plain_ = false, broken_ = false;

    pa_stream* record_ = nullptr;
    pa_stream* playback_ = nullptr;
    bool recordReady_ = false, playbackReady_ = false, corked_ = true, idleArmed_ = false, moving_ = false;
    uint32_t playbackSink_ = PA_INVALID_INDEX;
    double lastCreate_ = 0;

    jdsp::DriftBuffer buffer_;
    Speakers speakers_;
    std::vector<float> work_, zeros_;
    unsigned rate_ = 0, block_ = 0, fragment_ = 0, request_ = 0;
    uint64_t silent_ = 0;   // frames of silence going in
    float tail_ = 0;        // peak of the last block that came out
    std::atomic<float> peak_{0.0f}, load_{0.0f};
    std::atomic<unsigned> dropouts_{0};

    void resetCodecs();
    void discoverCodecs(const Sink* out);
    void applyCodec();
    pa_operation* codecQuery_ = nullptr;
    uint32_t codecCard_ = PA_INVALID_INDEX, codecSink_ = PA_INVALID_INDEX, lastCard_ = PA_INVALID_INDEX;
    std::string codecPath_, codecHint_, lastChoice_;
    Status status_;
    std::atomic<unsigned> pending_{0};
    std::shared_ptr<Service*> alive_;
};

} // namespace audio
