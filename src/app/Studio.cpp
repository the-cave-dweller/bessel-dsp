#include "Studio.h"
#include "Core.h"
#include "Eq.h"
#include "I18n.h"
#include "Measure.h"
#include "Paths.h"
#include <complex>
#include <gio/gio.h>
#include <iostream>
#include <memory>
#include <sstream>
#include <unistd.h>

namespace studio
{
using app::core;
using app::formatNumber;
using i18n::t;
using Complex = std::complex<double>;
constexpr double pi = 3.14159265358979323846;
constexpr int points = 193;
unsigned rate()
{
    auto r = core().status().rate;
    return r ? r : 48000;
}
unsigned block()
{
    const unsigned sizes[] = {256, 512, 2048};
    return sizes[std::clamp(int(core().app.num("latency")), 0, 2)];
}
static jdsp::Settings settings(const app::Values& values)
{
    jdsp::Settings s;
    for (auto& v : values)
        s.set(v.first, v.second);
    return s;
}
static double frequency(int i) { return 20 * std::pow(1000., i / double(points - 1)); }

Plot preview(const app::Values& values, unsigned hz, unsigned size)
{
    auto s = settings(values);
    const unsigned fs = jdsp::processingRate(hz);
    jdsp::EqPlan plan(s, size, fs);
    Plot p;
    p.label = std::to_string(fs) + " Hz";
    if (s.flag("peq_enable", false) && !plan.common.empty())
        p.label += plan.direct ? "  ·  IIR" : s.text("peq_engine") == "legacy" ? "  ·  FIR 0.1.1" : "  ·  FIR";
    else if (s.flag("geq_enable", false))
        p.label += "  ·  FIR";
    std::vector<double> at;
    for (int i = 0; i < points; i++)
        at.push_back(frequency(i));
    std::vector<double> base(points, plan.trim + s.number("output_postgain", 0));
    if (s.flag("geq_enable", false)) {
        auto nodes = eq::parseGraphic(s.text("geq_nodes"));
        std::sort(nodes.begin(), nodes.end(), [](auto a, auto b) { return a.freq < b.freq; });
        if (!nodes.empty()) {
            auto v = eq::nodesCurve(nodes, at);
            for (int i = 0; i < points; i++)
                base[i] += v[i];
        }
    }
    std::vector<double> f, g;
    if (s.flag("eq_enable", false) && eq::parseBands(s.text("eq_bands"), 15, f, g)) {
        auto v = eq::bandsQuick(f, g, at);
        for (int i = 0; i < points; i++)
            base[i] += v[i];
    }
    for (int i = 0; i < points; i++) {
        if (!plan.direct && !plan.common.empty())
            base[i] += s.number("peq_preamp", 0);
        for (auto& b : plan.common)
            base[i] += jdsp::bandResponseDb(b, at[i], s.text("peq_engine") == "legacy" ? 48000 : fs);
        for (int ch = 0; ch < 2; ch++) {
            double db = base[i];
            for (auto& b : plan.ear[ch])
                db += jdsp::bandResponseDb(b, at[i], fs);
            p.db[ch].push_back(db);
            p.peak = std::max(p.peak, db);
            p.rms += std::pow(10., db / 10.);
        }
    }
    p.rms = 10 * std::log10(std::max(1e-12, p.rms / (2 * points)));
    return p;
}
void headroom()
{
    auto& s = core().dsp;
    auto v = s.values();
    v["studio_trim"] = "0";
    const auto p = preview(v, rate(), block());
    s.set("studio_trim", std::clamp(-std::ceil((p.peak + 1) * 10.) / 10., -60., 0.));
}
bool match()
{
    auto& s = core().dsp;
    if (s.alternate().empty())
        return false;
    const auto a = preview(s.values(), rate(), block()), b = preview(s.alternate(), rate(), block());
    if (a.rms > b.rms)
        s.set("studio_trim", std::max(-60., s.num("studio_trim") + b.rms - a.rms));
    else
        s.attenuateAlternate(a.rms - b.rms);
    return true;
}
std::string summary(const std::string& key)
{
    auto& s = core().dsp;
    if (key == "layout")
        return s.get("speaker_layout") == "stereo" ? "2.0" : s.get("speaker_layout");
    if (!key.empty() && !s.flag(key))
        return {};
    if (key == "peq_enable")
        return std::to_string(jdsp::parseParametricBands(s.get("peq_bands")).size()) + "  ·  " + s.get("peq_preamp") +
               " dB";
    if (key == "geq_enable")
        return std::to_string(eq::parseGraphic(s.get("geq_nodes")).size()) + " pts";
    if (key == "eq_enable")
        return "15";
    if (key == "ear_enable") {
        jdsp::Bands l, r;
        jdsp::earBands(s.get("ear_left"), l);
        jdsp::earBands(s.get("ear_right"), r);
        return std::to_string(l.size()) + " / " + std::to_string(r.size());
    }
    for (const auto& k : {"bass_max_gain", "clarity_gain", "magma_gain", "tube_drive", "cove_level", "stereowide_mode",
                          "horizon_width", "compander_timeconstant", "bs2b_crossfeed_mode", "reverb_preset"}) {
        std::string name = k;
        if (key == name.substr(0, name.rfind('_')) + "_enable" || (key == "bass_enable" && name == "bass_max_gain"))
            return s.get(name) + (name.find("gain") != std::string::npos ? " dB" : "");
    }
    if (key.empty())
        return s.get("output_postgain") + " dB";
    if (key == "ddc_enable" || key == "convolver_enable" || key == "liveprog_enable") {
        auto path = s.get(key.substr(0, key.size() - 6) + "file");
        return path.substr(path.rfind('/') + 1);
    }
    return {};
}

bool parseEar(const std::string& input, std::string& result)
{
    jdsp::Bands b;
    if (jdsp::earBands(input, b)) {
        result = input;
        return true;
    }
    std::istringstream lines(input);
    std::string line, parsed;
    while (std::getline(lines, line)) {
        line.resize(std::min(line.size(), line.find('#')));
        std::istringstream w(line);
        std::string word, kind;
        if (!(w >> word))
            continue;
        if (word != "Filter" && word != "Filter:")
            return false;
        if (word == "Filter" && (!(w >> word) || word.back() != ':'))
            return false;
        if (!(w >> word))
            return false;
        if (word == "OFF")
            continue;
        if (word != "ON" || !(w >> kind))
            return false;
        auto a = eq::fromApo(line);
        if (a.bands.size() == 1) {
            const auto& band = a.bands.front();
            const char* names[] = {"PK", "LSC", "HSC"};
            parsed += std::string(names[band.type]) + " " + formatNumber(band.freq, 9) + " " + formatNumber(band.gain) +
                      " " + formatNumber(band.q) + "; ";
        } else {
            if (kind == "HPQ" || kind == "LPQ")
                kind.resize(2);
            if (kind != "HP" && kind != "LP" && kind != "NO" && kind != "AP" && kind != "BP")
                return false;
            std::string f, hz, q = kind == "NO" ? "30" : kind == "AP" ? "" : "0.707106781";
            if (!(w >> word >> f >> hz) || word != "Fc" || hz != "Hz")
                return false;
            if (w >> word) {
                if (word != "Q" || !(w >> q) || w >> word)
                    return false;
            }
            parsed += kind.substr(0, 2) + " " + f + " 0 " + q + "; ";
        }
    }
    if (parsed.empty() || !jdsp::earBands(parsed, b))
        return false;
    result = parsed;
    return true;
}

// The child owns a separate engine. No analysis work or allocation on the audio thread.
static void fft(std::vector<Complex>& v)
{
    const size_t n = v.size();
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t bit = n / 2;
        while (j & bit) {
            j ^= bit;
            bit /= 2;
        }
        j ^= bit;
        if (i < j)
            std::swap(v[i], v[j]);
    }
    for (size_t len = 2; len <= n; len *= 2) {
        auto step = std::polar(1., -2 * pi / len);
        for (size_t i = 0; i < n; i += len) {
            Complex w = 1;
            for (size_t j = 0; j < len / 2; j++, w *= step) {
                auto a = v[i + j], b = v[i + j + len / 2] * w;
                v[i + j] = a + b;
                v[i + j + len / 2] = a - b;
            }
        }
    }
}
static void impulse(jdsp::Settings s, unsigned fs, unsigned size)
{
    // Only the equalizer chain is linear. Exclude nonlinear effects, user code and room IR.
    for (auto& e : s.values())
        if (e.first.find("_enable") != std::string::npos && e.first != "eq_enable" && e.first != "geq_enable" &&
            e.first != "peq_enable" && e.first != "ear_enable")
            s.set(e.first, "false");
    s.set("limiter_threshold", "-0.1");
    jdsp::Engine engine("");
    engine.configure(fs, size);
    engine.apply(s);
    constexpr size_t n = 65536;
    std::vector<float> buf(size * 2, 0);
    for (unsigned i = 0; i < 16; i++)
        engine.process(buf.data(), size);
    std::vector<Complex> data[2];
    buf[0] = buf[1] = .0001f;
    for (size_t j = 0; j < n; j += size) {
        engine.process(buf.data(), size);
        for (unsigned i = 0; i < size; i++)
            for (int ch = 0; ch < 2; ch++)
                data[ch].emplace_back(buf[2 * i + ch] * 10000.);
        std::fill(buf.begin(), buf.end(), 0.f);
    }
    for (auto& v : data) {
        fft(v);
        for (int i = 0; i < points; i++) {
            auto k = std::clamp<long>(std::lround(frequency(i) * n / fs), 1, n / 2 - 1);
            std::cout << 20 * std::log10(std::max(1e-9, std::abs(v[k]))) << ' ' << std::arg(v[k]) * 180 / pi << ' '
                      << -std::arg(v[k + 1] * std::conj(v[k - 1])) * 1000 * n / (4 * pi * fs) << '\n';
        }
    }
}
int worker(bool measure)
{
    const auto priority = nice(10);
    (void)priority;
    auto s = jdsp::Settings::parse(std::string(std::istreambuf_iterator<char>(std::cin), {}));
    unsigned fs = std::clamp(s.integer("_rate", 48000), 8000, 384000);
    unsigned size = s.integer("_block", 512);
    if (size != 256 && size != 512 && size != 2048)
        return 2;
    s.set("powered_on", "true");
    if (!measure) {
        impulse(s, fs, size);
        return 0;
    }
    auto run = [&](std::string label, const jdsp::Settings& cfg) {
        auto v = app::measureProfile(cfg, paths::library(), fs, size, 256);
        std::cout << label << "  ·  " << formatNumber(v.cpu, 1) << " µs  ·  p99 " << formatNumber(v.p99, 1)
                  << " µs  ·  " << v.late << " / " << v.skipped << " / " << v.errors << "\n";
    };
    run("Σ", s);
    auto off = s;
    for (auto& e : s.values())
        if (e.first.find("_enable") != std::string::npos)
            off.set(e.first, "false");
    off.set("studio_trim", "0");
    run("∅", off);
    for (auto& e : s.values())
        if (e.first.find("_enable") != std::string::npos && e.second == "true") {
            auto one = off;
            one.set(e.first, "true");
            run(e.first.substr(0, e.first.size() - 7), one);
        }
    return 0;
}
void analyze(bool measure, Callback cb)
{
    auto s = settings(core().dsp.values());
    s.set("_rate", std::to_string(rate()));
    s.set("_block", std::to_string(block()));
    GSubprocess* proc =
        g_subprocess_new(GSubprocessFlags(G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_PIPE), nullptr,
                         "/proc/self/exe", measure ? "--studio-bench" : "--studio-curve", nullptr);
    if (!proc) {
        cb({}, t("x_studio_error"));
        return;
    }
    struct Job {
        bool bench;
        Callback done;
        std::string data;
    };
    auto* job = new Job{measure, std::move(cb), s.serialize()};
    g_subprocess_communicate_utf8_async(
        proc, job->data.c_str(), nullptr,
        [](GObject* obj, GAsyncResult* r, gpointer arg) {
            std::unique_ptr<Job> j(static_cast<Job*>(arg));
            gchar* result = nullptr;
            auto* p = G_SUBPROCESS(obj);
            const bool ok =
                g_subprocess_communicate_utf8_finish(p, r, &result, nullptr, nullptr) && g_subprocess_get_successful(p);
            std::string out = result ? result : "";
            g_free(result);
            Plot plot;
            if (!ok || out.empty()) {
                j->done({}, t("x_studio_error"));
                return;
            }
            if (!j->bench) {
                std::istringstream in(out);
                for (int ch = 0; ch < 2; ch++)
                    for (int i = 0; i < points; i++) {
                        double db, ph, gd;
                        if (!(in >> db >> ph >> gd)) {
                            j->done({}, t("x_studio_error"));
                            return;
                        }
                        plot.db[ch].push_back(db);
                        plot.phase[ch].push_back(ph);
                        plot.delay[ch].push_back(gd);
                        plot.peak = std::max(plot.peak, db);
                    }
                out.clear();
            }
            j->done(std::move(plot), out);
        },
        job);
    g_object_unref(proc);
}
}
