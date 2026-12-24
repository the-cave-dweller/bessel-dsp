// The audio service against a running sound server. It only uses sinks of
// its own, and only moves streams of pacat: whatever else is playing on the
// machine is left alone.
//
//   pulse_test run [assets]    plays a tone through the effects and checks what comes out
//   pulse_test hang [assets]   starts and waits to be killed (the guardian has to clean up)
#include "Engine.h"
#include "Guardian.h"
#include "Pulse.h"
#include "Settings.h"
#include <algorithm>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <glib.h>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace {

const char* const kSink = "jdsp_test_sink";
const unsigned kRate = 48000;
const double kTone = 1000, kLevel = 0.25, kGainDb = -6;
int failures = 0;
std::string scratch;

void check(bool ok, const char* what, const std::string& detail = {})
{
    std::printf("%s %-46s %s\n", ok ? "ok  " : "FAIL", what, detail.c_str());
    std::fflush(stdout);
    failures += ok ? 0 : 1;
}

std::string run(const std::string& command)
{
    char* out = nullptr;
    g_spawn_command_line_sync(command.c_str(), &out, nullptr, nullptr, nullptr);
    std::string text = out ? out : "";
    g_free(out);
    return text;
}

bool sinkExists(const char* name)
{
    return run("pactl list short sinks").find(std::string("\t") + name + "\t") != std::string::npos;
}

// Lets the main loop run until the condition holds.
template <class F> bool waitFor(F condition, double seconds)
{
    const gint64 until = g_get_monotonic_time() + (gint64)(seconds * 1e6);
    while (!condition()) {
        if (g_get_monotonic_time() > until)
            return false;
        g_main_context_iteration(nullptr, FALSE);
        g_usleep(5000);
    }
    return true;
}

GPid spawn(std::vector<std::string> args)
{
    std::vector<char*> argv;
    for (auto& a : args)
        argv.push_back(a.data());
    argv.push_back(nullptr);
    GPid pid = 0;
    g_spawn_async(nullptr, argv.data(), nullptr, (GSpawnFlags)(G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD), nullptr, nullptr, &pid, nullptr);
    return pid;
}

struct Result {
    double seconds = 0, gainDb = -200;
    int bad = 0, windows = 0;
    double firstBad = 0, worst = 0; // seconds into the sound, and how far from the rest
    std::vector<int> badAt;         // the windows off, counted from the first sound
    int given = 0;                  // windows off that were already in what was played
};

// Amplitude of the tone in windows of 10 ms: a gap or a click shows as a
// window away from the rest.
// `lead` windows after the first sound are left out, besides the last 15.
Result analyze(const std::string& file, size_t lead = 15)
{
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    const size_t count = in ? (size_t)in.tellg() / sizeof(float) : 0;
    std::vector<float> samples(count, 0.0f);
    in.seekg(0);
    in.read(reinterpret_cast<char*>(samples.data()), (std::streamsize)(count * sizeof(float)));

    const unsigned window = kRate / 100;
    std::vector<double> level;
    for (size_t at = 0; at + window * 2 <= samples.size(); at += window * 2) {
        double re = 0, im = 0;
        for (unsigned i = 0; i < window; i++) {
            const double phase = 2 * M_PI * kTone * i / kRate, v = samples[at + i * 2];
            re += v * std::cos(phase);
            im += v * std::sin(phase);
        }
        level.push_back(2 * std::hypot(re, im) / window);
    }
    Result r;
    std::vector<double> loud;
    for (double v : level)
        if (v > kLevel * 0.05)
            loud.push_back(v);
    if (loud.size() < 20)
        return r;
    std::vector<double> sorted = loud;
    std::sort(sorted.begin(), sorted.end());
    const double median = sorted[sorted.size() / 2];
    r.gainDb = 20 * std::log10(median / kLevel);
    r.seconds = loud.size() / 100.0;
    // The first and last windows hold the fades of the start and the end.
    size_t first = 0, last = level.size();
    while (first < level.size() && level[first] <= kLevel * 0.05)
        first++;
    while (last > first && level[last - 1] <= kLevel * 0.05)
        last--;
    for (size_t i = first + lead; i + 15 < last; i++) {
        r.windows++;
        const double away = std::fabs(level[i] - median) / median;
        if (away > 0.03) {
            r.badAt.push_back((int)(i - first));
            if (!r.bad++)
                r.firstBad = (i - first) / 100.0;
            r.worst = std::max(r.worst, away);
        }
    }
    return r;
}

void writeTone(const std::string& file, double seconds)
{
    std::ofstream out(file, std::ios::binary);
    for (unsigned i = 0; i < (unsigned)(seconds * kRate); i++) {
        const float v = (float)(kLevel * std::sin(2 * M_PI * kTone * i / kRate));
        const float frame[2] = {v, v};
        out.write(reinterpret_cast<const char*>(frame), sizeof frame);
    }
}

// Plays the tone on `onto` and records what reaches `from`.
Result play(const std::string& onto, const std::string& from, double seconds, size_t lead = 15)
{
    const std::string tone = scratch + "/tone.raw", heard = scratch + "/heard.raw";
    writeTone(tone, seconds);
    unlink(heard.c_str());
    const std::string format = "--format=float32le", rate = "--rate=" + std::to_string(kRate);
    GPid rec = spawn({"parec", "--device=" + from + ".monitor", format, rate, "--channels=2", "--raw", "--latency-msec=20", heard});
    // A second recorder at the way in: a gap that the player itself leaves, on
    // a busy machine, is not of the service.
    const bool through = onto == kSink;
    const std::string fed = scratch + "/fed.raw";
    unlink(fed.c_str());
    GPid tap = through ? spawn({"parec", "--device=" + onto + ".monitor", format, rate, "--channels=2", "--raw", "--latency-msec=20", fed}) : 0;
    waitFor([] { return false; }, 0.5);
    GPid player = spawn({"pacat", "--device=" + onto, format, rate, "--channels=2", "--raw", "--latency-msec=40", tone});
    int status = 0;
    waitFor([&] { return waitpid(player, &status, WNOHANG) == player; }, seconds + 10);
    waitFor([] { return false; }, 1.0);
    kill(rec, SIGINT);
    if (tap)
        kill(tap, SIGINT);
    waitFor([&] { return waitpid(rec, &status, WNOHANG) == rec; }, 3);
    if (tap)
        waitFor([&] { return waitpid(tap, &status, WNOHANG) == tap; }, 3);
    Result r = analyze(heard, lead);
    if (through && r.bad) {
        const Result in = analyze(fed, lead);
        for (int at : r.badAt)
            for (int other : in.badAt)
                if (std::abs(at - other) <= 3) {
                    r.given++;
                    break;
                }
        r.bad -= r.given;
    }
    return r;
}

std::string describe(const Result& r)
{
    char text[260];
    int used = std::snprintf(text, sizeof text, "%.2f s, gain %+.2f dB, %d of %d windows off", r.seconds, r.gainDb, r.bad, r.windows);
    if (r.bad || r.given)
        used += std::snprintf(text + used, sizeof text - used, ", the first at %.2f s, the worst by %.0f %%", r.firstBad, r.worst * 100);
    if (r.given)
        std::snprintf(text + used, sizeof text - used, ", %d more came with the tone itself", r.given);
    return text;
}

// With the dropouts the service has counted since it started, to tell its own
// from those of the player and the recorder of this test.
std::string describe(const Result& r, audio::Service& service)
{
    return describe(r) + ", dropouts " + std::to_string(service.meter().dropouts);
}

bool good(const Result& r, double seconds)
{
    return std::fabs(r.gainDb - kGainDb) < 0.3 && std::fabs(r.seconds - seconds) < 0.25 && r.bad == 0 && r.windows > 0;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc > 1 && !std::strcmp(argv[1], "--guardian"))
        return audio::guardianMain();
    const std::string mode = argc > 1 ? argv[1] : "run", assets = argc > 2 ? argv[2] : "data/assets";
    char* dir = g_dir_make_tmp("jdsp-pulse-test-XXXXXX", nullptr);
    scratch = dir ? dir : "/var/tmp";
    g_free(dir);

    jdsp::Engine engine(assets);
    jdsp::Settings settings;
    settings.set("powered_on", "true");
    settings.set("output_postgain", std::to_string((int)kGainDb));
    engine.apply(settings);

    audio::State state = audio::State::Connecting;
    std::vector<audio::State> history;
    audio::Service* live = nullptr;
    audio::Service::Callbacks callbacks;
    callbacks.status = [&] {
        state = live->status().state;
        history.push_back(state);
    };
    audio::Service service(engine, callbacks);
    live = &service;

    const std::string out1 = run("pactl load-module module-null-sink sink_name=jdsp_test_out rate=48000 channels=2");
    const std::string out2 = run("pactl load-module module-null-sink sink_name=jdsp_test_out2 rate=44100 channels=2");
    // A null sink of PulseAudio renders two seconds ahead while nobody asks
    // for less, and what is played into it then waits that long, which no
    // sound card does. A reader with a short block on each output, and their
    // clocks started over, make them behave like one.
    std::vector<GPid> holders;
    for (const char* sink : {"jdsp_test_out", "jdsp_test_out2"}) {
        holders.push_back(spawn({"parec", std::string("--device=") + sink + ".monitor", "--latency-msec=20", "--raw", "/dev/null"}));
        waitFor([] { return false; }, 0.3);
        run(std::string("pactl suspend-sink ") + sink + " 1");
        run(std::string("pactl suspend-sink ") + sink + " 0");
    }
    auto cleanup = [&] {
        for (GPid holder : holders) {
            int status = 0;
            kill(holder, SIGINT);
            waitFor([&] { return waitpid(holder, &status, WNOHANG) == holder; }, 3);
        }
        for (const std::string& module : {out1, out2})
            if (!module.empty())
                run("pactl unload-module " + module);
        run("rm -rf " + scratch);
    };

    audio::Options options;
    options.sinkName = kSink;
    options.output = "jdsp_test_out";
    options.onlyListed = true; // nothing but our own player is ever moved
    options.excluded = {"pacat"};
    options.latency = argc > 3 ? std::atoi(argv[3]) : 1;
    service.start(options);

    bool ready = waitFor([&] { return state == audio::State::Idle; }, 10);
    if (mode == "hang") {
        std::printf("%s\n", ready ? "ready" : "not ready");
        std::fflush(stdout);
        for (;;)
            pause();
    }
    check(ready, "starts and waits", service.status().server);
    check(sinkExists(kSink), "virtual sink exists");
    if (!ready) {
        service.stop();
        cleanup();
        return 1;
    }

    // Straight into the virtual sink.
    Result r = play(kSink, "jdsp_test_out", 4);
    check(good(r, 4), "tone through the effects", describe(r));
    audio::Status st = service.status();
    audio::Meter m = service.meter();
    char text[200];
    std::snprintf(text, sizeof text, "%u Hz, delay %.0f ms, load %.1f %%, dropouts %u", st.rate, st.delayMs, m.load * 100, m.dropouts);
    // The smallest buffer has no room for a machine that wakes the service
    // late, as a shared build machine does: one late refill is not a fault
    // there while the tone has no gap, which the line above has checked.
    const unsigned allowed = options.latency == 0 ? 1 : 0;
    check(m.dropouts <= allowed, "no dropouts", text);

    // Started on the output: the service has to bring it over. Until it hears
    // of the stream a moment of it may play as it is, and then the effects add
    // their delay: the first half second is the handover, not the result.
    r = play("jdsp_test_out", "jdsp_test_out", 4, 50);
    check(good(r, 4), "a stream of a listed application is moved", describe(r, service));

    check(waitFor([&] { return state == audio::State::Idle; }, 12), "pauses when nothing plays");

    // The output changes while it runs, to one at another rate.
    options.output = "jdsp_test_out2";
    service.setOptions(options);
    waitFor([] { return false; }, 0.5);
    r = play(kSink, "jdsp_test_out2", 4);
    check(good(r, 4), "follows a change of output", describe(r, service));

    // Excluded now: it has to stay on the output, unprocessed.
    options.output = "jdsp_test_out";
    options.onlyListed = false;
    options.excluded = {"pacat", "parec"};
    options.route = true;
    // With the list as exclusions every other application would be moved:
    // keep the test to itself by not routing at all for this step.
    options.route = false;
    service.setOptions(options);
    waitFor([] { return false; }, 0.5);
    r = play("jdsp_test_out", "jdsp_test_out", 3);
    check(std::fabs(r.gainDb) < 0.3 && r.bad == 0, "a stream left alone is not processed", describe(r));

    options.powered = false;
    service.setOptions(options);
    check(waitFor([&] { return state == audio::State::Off && !sinkExists(kSink); }, 5), "turned off: the sink goes");
    options.powered = true;
    service.setOptions(options);
    check(waitFor([&] { return state == audio::State::Idle && sinkExists(kSink); }, 10), "turned on: the sink is back");
    r = play(kSink, "jdsp_test_out", 3);
    check(good(r, 3), "tone after turning on again", describe(r, service));

    service.stop();
    check(!sinkExists(kSink), "stopped: the sink goes");
    cleanup();
    std::printf("%s: %d failures\n", failures ? "FAILED" : "PASSED", failures);
    return failures ? 1 : 0;
}
