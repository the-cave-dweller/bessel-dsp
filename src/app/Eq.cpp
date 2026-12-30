#include "Eq.h"
#include "ParametricEq.h"
#include "Settings.h"
#include "Store.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>

namespace eq {

namespace {

std::string trimmed(double v, int digits) { return app::formatNumber(v, digits); }

// The numbers of every "a b c;" item of a list, after its label.
std::vector<std::vector<double>> items(std::string text, const char* label)
{
    const size_t at = text.find(label);
    if (at != std::string::npos)
        text.erase(at, std::string(label).size());
    std::replace(text.begin(), text.end(), '\n', ' ');
    std::vector<std::vector<double>> out;
    std::stringstream all(text);
    std::string item;
    while (std::getline(all, item, ';')) {
        std::stringstream words(item);
        std::string word;
        std::vector<double> numbers;
        bool good = true;
        while (words >> word) {
            double v = 0;
            good = good && jdsp::parseNumber(word, v) && std::isfinite(v);
            numbers.push_back(v);
        }
        if (good && !numbers.empty())
            out.push_back(std::move(numbers));
    }
    return out;
}

std::string upper(std::string s)
{
    for (char& c : s)
        c = (char)std::toupper((unsigned char)c);
    return s;
}

} // namespace

std::vector<Node> parseGraphic(const std::string& text)
{
    std::vector<Node> nodes;
    for (const auto& n : items(text, "GraphicEQ:"))
        if (n.size() >= 2)
            nodes.push_back({n[0], n[1]});
    return nodes;
}

std::string formatGraphic(const std::vector<Node>& nodes)
{
    std::string out = "GraphicEQ: ";
    for (const Node& n : nodes)
        out += trimmed(n.freq, 2) + " " + trimmed(n.gain, 6) + "; ";
    return out;
}

std::vector<Band> parseParametric(const std::string& text)
{
    std::vector<Band> bands;
    for (const auto& n : items(text, "PEQ:"))
        if (n.size() >= 4 && n[0] > 0 && n[2] > 0)
            bands.push_back({n[0], n[1], n[2], std::clamp((int)n[3], 0, 2)});
    return bands;
}

std::string formatParametric(const std::vector<Band>& bands)
{
    std::string out = "PEQ: ";
    for (const Band& b : bands)
        out += trimmed(b.freq, 2) + " " + trimmed(b.gain, 6) + " " + trimmed(b.q, 4) + " " + std::to_string(b.type) + "; ";
    return out;
}

std::string toApo(const std::vector<Band>& bands, double preamp)
{
    static const char* kinds[] = {"PK", "LSC", "HSC"};
    std::string out = "Preamp: " + trimmed(preamp, 6) + " dB\n";
    int n = 1;
    for (const Band& b : bands)
        out += "Filter " + std::to_string(n++) + ": ON " + kinds[std::clamp(b.type, 0, 2)] + " Fc " + trimmed(b.freq, 2) + " Hz Gain "
             + trimmed(b.gain, 6) + " dB Q " + trimmed(b.q, 4) + "\n";
    return out;
}

Apo fromApo(const std::string& text)
{
    static const std::map<std::string, int> kinds = {{"PK", 0}, {"PEQ", 0}, {"MODAL", 0}, {"LSC", 1}, {"LS", 1},
                                                     {"LSQ", 1}, {"HSC", 2}, {"HS", 2}, {"HSQ", 2}};
    Apo out;
    std::stringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        std::stringstream words(line);
        std::vector<std::string> w;
        std::string word;
        while (words >> word)
            w.push_back(word);
        if (w.empty())
            continue;
        const std::string first = upper(w[0]);
        if (first.front()=='#') continue;
        if (first == "PREAMP:" && w.size() >= 2) {
            double v = 0;
            if (jdsp::parseNumber(w[1], v)) {
                out.hasPreamp=true;
                out.preamp = std::clamp(v, -30.0, 0.0);
                if (out.preamp!=v) ++out.commands;
            } else ++out.commands;
            continue;
        }
        if (first.rfind("FILTER", 0) != 0) {
            if (line.find(':')!=std::string::npos) ++out.commands;
            continue;
        }
        // "Filter 1: ON PK Fc 100 Hz Gain -2 dB Q 1.4", the number is optional.
        size_t i = 1;
        if (first.back() != ':') {
            if (i >= w.size() || w[i].back() != ':')
                continue;
            i++;
        }
        if (i < w.size() && upper(w[i])=="OFF") { ++out.disabled; continue; }
        if (i >= w.size() || upper(w[i]) != "ON") { ++out.skipped; continue; }
        i++;
        Band b;
        b.q = 0.7071;
        const std::string kind = i < w.size() ? upper(w[i]) : "";
        double slope=0;
        if ((kind=="LS" || kind=="HS" || kind=="LSC" || kind=="HSC") && i+2<w.size() && upper(w[i+2])=="DB")
            jdsp::parseNumber(w[i+1],slope);
        bool type = false, freq = false, gain = false, explicitQ = false;
        if (i < w.size()) {
            auto it = kinds.find(upper(w[i]));
            if (it != kinds.end()) {
                b.type = it->second;
                type = true;
            }
            i++;
        }
        for (; i + 1 < w.size(); i++) {
            const std::string key = upper(w[i]);
            double v = 0;
            if (!jdsp::parseNumber(w[i + 1], v))
                continue;
            if (key == "FC") { b.freq = v; freq = true; }
            else if (key == "GAIN") { b.gain = v; gain = true; }
            else if (key == "Q") { b.q = v; explicitQ = true; }
        }
        // APO LS/HS use the corner, LSC/HSC the midpoint.
        if (b.type && !explicitQ) {
            const double a=std::pow(10.,b.gain/40.);
            const double s=slope>0?slope/12.:0.9;
            b.q=1/std::sqrt(2+(a+1/a)*(1/s-1));
        }
        if ((explicitQ || slope>0) && b.q > 0 && (kind == "LS" || kind == "HS")) {
            ++out.converted;
            const double a = std::pow(10., b.gain/40.);
            const double invSlope = 1 + (1/(b.q*b.q)-2)/(a+1/a);
            b.freq *= std::pow(10., (kind == "LS" ? 1 : -1)*std::abs(b.gain)*invSlope/80.);
        }
        if (type && freq && gain && std::isfinite(b.freq) && b.freq > 0 && b.q > 0 && std::isfinite(b.q) && std::isfinite(b.gain))
            out.bands.push_back(b);
        else
            out.skipped++;
    }
    return out;
}

bool parseBands(const std::string& text, size_t count, std::vector<double>& freqs, std::vector<double>& gains)
{
    const std::vector<double> v = jdsp::parseNumberList(text);
    if (v.size() != count * 2)
        return false;
    for (double x : v)
        if (!std::isfinite(x))
            return false;
    freqs.assign(v.begin(), v.begin() + (long)count);
    gains.assign(v.begin() + (long)count, v.end());
    return true;
}

std::string formatBands(const std::vector<double>& freqs, const std::vector<double>& gains)
{
    std::string out;
    for (double f : freqs) {
        std::string s = trimmed(f, 1);
        if (s.find('.') == std::string::npos)
            s += ".0"; // as the mobile app writes them
        out += s + ";";
    }
    for (size_t i = 0; i < gains.size(); i++)
        out += trimmed(gains[i], 2) + (i + 1 < gains.size() ? ";" : "");
    return out;
}

// Monotone cubic (Fritsch-Carlson), what the engine calls PCHIP. It draws
// the first frame while the engine works out the exact response.
std::vector<double> pchip(const std::vector<double>& xs, const std::vector<double>& ys, const std::vector<double>& at)
{
    const size_t n = xs.size();
    std::vector<double> out(at.size(), 0.0);
    if (n < 2 || ys.size() != n)
        return out;
    std::vector<double> d(n - 1), m(n, 0.0);
    for (size_t i = 0; i + 1 < n; i++)
        d[i] = (ys[i + 1] - ys[i]) / (xs[i + 1] - xs[i]);
    for (size_t i = 1; i + 1 < n; i++) {
        if (d[i - 1] * d[i] <= 0)
            continue;
        const double a = xs[i + 1] - xs[i], b = xs[i] - xs[i - 1];
        m[i] = (3 * (a + b)) / ((2 * a + b) / d[i - 1] + (a + 2 * b) / d[i]);
    }
    size_t k = 0;
    for (size_t j = 0; j < at.size(); j++) {
        const double x = at[j];
        while (k + 2 < n && x > xs[k + 1])
            k++;
        const double w = xs[k + 1] - xs[k], u = std::clamp((x - xs[k]) / w, 0.0, 1.0), v = 1 - u;
        out[j] = (1 + 2 * u) * v * v * ys[k] + u * v * v * w * m[k] + u * u * (3 - 2 * u) * ys[k + 1] - u * u * v * w * m[k + 1];
    }
    return out;
}

std::vector<double> bandsQuick(const std::vector<double>& freqs, const std::vector<double>& gains, const std::vector<double>& at)
{
    if (freqs.empty() || freqs.size() != gains.size())
        return std::vector<double>(at.size(), 0.0);
    std::vector<double> xs = {0.0}, ys = {gains.front()};
    xs.insert(xs.end(), freqs.begin(), freqs.end());
    ys.insert(ys.end(), gains.begin(), gains.end());
    xs.push_back(24000.0);
    ys.push_back(gains.back());
    return pchip(xs, ys, at);
}

// Straight lines between nodes on a logarithmic axis.
std::vector<double> nodesCurve(const std::vector<Node>& n, const std::vector<double>& at)
{
    std::vector<double> out(at.size(), 0.0);
    if (n.empty())
        return out;
    size_t k = 0;
    for (size_t j = 0; j < at.size(); j++) {
        const double x = at[j];
        while (k + 2 < n.size() && x > n[k + 1].freq)
            k++;
        if (n.size() == 1 || x <= n.front().freq)
            out[j] = n.front().gain;
        else if (x >= n.back().freq)
            out[j] = n.back().gain;
        else
            out[j] = n[k].gain + (n[k + 1].gain - n[k].gain) * std::log(x / n[k].freq) / std::log(n[k + 1].freq / n[k].freq);
    }
    return out;
}

std::vector<double> parametricCurve(const std::vector<Band>& bands, double preamp, const std::vector<double>& at, double fs)
{
    std::vector<double> out(at.size(), preamp);
    for (const Band& b : bands) {
        const jdsp::ParametricBand band = {b.freq, b.gain, b.q, b.type};
        for (size_t j = 0; j < at.size(); j++)
            out[j] += jdsp::bandResponseDb(band, at[j], fs);
    }
    return out;
}

const std::vector<std::pair<const char*, std::vector<double>>>& presets()
{
    static const std::vector<std::pair<const char*, std::vector<double>>> all = {
        {"eq_preset_acoustic", {5, 4.5, 4, 3.5, 1.5, 1, 1.5, 1.5, 2, 3, 3.5, 4, 3.7, 3, 3}},
        {"eq_preset_bass", {10, 8.8, 8.5, 6.5, 2.5, 1.5, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        {"eq_preset_beats", {-5.5, -5, -4.5, -4.2, -3.5, -3, -1.9, 0, 0, 0, 0, 0, 0, 0, 0}},
        {"eq_preset_classic", {-0.3, 0.3, -3.5, -9, -1, 0, 1.8, 2.1, 0, 0, 0, 4.4, 9, 9, 9}},
        {"eq_preset_clear", {3.5, 5.5, 6.5, 9.5, 8, 6.5, 3.5, 2.5, 1.3, 5, 7, 9, 10, 11, 9}},
        {"eq_preset_deep", {12, 8, 0, -6.7, -12, -9, -3.5, -3.5, -6.1, 0, -3, -5, 0, 1.2, 3}},
        {"eq_preset_dubstep", {12, 10, 0.5, -1, -3, -5, -5, -4.8, -4.5, -2.5, -1, 0, -2.5, -2.5, 0}},
        {"eq_preset_electronic", {4, 4, 3.5, 1, 0, -0.5, -2, 0, 2, 0, 0, 1, 3, 4, 4.5}},
        {"eq_preset_flat", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        {"eq_preset_hardstyle", {6.1, 7, 12, 6.1, -5, -12, -2.5, 3, 6.5, 0, -2.2, -4.5, -6.1, -9.2, -10}},
        {"eq_preset_hiphop", {4.5, 4.3, 4, 2.5, 1.5, 3, -1, -1.5, -1.5, 1.5, 0, -1, 0, 1.5, 3}},
        {"eq_preset_jazz", {0, 0, 0, 2, 4, 5.9, -5.9, -4.5, -2.5, 2.5, 1, -0.8, -0.8, -0.8, -0.8}},
        {"eq_preset_metal", {10.5, 10.5, 7.5, 0, 2, 5.5, 0, 0, 0, 6.1, 0, 0, 6.1, 10, 12}},
        {"eq_preset_movie", {3, 3, 6.1, 8.5, 9, 7, 6.1, 6.1, 5, 8, 3.5, 3.5, 8, 10, 8}},
        {"eq_preset_pop", {0, 0, 0, 0, 0, 1.3, 2, 2.5, 5, -1.5, -2, -3, -3, -3, -3}},
        {"eq_preset_rb", {3, 3, 7, 6.1, 4.5, 1.5, -1.5, -2, -1.5, 2, 2.5, 3, 3.5, 3.8, 4}},
        {"eq_preset_rock", {0, 0, 0, 3, 3, -10, -4, -1, 0.8, 3, 3, 3, 3, 3, 3}},
        {"eq_preset_vocal", {-1.5, -2, -3, -3, -0.5, 1.5, 3.5, 3.5, 3.5, 3, 2, 1.5, 0, 0, -1.5}},
    };
    return all;
}

} // namespace eq
