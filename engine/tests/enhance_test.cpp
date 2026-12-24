// Offline checks of the bass and clarity enhancers against the documented
// response of each mode, measured with sine tones after the fade-in.
#include "Engine.h"
#include "Enhance.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

using namespace jdsp;
using Samples = std::vector<float>;
using Cplx = std::complex<double>;

static const double kPi = 3.14159265358979323846;
static int failures = 0;

static void check(bool ok, const std::string& what, double got, const std::string& expected)
{
    std::printf("%s %-58s %10.4f  (%s)\n", ok ? "ok  " : "FAIL", what.c_str(), got, expected.c_str());
    std::fflush(stdout);
    if (!ok)
        failures++;
}

static double toDb(double gain) { return 20 * std::log10(gain); }
static double settingFor(double g) { return toDb(1 + g); } // the documents give the gain that is added

struct Setup {
    BassSettings bass;
    ClaritySettings clarity;
};

static Setup bassOf(int mode, double g, double frequency = 60)
{
    Setup s;
    s.bass = {true, mode, frequency, settingFor(g)};
    return s;
}

static Setup clarityOf(int mode, double g)
{
    Setup s;
    s.clarity = {true, mode, settingFor(g)};
    return s;
}

static const char* const kBassNames[] = {"velvet", "granite", "abyss"};
static const char* const kClarityNames[] = {"edge", "breeze", "prism"};

static Setup modeAt(int index, double g) { return index < 3 ? bassOf(index, g) : clarityOf(index - 3, g); }
static std::string nameOf(int index) { return index < 3 ? kBassNames[index] : kClarityNames[index - 3]; }

static void set(Enhancer& e, const Setup& s)
{
    e.setBass(s.bass);
    e.setClarity(s.clarity);
}

static void feed(Enhancer& e, Samples& v, size_t from, size_t to, unsigned block = 480)
{
    for (size_t i = from; i < to; i += block)
        e.process(&v[i * 2], (unsigned)std::min<size_t>(block, to - i));
}

static Samples tone(double f, double seconds, double level, double rate, double right = 1)
{
    Samples v((size_t)(seconds * rate) * 2);
    for (size_t i = 0; i < v.size() / 2; i++) {
        double x = level * std::sin(2 * kPi * f * (double)i / rate);
        v[i * 2] = (float)x;
        v[i * 2 + 1] = (float)(x * right);
    }
    return v;
}

static Samples noise(double seconds, double level, double rate)
{
    Samples v((size_t)(seconds * rate) * 2);
    unsigned seed = 1;
    for (float& x : v) {
        seed = seed * 1664525u + 1013904223u;
        x = (float)(level * ((double)seed / 2147483648.0 - 1));
    }
    return v;
}

// Amplitude of one frequency over the last half second.
static double amplitude(const Samples& v, double f, double rate, int channel = 0)
{
    size_t n = (size_t)(rate / 2), start = v.size() / 2 - n;
    Cplx sum = 0;
    for (size_t i = 0; i < n; i++) {
        double w = 0.5 - 0.5 * std::cos(2 * kPi * (double)i / (double)n);
        sum += (double)v[(start + i) * 2 + channel] * w * std::polar(1.0, -2 * kPi * f * (double)i / rate);
    }
    return 4 * std::abs(sum) / (double)n;
}

static bool finite(const Samples& v)
{
    return std::all_of(v.begin(), v.end(), [](float x) { return std::isfinite(x); });
}

static double maxAbs(const Samples& v, size_t from = 0)
{
    double m = 0;
    for (size_t i = from; i < v.size(); i++)
        m = std::max(m, (double)std::fabs(v[i]));
    return m;
}

// A low level keeps the soft clipper of the bass modes out of the measurement.
static double measure(const Setup& s, double f, double rate, double level = 0.01)
{
    Enhancer e;
    e.configure(rate);
    set(e, s);
    Samples v = tone(f, 1.8, level, rate);
    feed(e, v, 0, v.size() / 2);
    return toDb(amplitude(v, f, rate) / level);
}

struct Row {
    Setup setup;
    std::string name;
    std::vector<double> expected;
};

static void table(const std::vector<double>& at, const std::vector<Row>& rows, double rate, double tolerance)
{
    for (auto& row : rows) {
        double worst = 0;
        std::string line;
        for (size_t i = 0; i < at.size(); i++) {
            double got = measure(row.setup, at[i], rate);
            worst = std::max(worst, std::fabs(got - row.expected[i]));
            char text[64];
            std::snprintf(text, sizeof text, " %g:%.1f/%.1f", at[i], got, row.expected[i]);
            line += text;
        }
        check(worst <= tolerance, row.name + ", " + std::to_string((int)rate) + ", worst error", worst,
              "<= " + std::to_string(tolerance).substr(0, 4) + " dB");
        std::printf("       Hz:got/expected%s\n", line.c_str());
    }
}

// ---- The transfer functions of the description, for settings and rates that
// its tables do not list ----

static Cplx delay(double f, double rate, double frames = 1) { return std::polar(1.0, -2 * kPi * f / rate * frames); }

static Cplx lowPass2(double f, double fc, double q, double rate)
{
    double w = 2 * kPi * fc / rate, a = std::sin(w) / (2 * q);
    Cplx z = delay(f, rate);
    return (1 - std::cos(w)) / 2 * (1.0 + z) * (1.0 + z) / ((1 + a) - 2 * std::cos(w) * z + (1 - a) * z * z);
}

static Cplx peak(double f, double fc, double octaves, double gain, double rate)
{
    double w = 2 * kPi * fc / rate, A = std::sqrt(gain);
    double a = std::sin(w) * std::sinh(std::log(2.0) / 2 * octaves * w / std::sin(w));
    Cplx z = delay(f, rate);
    return ((1 + a * A) - 2 * std::cos(w) * z + (1 - a * A) * z * z)
         / ((1 + a / A) - 2 * std::cos(w) * z + (1 - a / A) * z * z);
}

static double formula(int index, double g, double f, double rate, double fc = 60)
{
    Cplx z = delay(f, rate), h = 1;
    if (index == 0) {
        double r = std::exp(-2 * kPi * 18 / rate);
        h = 1.0 + g * r * (1.0 - z) / (1.0 - r * z) * lowPass2(f, fc, 0.53, rate);
    } else if (index == 2) {
        h = 0.5 + 0.6 * lowPass2(f, 380, 0.6, rate)
                * (peak(f, 44, 0.75, 2.5 * g, rate) * peak(f, 80, 0.2, 2.5 * g / 8, rate) - 1.0);
    } else if (index == 3) {
        double t = std::tan(kPi * (rate / 2 - 1000) / rate);
        h = ((1 + g) - g * z) * (t + z) / (1 + t);
    } else if (index == 4) {
        double w = 2 * kPi * 8250 / rate, A = std::sqrt(1 + g), c = std::cos(w), q = std::sqrt(2 * A) * std::sin(w);
        h = A * ((A + 1) + (A - 1) * c + q - 2 * ((A - 1) + (A + 1) * c) * z + ((A + 1) + (A - 1) * c - q) * z * z)
          / ((A + 1) - (A - 1) * c + q + 2 * ((A - 1) - (A + 1) * c) * z + ((A + 1) - (A - 1) * c - q) * z * z);
    } else if (index == 5) {
        auto low = [&](double corner) {
            double t = std::tan(kPi * corner / rate), p = (1 - t) / (1 + t);
            return t / (1 + t) * (1.0 + z) / (1.0 - p * z);
        };
        Cplx l120 = low(120), l1200 = low(1200), h120 = 1.0 - l120, h1200 = 1.0 - l1200;
        h = 1.2 * (1 + g) * h1200 * h1200 * h1200
          + (1 + g) * delay(f, rate, std::floor(rate / 400)) * l1200 * l1200 * l1200 * h120 * h120 * h120
          + delay(f, rate, std::floor(rate / 200)) * l120;
    }
    return toDb(std::abs(h));
}

static void testTables()
{
    // At 44.1 kHz the low corners give the same numbers. Granite is
    // designed in Hz, so it keeps the response of 48 kHz.
    for (double rate : {48000.0, 44100.0}) {
        table({20, 30, 45, 60, 80, 100, 120, 200, 300, 1000, 8000, 16000}, {
            {bassOf(0, 0.5), "natural bass 60 Hz g 0.5", {2.5, 2.5, 1.7, 0.8, 0.0, -0.3, -0.4, -0.3, -0.2, 0, 0, 0}},
            {bassOf(0, 2), "natural bass 60 Hz g 2", {7.5, 7.5, 6.2, 4.2, 1.6, -0.3, -1.2, -1.2, -0.6, -0.1, 0, 0}},
            {bassOf(0, 5), "natural bass 60 Hz g 5", {12.9, 13.1, 11.7, 9.5, 6.2, 2.9, 0.1, -2.9, -1.6, -0.2, 0, 0}},
            {bassOf(0, 2, 40), "natural bass 40 Hz g 2", {6.9, 6.1, 3.4, 0.9, -0.9, -1.3, -1.3, -0.6, -0.3, 0, 0, 0}},
            {bassOf(0, 2, 100), "natural bass 100 Hz g 2", {7.6, 8.3, 8.1, 7.2, 5.7, 3.9, 2.2, -1.4, -1.4, -0.2, 0, 0}},
            {bassOf(0, 2, 15), "natural bass 15 Hz g 2", {2.5, 0.1, -0.8, -0.7, -0.5, -0.3, -0.2, -0.1, 0, 0, 0, 0}},
        }, rate, 0.2);
        table({20, 30, 45, 60, 80, 100, 120, 200, 300, 1000, 4000, 8000}, {
            {bassOf(1, 0.5), "pure bass+ 60 Hz g 0.5", {-5.3, -5.4, -7.3, -10.2, -14.8, -18.1, -18.0, -13.1, -10.4, -3.7, -2.4, -2.4}},
            {bassOf(1, 2), "pure bass+ 60 Hz g 2", {3.9, 4.1, 2.5, 0.1, -3.9, -8.4, -13.9, -16.2, -10.5, -3.7, -2.4, -2.4}},
            {bassOf(1, 5), "pure bass+ 60 Hz g 5", {11.2, 11.4, 10.1, 8.0, 4.8, 1.5, -1.8, -11.7, -9.7, -3.7, -2.4, -2.4}},
            {bassOf(1, 2, 100), "pure bass+ 100 Hz g 2", {4.3, 5.1, 4.9, 3.9, 2.0, -0.4, -3.0, -14.7, -10.9, -3.6, -2.4, -2.4}},
        }, rate, 1.0);
        table({20, 30, 45, 60, 80, 100, 120, 200, 300, 500, 1000}, {
            {bassOf(2, 0.5), "abyss g 0.5", {-5.9, -5.5, -4.5, -8.0, -15.6, -5.7, -5.2, -5.3, -5.6, -5.9, -6.0}},
            {bassOf(2, 1), "abyss g 1", {-5.0, -2.7, 2.5, -3.9, -17.5, -6.0, -5.9, -6.2, -6.2, -6.1, -6.0}},
            {bassOf(2, 2), "abyss g 2", {-3.8, 0.0, 8.9, -0.2, -10.1, -6.1, -6.6, -7.2, -6.9, -6.3, -6.1}},
            {bassOf(2, 5), "abyss g 5", {-1.6, 3.6, 17.0, 4.5, 3.0, -4.2, -6.3, -8.9, -8.3, -6.7, -6.1}},
        }, rate, 0.2);
    }
    table({16000, 20000}, {{bassOf(1, 2), "pure bass+ top", {-2.3, -5.1}}}, 48000, 0.5);
    table({16000, 20000}, {{bassOf(1, 2), "pure bass+ top", {-2.5, -9}}}, 44100, 1.0);

    table({300, 1000, 2000, 4000, 8000, 12000, 16000, 20000}, {
        {clarityOf(0, 0), "clarity natural g 0", {0, 0, 0, -0.1, -0.3, -0.5, -0.8, -1.1}},
        {clarityOf(0, 0.5), "clarity natural g 0.5", {0, 0.1, 0.2, 0.7, 2.2, 3.4, 4.3, 4.7}},
        {clarityOf(0, 1), "clarity natural g 1", {0, 0.1, 0.5, 1.8, 4.5, 6.5, 7.6, 8.2}},
        {clarityOf(0, 2), "clarity natural g 2", {0, 0.4, 1.5, 4.1, 8.2, 10.6, 12.0, 12.6}},
        {clarityOf(0, 4.5), "clarity natural g 4.5", {0.2, 1.5, 4.3, 8.8, 13.8, 16.5, 17.9, 18.6}},
    }, 48000, 0.2);
    // Higher rates keep the sound of 48 kHz on purpose.
    table({300, 1000, 2000, 4000, 8000, 12000, 16000, 20000}, {
        {clarityOf(0, 2), "clarity natural g 2", {0, 0.4, 1.5, 4.1, 8.2, 10.6, 12.0, 12.6}},
    }, 96000, 0.2);
    table({1000, 2000, 4000, 8000, 8250, 12000, 16000, 20000}, {
        {clarityOf(1, 0), "breeze g 0", {0, 0, 0, 0, 0, 0, 0, 0}},
        {clarityOf(1, 0.5), "breeze g 0.5", {0, 0, 0.1, 1.6, 1.8, 3.1, 3.5, 3.5}},
        {clarityOf(1, 1), "breeze g 1", {0, 0, 0.2, 2.8, 3.0, 5.3, 5.9, 6.0}},
        {clarityOf(1, 2), "breeze g 2", {0, 0, 0.4, 4.4, 4.8, 8.3, 9.4, 9.5}},
        {clarityOf(1, 4.5), "breeze g 4.5", {0, 0.1, 0.8, 7.0, 7.4, 12.6, 14.5, 14.8}},
    }, 48000, 0.2);
    table({30, 60, 120, 200, 300, 500, 1000, 2000, 4000, 8000, 16000}, {
        {clarityOf(2, 0), "prism g 0", {-0.3, -1.0, -2.0, -0.1, 0.8, -4.0, -5.8, -3.2, 0.3, 1.3, 1.6}},
        {clarityOf(2, 0.5), "prism g 0.5", {-0.3, -1.0, -1.1, 2.1, 3.3, 0.1, -1.7, 0.5, 3.9, 4.8, 5.1}},
        {clarityOf(2, 1), "prism g 1", {-0.3, -1.0, 0.0, 3.9, 5.2, 2.9, 1.1, 3.1, 6.4, 7.3, 7.6}},
        {clarityOf(2, 2), "prism g 2", {-0.3, -0.9, 2.1, 6.7, 8.1, 6.7, 4.9, 6.8, 10.0, 10.9, 11.1}},
        {clarityOf(2, 4.5), "prism g 4.5", {-0.3, -0.3, 6.2, 11.3, 12.8, 12.3, 10.5, 12.1, 15.3, 16.1, 16.4}},
    }, 48000, 0.2);
}

static void testFormulas()
{
    const std::vector<double> at = {20, 44, 80, 120, 300, 700, 1130, 3000, 8000, 15000};
    for (double rate : {48000.0, 44100.0, 96000.0})
        for (int index : {0, 2, 3, 4, 5}) {
            if (index == 3 && rate > 50000)
                continue; // departs from the description there; see the table at 96 kHz
            const double g = index < 3 ? 9 : 2; // 9: the 20 dB at the end of the slider
            double worst = 0;
            for (double f : at) {
                double want = formula(index, g, f, rate);
                // In the notches a small error is many dB: compare amplitudes.
                double error = std::fabs(std::pow(10, measure(modeAt(index, g), f, rate) / 20) - std::pow(10, want / 20));
                worst = std::max(worst, error / std::max(1.0, std::pow(10, want / 20)));
            }
            check(worst < 0.005, nameOf(index) + " against its formula, " + std::to_string((int)rate), worst, "< 0.005");
        }
}

static void testDistortion()
{
    const double rate = 48000;
    struct { double level, g, h1, h3, h5; } rows[] = {{0.25, 5, 0.89, 0, 0}, {0.5, 2, 0.95, 0, 0}, {0.5, 5, 1.63, -26, -40}};
    for (auto& row : rows) {
        Enhancer e;
        e.configure(rate);
        set(e, bassOf(0, row.g));
        Samples v = tone(50, 2, row.level, rate);
        feed(e, v, 0, v.size() / 2);
        double h1 = amplitude(v, 50, rate), h2 = amplitude(v, 100, rate), h3 = amplitude(v, 150, rate), h5 = amplitude(v, 250, rate);
        check(std::fabs(h1 - row.h1) < 0.01, "natural bass, loud 50 Hz, fundamental", h1, std::to_string(row.h1).substr(0, 4));
        check(h2 / h1 < 1e-4, "  second harmonic", toDb(h2 / h1 + 1e-12), "none");
        if (row.h3 < 0) {
            check(std::fabs(toDb(h3 / h1) - row.h3) < 1, "  third harmonic", toDb(h3 / h1), std::to_string((int)row.h3) + " dB");
            check(std::fabs(toDb(h5 / h1) - row.h5) < 1, "  fifth harmonic", toDb(h5 / h1), std::to_string((int)row.h5) + " dB");
        } else {
            check(h3 / h1 < 1e-3, "  third harmonic", toDb(h3 / h1 + 1e-12), "none");
        }
    }
}

static void testTransparency()
{
    Enhancer e;
    Samples in = noise(0.5, 1, 48000), v = in;
    set(e, Setup());
    check(!e.active(), "off, active", e.active(), "0");
    feed(e, v, 0, v.size() / 2);
    check(v == in, "off is bit exact", v == in, "1");
    // Also after having been on.
    for (int index = 0; index < 6; index++) {
        set(e, modeAt(index, 2));
        v = in;
        feed(e, v, 0, v.size() / 2);
        bool changes = v != in;
        set(e, Setup());
        v = in;
        feed(e, v, 0, 1920);
        bool idle = !e.active();
        v = in;
        feed(e, v, 0, v.size() / 2);
        check(changes && idle && v == in, nameOf(index) + " turned off, bit exact after 40 ms", v == in, "1");
    }
    Setup unknown;
    unknown.bass = {true, 7, 60, 6};
    unknown.clarity = {true, -1, 6};
    set(e, unknown);
    v = in;
    feed(e, v, 0, v.size() / 2);
    check(v == in, "unknown modes leave the sound alone", v == in, "1");
}

static void testExtremes()
{
    const double huge = 1e300, nan = std::nan("");
    for (double rate : {8000.0, 44100.0, 48000.0, 192000.0, 384000.0}) {
        bool clean = true, quiet = true;
        double top = 0;
        for (int mode = 0; mode < 3; mode++)
            for (double gain : {-huge, 0.0, 20.0, huge, nan})
                for (double frequency : {-huge, 15.0, 150.0, huge, nan})
                    for (int source = 0; source < 3; source++) {
                        if (rate > 50000 && (frequency > 150 || gain > 20))
                            continue; // clamped the same at every rate
                        Enhancer e;
                        e.configure(rate);
                        e.setBass({true, mode, frequency, gain});
                        e.setClarity({true, mode, gain});
                        Samples v = source == 0 ? Samples((size_t)rate / 5 * 2, 0.0f)
                                  : source == 1 ? Samples((size_t)rate / 5 * 2, 1.0f) : noise(0.2, 1, rate);
                        feed(e, v, 0, v.size() / 2);
                        clean = clean && finite(v);
                        quiet = quiet && (source != 0 || maxAbs(v) == 0);
                        top = std::max(top, maxAbs(v));
                    }
        check(clean && quiet && top < 200, "extremes at " + std::to_string((int)rate) + ", peak", top, "finite; silence stays silent");
    }
    // Added bass has no DC: a constant comes back as it was.
    for (int index : {0, 3, 4}) {
        Enhancer e;
        set(e, modeAt(index, 5));
        Samples v(48000 * 2 * 2, 0.25f);
        feed(e, v, 0, v.size() / 2);
        check(std::fabs(v.back() - 0.25) < 1e-4, nameOf(index) + ", constant input", v.back(), "0.25");
    }
    // The tail after a sound has to end in true zeros, not in denormals.
    for (int index = 0; index < 6; index++) {
        Enhancer e;
        set(e, modeAt(index, 5));
        Samples v = noise(6, 1, 48000);
        std::fill(v.begin() + 96000 * 2, v.end(), 0.0f);
        feed(e, v, 0, v.size() / 2);
        check(maxAbs(v, v.size() - 9600) == 0, nameOf(index) + ", tail 4 s later", maxAbs(v, v.size() - 9600), "0");
    }
}

// Largest step between frames, and largest change of that step, which a corner
// or a jump in the waveform raises long before it is audible.
struct Motion {
    double slope = 0, bend = 0, level = 0;
};

static Motion motion(const Samples& v, size_t from, size_t to)
{
    Motion m;
    for (size_t i = std::max<size_t>(from, 2); i < to; i++) {
        double a = v[i * 2], b = v[i * 2 - 2], c = v[i * 2 - 4];
        m.slope = std::max(m.slope, std::fabs(a - b));
        m.bend = std::max(m.bend, std::fabs(a - 2 * b + c));
        m.level = std::max(m.level, std::fabs(a));
    }
    return m;
}

static void change(const std::string& name, const Setup& before, const Setup& after, double f, double rate)
{
    const size_t second = (size_t)rate, at = second * 2 + 123;
    Enhancer e;
    e.configure(rate);
    set(e, before);
    Samples v = tone(f, 4, 0.03, rate);
    Motion dry = motion(v, 0, second);
    feed(e, v, 0, at);
    set(e, after);
    feed(e, v, at, v.size() / 2);
    Motion a = motion(v, second + second / 2, at), b = motion(v, second * 3 + second / 2, second * 4);
    Motion during = motion(v, at - 2, second * 3 + second / 2);
    // Only switching an effect or its mode passes through the dry sound.
    if (before.bass.on == after.bass.on && before.clarity.on == after.clarity.on
        && before.bass.mode == after.bass.mode && before.clarity.mode == after.clarity.mode)
        dry = Motion();
    double slope = std::max({a.slope, b.slope, dry.slope}), bend = std::max({a.bend, b.bend, dry.bend});
    double level = std::max({a.level, b.level, dry.level});
    double slopeRatio = during.slope / slope, extra = (during.bend - bend) / level;
    check(slopeRatio < 1.25 && extra < 1e-3, name, slopeRatio, "slope < 1.25 of steady, bend " + std::to_string(extra) + " < 0.001");
}

static void testClicks()
{
    for (double rate : {48000.0, 44100.0}) {
        for (double f : {50.0, 1000.0}) {
            const std::string where = " (" + std::to_string((int)f) + " Hz, " + std::to_string((int)rate) + ")";
            for (int index = 0; index < 6; index++) {
                const double high = index < 3 ? 9 : 4.5;
                change(nameOf(index) + " gain up" + where, modeAt(index, 0.5), modeAt(index, high), f, rate);
                change(nameOf(index) + " gain down" + where, modeAt(index, high), modeAt(index, 0), f, rate);
                change(nameOf(index) + " on" + where, Setup(), modeAt(index, high), f, rate);
                change(nameOf(index) + " off" + where, modeAt(index, high), Setup(), f, rate);
                const int next = index / 3 * 3 + (index + 1) % 3;
                change(nameOf(index) + " to " + nameOf(next) + where, modeAt(index, 2), modeAt(next, 2), f, rate);
            }
            for (int mode : {0, 1}) {
                change(std::string(kBassNames[mode]) + " 15 to 150 Hz" + where, bassOf(mode, 9, 15), bassOf(mode, 9, 150), f, rate);
                change(std::string(kBassNames[mode]) + " 150 to 15 Hz" + where, bassOf(mode, 9, 150), bassOf(mode, 9, 15), f, rate);
            }
        }
    }
    // A slider dragged and modes flicked through during noise.
    Enhancer e;
    Samples v = noise(4, 0.5, 48000);
    for (size_t i = 0; i < v.size() / 2; i += 480) {
        const int n = (int)(i / 480);
        Setup s = bassOf(n / 7 % 3, n % 10, 15 + n * 13 % 136);
        s.clarity = {n % 11 != 0, n / 5 % 3, (double)(n * 7 % 16)};
        s.bass.on = n % 13 != 0;
        set(e, s);
        feed(e, v, i, i + 480);
    }
    check(finite(v) && maxAbs(v) < 40, "everything moving at once, peak", maxAbs(v), "< 40");
}

static void testIndependence()
{
    for (int index = 0; index < 6; index++) {
        Enhancer a, b;
        set(a, modeAt(index, 4));
        set(b, modeAt(index, 4));
        Samples left = noise(1.5, 0.8, 48000), both = left;
        for (size_t i = 0; i < left.size(); i += 2)
            left[i + 1] = 0;
        feed(a, left, 0, left.size() / 2);
        feed(b, both, 0, both.size() / 2);
        double leak = 0, difference = 0;
        for (size_t i = 0; i < left.size(); i += 2) {
            leak = std::max(leak, (double)std::fabs(left[i + 1]));
            difference = std::max(difference, (double)std::fabs(left[i] - both[i]));
        }
        check(leak == 0 && difference == 0, nameOf(index) + ", leak between channels", leak + difference, "0");
    }
    // The result does not depend on the size of the block, fades included.
    for (int index = 0; index < 6; index++) {
        double worst = 0;
        Samples reference;
        for (unsigned block : {480u, 1u, 64u, 441u, 4096u}) {
            Enhancer e;
            Samples v = noise(1.5, 0.3, 48000);
            const size_t half = 4096 * 5;
            set(e, modeAt(index, 1));
            feed(e, v, 0, half, block);
            set(e, modeAt(index / 3 * 3 + (index + 1) % 3, 3));
            feed(e, v, half, v.size() / 2, block);
            if (reference.empty())
                reference = v;
            for (size_t i = 0; i < v.size(); i++)
                worst = std::max(worst, (double)std::fabs(v[i] - reference[i]));
        }
        check(worst < 1e-4, nameOf(index) + ", difference between block sizes", worst, "< 0.0001");
    }
}

static void testReset()
{
    for (int index = 0; index < 6; index++) {
        Enhancer used, fresh;
        set(used, modeAt(index, 4));
        set(fresh, modeAt(index, 4));
        Samples junk = noise(1.3, 1, 48000), a = tone(100, 1.5, 0.1, 48000), b = a;
        feed(used, junk, 0, junk.size() / 2);
        used.reset();
        feed(used, a, 0, a.size() / 2);
        feed(fresh, b, 0, b.size() / 2);
        check(a == b, nameOf(index) + ", as new after a reset", a == b, "1");
        // Another rate is a new start as well.
        used.configure(44100);
        fresh = Enhancer();
        fresh.configure(44100);
        set(fresh, modeAt(index, 4));
        a = b = tone(100, 1.5, 0.1, 44100);
        feed(used, a, 0, a.size() / 2);
        feed(fresh, b, 0, b.size() / 2);
        check(a == b, "  and after a change of rate", a == b, "1");
    }
    // The added bass takes a second to come in.
    Enhancer e;
    set(e, bassOf(0, 5));
    Samples v = tone(30, 1.5, 0.01, 48000);
    feed(e, v, 0, v.size() / 2);
    double early = 0, late = 0;
    for (size_t i = 0; i < 4800; i++)
        early = std::max(early, (double)std::fabs(v[i * 2]));
    for (size_t i = v.size() / 2 - 4800; i < v.size() / 2; i++)
        late = std::max(late, (double)std::fabs(v[i * 2]));
    check(early < 0.017 && late > 0.04, "bass fades in, first 0.1 s against the end", early / late, "< 0.4");
}

static Settings engineSettings(const Setup& s)
{
    Settings t;
    t.set("limiter_threshold", "-0.1");
    t.set("magma_enable", s.bass.on ? "true" : "false");
    t.set("magma_mode", std::to_string(s.bass.mode));
    t.set("magma_freq", std::to_string(s.bass.frequency));
    t.set("magma_gain", std::to_string(s.bass.gainDb));
    t.set("clarity_enable", s.clarity.on ? "true" : "false");
    t.set("clarity_mode", std::to_string(s.clarity.mode));
    t.set("clarity_gain", std::to_string(s.clarity.gainDb));
    return t;
}

static void feed(Engine& e, Samples& v, unsigned block = 480)
{
    for (size_t i = 0; i + block <= v.size() / 2; i += block)
        e.process(&v[i * 2], block);
}

static void testEngine()
{
    for (double rate : {48000.0, 44100.0})
        for (int index = 0; index < 6; index++) {
            const double f = index < 3 ? 44 : 8000;
            Engine e("");
            e.apply(engineSettings(modeAt(index, 2)));
            e.configure(rate, 480);
            Samples v = tone(f, 2.4, 0.01, rate);
            feed(e, v);
            v.resize((size_t)(2.3 * rate) * 2);
            double got = toDb(amplitude(v, f, rate) / 0.01), want = measure(modeAt(index, 2), f, rate);
            check(std::fabs(got - want) < 0.05, "engine, " + nameOf(index) + ", " + std::to_string((int)rate), got,
                  std::to_string(want).substr(0, 5) + " dB");
        }
    // Both at once, then the switches.
    Setup both = bassOf(0, 2);
    both.clarity = clarityOf(1, 1).clarity;
    Settings s = engineSettings(both);
    Engine e("");
    e.configure(48000, 480);
    e.apply(s);
    Samples v = tone(8250, 2, 0.01, 48000);
    feed(e, v);
    double g = toDb(amplitude(v, 8250, 48000) / 0.01);
    check(std::fabs(g - 3) < 0.1, "engine, bass and clarity, 8250 Hz", g, "3 dB");
    s.set("powered_on", "false");
    e.apply(s);
    v = tone(30, 0.5, 0.01, 48000);
    feed(e, v);
    Samples in = v = tone(30, 0.5, 0.01, 48000);
    feed(e, v);
    check(v == in, "engine, powered off is bit exact", v == in, "1");
    s.set("powered_on", "true");
    e.apply(s);
    v = tone(30, 2, 0.01, 48000);
    feed(e, v);
    g = toDb(amplitude(v, 30, 48000) / 0.01);
    double early = maxAbs(Samples(v.begin(), v.begin() + 9600));
    check(std::fabs(g - 7.5) < 0.2 && early < 0.015, "engine, powered on again, 30 Hz", g, "7.5 dB after a new fade-in");

    // Everything the effects add stays under the ceiling of the limiter.
    for (int mode = 0; mode < 3; mode++) {
        Setup loud = bassOf(mode, 9);
        loud.clarity = clarityOf(mode, 4.5).clarity;
        Engine limited("");
        limited.apply(engineSettings(loud));
        limited.configure(48000, 480);
        v = noise(2, 1, 48000);
        feed(limited, v);
        check(finite(v) && maxAbs(v) < 1 && maxAbs(v) > 0.1, "engine, all to the maximum, mode " + std::to_string(mode) + ", peak",
              maxAbs(v), "< 1");
    }
}

// Settings moving while another thread processes.
static void testThreads()
{
    Engine e("");
    e.configure(48000, 480);
    std::atomic<bool> stop{false}, clean{true};
    std::atomic<int> blocks{0};
    std::thread audio([&] {
        const Samples in = noise(0.01, 0.5, 48000);
        while (!stop) {
            Samples v = in;
            e.process(v.data(), 480);
            clean = clean && finite(v) && maxAbs(v) < 1;
            blocks++;
            std::this_thread::sleep_for(std::chrono::microseconds(500));
        }
    });
    for (int i = 0; i < 600; i++) {
        Setup s = bassOf(i / 5 % 3, i % 10, 15 + i % 136);
        s.clarity = {i % 7 != 0, i / 4 % 3, (double)(i % 16)};
        s.bass.on = i % 9 != 0;
        Settings t = engineSettings(s);
        t.set("powered_on", i % 50 > 44 ? "false" : "true");
        if (i % 100 == 99)
            e.configure(i % 200 == 99 ? 44100 : 48000, 480);
        e.apply(t);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    stop = true;
    audio.join();
    check(clean && blocks > 0, "changes while processing, blocks", blocks, "finite, under the ceiling");
}

static double cost(Enhancer& e, const Samples& in, const std::vector<Setup>& steps)
{
    double best = 1e9;
    for (int round = 0; round < 5; round++) {
        Samples v = in;
        size_t n = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < v.size() / 2; i += 480) {
            if (steps.size() > 1)
                set(e, steps[n++ % steps.size()]);
            e.process(&v[i * 2], 480);
        }
        double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count();
        best = std::min(best, ns / ((double)v.size() / 2));
    }
    return best;
}

static void printCost()
{
    const Samples in = noise(4, 0.1, 48000);
    for (int index = 0; index < 6; index++) {
        Enhancer e;
        set(e, modeAt(index, 2));
        Samples settle = in;
        feed(e, settle, 0, settle.size() / 2);
        double steady = cost(e, in, {modeAt(index, 2)});
        double moving = cost(e, in, {modeAt(index, 2), modeAt(index, 3)});
        std::printf("     cost of %-16s %6.1f ns per frame, %6.1f while its gain moves (%.3f %% of a core at 48 kHz)\n",
                    nameOf(index).c_str(), steady, moving, steady * 48000 / 1e9 * 100);
    }
}

static void testSpace()
{
    for (int rate : {8000, 48000, 192000}) {
        Enhancer e;
        e.configure(rate);
        double previous = 0;
        for (int level = 1; level <= 3; ++level) {
            e.setSpace(false, 0, 0, 0, true, level);
            e.reset();
            Samples a(rate / 5);
            for (size_t i = 0; i < a.size(); i += 2) a[i] = 1;
            e.process(a.data(), a.size() / 2);
            check(a.back() > previous && a.back() < 0.5, "Cove opposite channel", a.back(), "increasing");
            check(std::abs(a.back() + a[a.size()-2] - 1) < 1e-6, "Cove sum", a.back(), "unity sum");
            const double ratios[] = {0.45, 0.60, 0.95};
            double ratio = a.back() / a[a.size()-2];
            check(std::abs(ratio - ratios[level - 1]) < 1e-5, "Cove bass ratio", ratio, "level target");
            previous = a.back();
        }
        e.setSpace(true, 100, 0, 100, false, 1);
        e.reset();
        Samples a(rate / 5, 0.25f);
        e.process(a.data(), a.size() / 2);
        check(a.back() == 0.25f, "Horizon mono", a.back(), "unchanged");
        a.assign(a.size(), 0);
        a[0] = 1;
        e.process(a.data(), 1);
        e.process(a.data()+2, a.size()/2-1);
        const size_t tap = 2 * size_t(rate * 0.0017 + 0.5);
        check(a[0] > 1 && a[1] < 0 && a[tap] > 0 && a[tap] == -a[tap+1], "Horizon impulse", a[tap], "side reflection");
        e.process(a.data(), 1);
        e.reset();
        a.assign(a.size(), 0);
        e.process(a.data(), a.size()/2);
        check(a == Samples(a.size()), "Space reset", a.back(), "silent");
        e.setSpace(false, 0, 0, 0, false, 1);
        e.process(a.data(), a.size()/2);
        check(!e.active(), "Space bypass", e.active(), "idle");
    }
}

int main()
{
    testSpace();
    testTables();
    testFormulas();
    testDistortion();
    testTransparency();
    testExtremes();
    testClicks();
    testIndependence();
    testReset();
    testEngine();
    testThreads();
    printCost();
    std::printf("%s: %d failures\n", failures ? "FAILED" : "PASSED", failures);
    return failures != 0;
}
