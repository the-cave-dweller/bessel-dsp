// Checks of the headphone correction: reading curves, fitting filters and the .vdc text.
#include "Correction.h"

#include <algorithm>
#include <chrono>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace autoeq;

static int failures = 0;

static void check(bool ok, const std::string& what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) failures++;
}

static std::string number(double x)
{
    char text[32];
    std::snprintf(text, sizeof text, "%.4f", x);
    return text;
}

static bool reads(const std::string& text, const std::vector<double>& freq, const std::vector<double>& db, const std::string& column = {})
{
    Curve c;
    if (!parseCurve(text, c, column) || c.freq.size() != freq.size() || c.db.size() != db.size()) return false;
    for (size_t i = 0; i < freq.size(); i++)
        if (std::fabs(c.freq[i] - freq[i]) > 1e-9 || std::fabs(c.db[i] - db[i]) > 1e-9) return false;
    return true;
}

static bool refuses(const std::string& text, const std::string& column = {})
{
    Curve c;
    return !parseCurve(text, c, column) && c.empty();
}

static void testParser()
{
    const std::string result = "frequency,raw,error,smoothed,error_smoothed,equalization,parametric_eq,fixed_band_eq,equalized_raw,"
                               "equalized_smoothed,target\n"
                               "20.00,-3.1,0.5,-3.2,0.4,1,1,1,-2.1,-2.2,4.5\n20.20,-3.0,,-3.1,0.4,1,1,1,-2,-2.1,4.4\n";
    check(reads(result, {20, 20.2}, {-3.1, -3}, "raw"), "AutoEq result, raw");
    check(reads(result, {20, 20.2}, {4.5, 4.4}, "Target"), "AutoEq result, target, any case");
    check(reads(result, {20, 20.2}, {-3.1, -3}), "AutoEq result, first column");
    check(reads("raw,Frequency\n1,20\n2,30\n", {20, 30}, {1, 2}, "raw"), "frequency not in the first column");
    check(reads("frequency,raw\n20,3.86\n20.2,3.89\n", {20, 20.2}, {3.86, 3.89}), "AutoEq target");
    check(refuses("frequency,raw\n20,3.86\n20.2,3.89\n", "target"), "absent column is refused");
    check(reads("Freq (Hz),SPL (dB)\n20,80\n30,81\n", {20, 30}, {80, 81}, "raw"), "raw under another name");
    check(reads("20 1\n30 2\n", {20, 30}, {1, 2}, "target"), "no header, column asked for");

    check(reads("20,1.5\n30,-2\n", {20, 30}, {1.5, -2}), "no header, commas");
    check(reads("20, 1.5\n30, -2\n", {20, 30}, {1.5, -2}), "comma and space");
    check(reads("20, 1\n30, -2\n", {20, 30}, {1, -2}), "comma and space, whole numbers");
    check(reads("20,\t1.5\n30,\t-2\n", {20, 30}, {1.5, -2}), "comma and tab");
    check(reads("20\t1.5\t90\n30\t-2\t-90\n", {20, 30}, {1.5, -2}), "tabs, with phase");
    check(reads("  20   1.5   90\n  30  -2  -90", {20, 30}, {1.5, -2}), "spaces, with phase, no last newline");
    check(reads("* Measurement data, 1/12 octave\n* Freq(Hz) SPL(dB) Phase(degrees)\n20.000 60.1 12.3\n21.5 61.2 13\n", {20, 21.5}, {60.1, 61.2}),
          "REW export");
    check(reads("# a\n; b\n\"some words, and more\"\nHz;dB\n20;1\n30;2\n", {20, 30}, {1, 2}), "comment lines");
    check(reads("\"frequency\",\"raw\",\"target\"\n\"20\",\"1\",\"3\"\n\"30\",\"2\",\"4\"\n", {20, 30}, {3, 4}, "target"), "quoted cells");
    check(reads("\"20,5\",\"-3,2\"\n\"30,5\",\"1,5\"\n", {20.5, 30.5}, {-3.2, 1.5}), "quoted cells, decimal commas");
    check(reads("20,5;-3,2\n30;1\n", {20.5, 30}, {-3.2, 1}), "semicolons, decimal commas");
    check(reads("1.020,5;-3,2\n2.030,5;1\n", {1020.5, 2030.5}, {-3.2, 1}), "semicolons, grouped thousands");
    check(reads("20,5 -3,2\n30,5\t1,25\n", {20.5, 30.5}, {-3.2, 1.25}), "spaces and tabs, decimal commas");
    check(reads("\xEF\xBB\xBF" "frequency,raw\r\n\r\n20,1\r\n\r\n30,2\r\n", {20, 30}, {1, 2}, "raw"), "BOM, CRLF, blank lines");
    check(reads("My Headphone, left\nFrequency,Level\n20,1\n30,2\n", {20, 30}, {1, 2}), "title before the header");
    check(reads("20 Hz, +1 dB\n30 Hz, 2.5e0 dB\n", {20, 30}, {1, 2.5}), "units, sign and exponent");
    check(reads("30,2\n20,1\n30,4\n0,9\n-5,9\n", {20, 30}, {1, 3}), "unsorted, repeated and impossible frequencies");
    check(refuses("") && refuses("\n\n") && refuses("hello world\n") && refuses("20,1\n") && refuses("20,1\n20,3\n")
              && refuses("nan,1\ninf,2\n20,nan\n") && refuses("<html>\n<p>404: Not Found</p>\n"),
          "not a curve");

    Curve c;
    c.freq = {100, 400};
    c.db = {0, 6};
    check(std::fabs(levelAt(c, 200) - 3) < 1e-9 && levelAt(c, 20) == 0 && levelAt(c, 20000) == 6 && levelAt(c, 100) == 0 && levelAt(c, 400) == 6
              && levelAt({}, 100) == 0,
          "levelAt");
}

static double highest(const std::vector<double>& v) { return *std::max_element(v.begin(), v.end()); }

// A headphone that is known: some bells over a tilt, at an arbitrary level.
static Curve headphone()
{
    const std::vector<Filter> bells = {{45, 5, 0.8}, {180, 3, 1.1}, {900, -2.5, 1.4}, {2800, 6, 2}, {4300, -9, 2.5}, {7000, 5, 3}};
    Curve c;
    for (double f = 15; f < 22000; f *= 1.01) c.freq.push_back(f);
    c.db = response(bells, c.freq);
    for (size_t i = 0; i < c.freq.size(); i++) c.db[i] += 85 - 0.8 * std::log2(c.freq[i] / 1000);
    return c;
}

static double rms(const Result& r, double low, double high)
{
    double sum = 0;
    int n = 0;
    for (size_t i = 0; i < r.freq.size(); i++) {
        if (r.freq[i] < low || r.freq[i] > high) continue;
        const double e = r.target[i] - r.measured[i] - r.fitted[i];
        sum += e * e;
        n++;
    }
    return std::sqrt(sum / n);
}

static bool sane(const Result& r, const Options& o)
{
    if (!r.good || r.filters.empty() || int(r.filters.size()) > o.filters) return false;
    for (const auto* v : {&r.measured, &r.target, &r.wanted, &r.fitted})
        if (v->size() != r.freq.size() || !std::all_of(v->begin(), v->end(), [](double x) { return std::isfinite(x); })) return false;
    for (size_t i = 0; i < r.filters.size(); i++) {
        const Filter& f = r.filters[i];
        if (f.freq < 20 || f.freq > 16000 || f.q < 0.3 - 1e-9 || f.q > 6 + 1e-9 || std::fabs(f.gain) < 0.1 || f.gain > o.maxGain || f.gain < -20) return false;
        if (i && r.filters[i - 1].freq > f.freq) return false;
    }
    const double top = std::max(0.0, highest(r.fitted));
    return highest(r.wanted) <= o.maxGain + 1e-9 && r.preamp <= 0 && r.preamp <= -top + 1e-6 && r.preamp > -top - 0.1 - 1e-6;
}

static void testFit()
{
    const Curve measured = headphone();
    Curve flat;
    flat.freq = {20, 20000};
    flat.db = {0, 0};

    Options o;
    o.maxGain = 12;
    const Result r = correct(measured, flat, o);
    check(sane(r, o), "fit: shape of the result");
    check(r.error < 0.5, "fit: error against what is wanted " + number(r.error) + " dB, under 0.5");
    // Above that the smoothing leaves out detail on purpose.
    const double left = rms(r, 20, 6000);
    check(left < 0.5, "fit: what remains of the headphone up to 6 kHz " + number(left) + " dB, under 0.5");
    check(std::fabs(r.freq.front() - 20) < 1e-9 && std::fabs(r.freq.back() - 20000) < 1e-9, "fit: grid");
    double mean = 0;
    for (size_t i = 0; i < r.freq.size(); i++)
        if (r.freq[i] >= 300 && r.freq[i] <= 3000) mean += r.measured[i] - r.target[i];
    check(std::fabs(mean) < 1e-6, "fit: levels matched");

    for (double limit : {0.0, 2.0, 4.0}) {
        o.maxGain = limit;
        const Result l = correct(measured, flat, o);
        check(sane(l, o) && highest(l.fitted) < limit + 0.3,
              "maxGain " + number(limit) + ": raises " + number(highest(l.fitted)) + ", error " + number(l.error));
    }

    double before = 100;
    bool falls = true;
    for (int filters : {1, 3, 5, 10, 24}) {
        Options f;
        f.filters = filters;
        const Result l = correct(measured, flat, f);
        falls = falls && sane(l, f) && l.error < before;
        before = l.error;
    }
    check(falls, "more filters, less error; 24 leave " + number(before) + " dB");

    Options part;
    part.lowest = 100;
    part.highest = 5000;
    const Result p = correct(measured, flat, part);
    bool zero = sane(p, part);
    for (size_t i = 0; i < p.freq.size(); i++)
        if ((p.freq[i] < 100 || p.freq[i] > 5000) && p.wanted[i] != 0) zero = false;
    check(zero, "range: nothing wanted outside");

    const Result same = correct(measured, measured, {});
    check(same.good && same.filters.empty() && same.preamp == 0 && same.error < 1e-6, "equal curves need nothing");

    // A treble spike moves with the position of the headphone and must not be chased.
    Curve spike = flat;
    spike.freq = {20, 11000, 11500, 12000, 20000};
    spike.db = {0, 0, 12, 0, 0};
    const Result s = correct(spike, flat, {});
    double deepest = 0;
    for (double x : s.wanted) deepest = std::min(deepest, x);
    check(s.good && deepest > -1.5, "narrow treble spike of 12 dB asks for " + number(deepest));

    Curve narrow;
    narrow.freq = {500, 2000};
    narrow.db = {0, 0};
    check(!correct({}, flat, {}).good && !correct(measured, {}, {}).good && !correct(narrow, flat, {}).good && !correct(measured, narrow, {}).good,
          "missing or too short curves");

    double best = 1e9;
    for (int i = 0; i < 5; i++) {
        const auto start = std::chrono::steady_clock::now();
        correct(measured, flat, {});
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    std::printf("     default options take %.1f ms\n", best);
}

static void testVdc()
{
    std::vector<double> freq;
    for (double f = 20; f <= 20000; f *= 1.02) freq.push_back(f);

    // The peak of a bell is its gain, at any rate.
    for (double rate : {44100.0, 48000.0, 96000.0})
        check(std::fabs(response({{1000, 4, 1}}, {1000}, rate)[0] - 4) < 1e-9, "response: peak at " + std::to_string(int(rate)));

    const std::vector<Filter> filters = {{20, 6, 0.3}, {31, -4, 6}, {105, 5.5, 0.7}, {1000, -3, 1.4}, {3300, 6, 6}, {9000, -20, 2}, {16000, 6, 0.5}};
    for (double preamp : {-7.3, 0.0, -0.1, -20.0}) {
        const std::string text = toVdc(filters, preamp);
        double worst = 0;
        bool good = true;
        for (double rate : {44100.0, 48000.0}) {
            const auto expected = response(filters, freq, rate);
            std::vector<double> db;
            good = good && vdcResponse(text, rate, freq, db) && db.size() == freq.size();
            for (size_t i = 0; good && i < freq.size(); i++) worst = std::max(worst, std::fabs(db[i] - expected[i] - preamp));
        }
        char off[32];
        std::snprintf(off, sizeof off, "%.6f", worst);
        check(good && worst < 0.01, "vdc: preamp " + number(preamp) + ", off by " + off + " dB at most");
    }

    const std::string text = toVdc(filters, -6);
    const size_t line = text.find('\n');
    check(text.compare(0, 9, "SR_44100:") == 0 && text.compare(line + 1, 9, "SR_48000:") == 0 && text.back() == '\n'
              && std::count(text.begin(), text.end(), '\n') == 2,
          "vdc: two lines");
    const auto commas = [](const std::string& s) { return std::count(s.begin(), s.end(), ','); };
    check(commas(text.substr(0, line)) == 5 * 8 - 1 && commas(text.substr(line)) == 5 * 8 - 1
              && text.find_first_not_of("SR_:0123456789.,-\n") == std::string::npos,
          "vdc: five plain numbers a section");

    std::vector<double> db;
    check(vdcResponse(toVdc({}, 0), 48000, freq, db) && highest(db) < 0.002, "vdc: nothing to correct is still a file");
    check(vdcResponse("SR_44100:1,0,0,0,0\nSR_48000:0.5,0,0,0,0", 48000, {1000}, db) && std::fabs(db[0] + 6.0206) < 0.001, "vdc: section of gain only");
    // y = x + 0.5 y1 raises the bass: the sign of the denominator.
    check(vdcResponse("SR_44100:1,0,0,0.5,0\nSR_48000:1,0,0,0.5,0", 44100, {0, 22050}, db) && std::fabs(db[0] - 6.0206) < 0.001
              && std::fabs(db[1] + 3.5218) < 0.001,
          "vdc: sign of the denominator");
    check(!vdcResponse(text, 96000, freq, db) && !vdcResponse("", 48000, freq, db) && !vdcResponse("SR_48000:1,2", 48000, freq, db), "vdc: refused");
}

int main()
{
    // Decimal commas of the locale must not reach any number.
    for (const char* locale : {"es_ES.UTF-8", "de_DE.UTF-8", "fr_FR.UTF-8", "pt_BR.UTF-8"})
        if (std::setlocale(LC_ALL, locale)) break;
    std::printf("decimal point of the locale: %s\n", std::localeconv()->decimal_point);

    testParser();
    testFit();
    testVdc();

    if (failures) std::printf("FAILED: %d failures\n", failures);
    else std::printf("PASSED: 0 failures\n");
    return failures != 0;
}
