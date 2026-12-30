#include "Direct.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace jdsp
{
unsigned processingRate(unsigned rate)
{
    if (rate >= 44100 && rate <= 48000)
        return rate;
    if (!rate || rate % 48000 == 0 || 48000 % rate == 0)
        return 48000;
    return rate % 44100 == 0 || 44100 % rate == 0 ? 44100 : 48000;
}

bool earBands(const std::string& text, Bands& out)
{
    static const std::string names[] = {"PK", "LSC", "HSC", "HP", "LP", "NO", "AP", "BP"};
    std::istringstream lines(text);
    std::string line;
    Bands parsed;
    while (std::getline(lines, line, ';')) {
        std::istringstream words(line);
        std::string kind, f, g, q, extra;
        if (!(words >> kind))
            continue;
        auto it = std::find(std::begin(names), std::end(names), kind);
        ParametricBand b{};
        if (it == std::end(names) || !(words >> f >> g >> q) || words >> extra || !parseNumber(f, b.frequency) ||
            !parseNumber(g, b.gain) || !parseNumber(q, b.q) ||
            !(b.frequency >= 5 && b.frequency <= 22000 && std::abs(b.gain) <= 30 && b.q >= 0.05 && b.q <= 50) ||
            parsed.size() >= 64)
            return false;
        b.type = int(it - names);
        if (b.type >= 3 && b.gain != 0)
            return false;
        parsed.push_back(b);
    }
    out = std::move(parsed);
    return true;
}

EqPlan::EqPlan(const Settings& s, unsigned block, double fs)
{
    trim = std::clamp(s.number("studio_trim", 0), -60., 0.);
    if (s.flag("ear_enable", false)) {
        earBands(s.text("ear_left"), ear[0]);
        earBands(s.text("ear_right"), ear[1]);
    }
    if (!s.flag("peq_enable", false))
        return;
    common = parseParametricBands(s.text("peq_bands"));
    auto mode = s.text("peq_engine", "classic");
    if (mode == "legacy")
        return;
    direct = mode == "direct" ||
             (mode == "auto" && !s.flag("geq_enable", false) && common.size() <= (block <= 256 ? 12u : 10u));
    for (auto& b : common)
        if (!(b.frequency >= 1 && b.frequency < fs / 2 && b.q >= 0.01 && b.q <= 100 && std::abs(b.gain) <= 60))
            direct = false;
    if (direct || common.empty())
        trim += std::clamp(s.number("peq_preamp", 0), -60., 30.);
}

inline void Direct::Section::run(double& l, double& r)
{
    const double in[] = {l, r};
    double y[2];
    for (int i = 0; i < 2; i++) {
        y[i] = in[i] * c[i].b0 + z1[i];
        z1[i] = in[i] * c[i].b1 - c[i].a1 * y[i] + z2[i];
        z2[i] = in[i] * c[i].b2 - c[i].a2 * y[i];
    }
    l = y[0];
    r = y[1];
}
inline void Direct::Cascade::tick(double& l, double& r)
{
    l *= gain;
    r *= gain;
    for (auto& s : sections)
        s.run(l, r);
}
bool Direct::update(const EqPlan& plan, double fs, bool reset)
{
    Cascade next;
    next.gain = std::pow(10., plan.trim / 20.);
    const size_t shared = plan.direct ? plan.common.size() : 0;
    next.sections.resize(shared + std::max(plan.ear[0].size(), plan.ear[1].size()));
    for (int ch = 0; ch < 2; ch++) {
        size_t j = 0;
        if (plan.direct)
            for (auto& b : plan.common)
                next.sections[j++].c[ch] = design(b, fs);
        for (auto& b : plan.ear[ch])
            next.sections[j++].c[ch] = design(b, fs);
    }
    fade_ = !reset && now_.active() && next.active() ? 256 : 0;
    previous_ = std::move(now_);
    now_ = std::move(next);
    return now_.active();
}
bool Direct::transition(Direct& old, bool reset)
{
    fade_ = !reset && now_.active() && old.now_.active() ? 256 : 0;
    std::swap(previous_, old.now_);
    return now_.active();
}
void Direct::process(void* context, float* l, float* r, size_t n)
{
    auto& d = *static_cast<Direct*>(context);
    for (size_t i = 0; i < n; i++) {
        double a = l[i], b = r[i];
        d.now_.tick(a, b);
        if (d.fade_) {
            double x = l[i], y = r[i];
            d.previous_.tick(x, y);
            double mix = --d.fade_ / 256.;
            a += (x - a) * mix;
            b += (y - b) * mix;
        }
        l[i] = float(a);
        r[i] = float(b);
    }
    for (auto& s : d.now_.sections)
        for (int i = 0; i < 2; i++) {
            if (std::abs(s.z1[i]) < 1e-100)
                s.z1[i] = 0;
            if (std::abs(s.z2[i]) < 1e-100)
                s.z2[i] = 0;
        }
}
}
