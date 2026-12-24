#include "Enhance.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace jdsp {

namespace {

const double kPi = 3.14159265358979323846;
const double kGlideSeconds = 0.030;
const double kFadeSeconds = 1.0;    // of the added bass
const double kCrossSeconds = 0.020; // between dry and processed
const double kWarmSeconds = 0.010;  // over the longest delay, the 5 ms of Prism
const unsigned kChunk = 64;         // frames of a cross-fade done at once

const double kBassQ = 0.53;
const double kSubLowQ = 0.6;
// The gain of Abyss cannot reach 0: its cut at 80 Hz would be infinite.
const double kSubLeastGain = 0.5;

// Granite thins the bass of the main signal with a first-order shelf. The
// corners, in Hz, are a fit to the response it is meant to have at 48 kHz.
const double kShelfZero = 216, kShelfPole = 831.6, kShelfLevelDb = -2.35;
const double kBassLag = 31.0 / 48000;
// Its roll-off of the last kilohertz: half of a symmetric filter, least
// squares to -1.5 dB at 0.40, -3 dB at 0.42 and -8 dB at 0.46 of the rate.
const size_t kFirHalf = 7;
const double kFir[kFirHalf + 1] = {0.888206, 0.103321, -0.086298, 0.063347, -0.040273, 0.0217, -0.009733, 0.003833};

double clampTo(double v, double lo, double hi, double fallback)
{
    return std::isfinite(v) ? std::min(std::max(v, lo), hi) : fallback;
}

// The settings give the level that is wanted; the effects take what is added.
double addedGain(double db) { return std::pow(10.0, db / 20) - 1; }

double tangent(double f, double rate) { return std::tan(kPi * std::min(f, 0.45 * rate) / rate); }

// 1/Q of a peak from its bandwidth in octaves.
double peakWidth(double f, double octaves, double rate)
{
    double w = 2 * kPi * f / rate;
    return 2 * std::sinh(std::log(2.0) / 2 * octaves * w / std::sin(w));
}

// Straight up to the knee, then bends towards knee + 1.
double soften(double v, double knee)
{
    double over = std::fabs(v) - knee;
    if (over <= 0)
        return v;
    return std::copysign(knee + over / std::sqrt(1 + over * over), v);
}

double silent(double v) { return std::fabs(v) < 1e-20 ? 0.0 : v; }

} // namespace

unsigned Enhancer::Gate::span(unsigned frames) const
{
    double most = std::min(frames, kChunk);
    if (closing())
        most = std::min(most, std::ceil(mix / fall)); // the next mode starts on the frame this one ends
    else if (warm > 0)
        most = std::min(most, (double)warm);
    return std::max(1u, (unsigned)most);
}

void Enhancer::Gate::blend(float* wet, const float* dry, unsigned frames)
{
    double step = closing() ? -fall : rise;
    if (!closing() && warm > 0) {
        warm -= std::min(warm, frames);
        step = 0;
    }
    for (unsigned i = 0; i < frames; i++) {
        mix = std::min(std::max(mix + step, 0.0), 1.0);
        const float m = (float)(mix * mix * (3 - 2 * mix)); // no corner at the ends of the ramp
        wet[i * 2] = dry[i * 2] + m * (wet[i * 2] - dry[i * 2]);
        wet[i * 2 + 1] = dry[i * 2 + 1] + m * (wet[i * 2 + 1] - dry[i * 2 + 1]);
    }
}

void Enhancer::Glide::finish()
{
    if (std::fabs(target - now) <= 1e-5 * std::fabs(target) + 1e-9)
        now = target;
}

void Enhancer::Svf::quiet()
{
    s1 = {silent(s1.l), silent(s1.r)};
    s2 = {silent(s2.l), silent(s2.r)};
}

void Enhancer::OnePole::quiet() { s = {silent(s.l), silent(s.r)}; }

void Enhancer::Ring::allocate(size_t frames)
{
    size_t size = 1;
    while (size <= frames)
        size *= 2;
    data.assign(size * 2, 0.0f);
    mask = size - 1;
    at = 0;
}

void Enhancer::Ring::clear() { std::fill(data.begin(), data.end(), 0.0f); }

// ---- Bass ----

void Enhancer::Bass::configure(double sampleRate)
{
    rate = sampleRate;
    glide = 1 - std::exp(-1 / (kGlideSeconds * rate));
    fadeStep = 1 / (kFadeSeconds * rate);
    gate.fall = 1 / (kCrossSeconds * rate);
    blocker = std::exp(-2 * kPi * 18 / rate);

    const double zero = tangent(kShelfZero, rate), pole = tangent(kShelfPole, rate);
    shelfPole = pole / (1 + pole);
    shelfDepth = 1 - zero / pole;
    // The roll-off belongs to the top of a 44.1 or 48 kHz stream. At higher
    // rates it is out of hearing, and at lower ones it would dull the voice.
    firHalf = rate > 40000 && rate < 50000 ? kFirHalf : 0;
    lag = firHalf + (size_t)std::lround(kBassLag * rate);

    sub44 = tangent(44, rate);
    sub80 = tangent(80, rate);
    subLow = tangent(380, rate);
    width44 = peakWidth(44, 0.75, rate);
    width80 = peakWidth(80, 0.2, rate);
    past.allocate(lag + 1);
    gate.running = -1;
    retarget();
}

void Enhancer::Bass::retarget()
{
    corner.target = tangent(frequency, rate);
    gain.target = gate.wanted == 2 ? std::max(wantedGain, kSubLeastGain) : wantedGain;
}

void Enhancer::Bass::start()
{
    gate.running = gate.wanted;
    gate.mix = 0;
    gate.warm = (unsigned)(kWarmSeconds * rate);
    // Abyss replaces the whole signal, so its slow fade-in is the
    // cross-fade itself; the other modes fade the bass they add.
    gate.rise = gate.running == 2 ? fadeStep : gate.fall;
    fade = 0;
    gain.now = gain.target;
    corner.now = corner.target;
    past.clear();
    low = peak44 = peak80 = Svf();
    shelf = OnePole();
    blockerIn = blockerOut = Pair();
}

template <bool Moving, bool Replace>
void Enhancer::Bass::add(float* s, unsigned frames)
{
    Svf lowPass = low;
    OnePole thin = shelf;
    Pair in = blockerIn, out = blockerOut;
    SvfTuning tuning(corner.now, 1 / kBassQ);
    const double level = std::pow(10.0, kShelfLevelDb / 20);
    double g = gain.now * fade;
    for (unsigned i = 0; i < frames; i++, s += 2) {
        if (Moving) {
            gain.step(glide);
            corner.step(glide);
            tuning = SvfTuning(corner.now, 1 / kBassQ);
            g = gain.now * fade;
            fade = std::min(1.0, fade + fadeStep);
        }
        Pair main{s[0], s[1]}, source = main, band, b;
        if (Replace) {
            past.push(s);
            source = past.back(lag);
            if (firHalf) {
                main = past.back(kFirHalf) * kFir[0];
                for (size_t k = 1; k <= kFirHalf; k++)
                    main = main + (past.back(kFirHalf - k) + past.back(kFirHalf + k)) * kFir[k];
            }
            main = (main - thin.low(shelfPole, main) * shelfDepth) * level;
        }
        lowPass.step(tuning, source, band, b);
        b = b * g;
        out = (out + b - in) * blocker;
        in = b;
        s[0] = (float)soften(main.l + soften(out.l, 0.8), 0.95);
        s[1] = (float)soften(main.r + soften(out.r, 0.8), 0.95);
    }
    lowPass.quiet();
    thin.quiet();
    low = lowPass;
    shelf = thin;
    blockerIn = {silent(in.l), silent(in.r)};
    blockerOut = {silent(out.l), silent(out.r)};
}

template <bool Moving>
void Enhancer::Bass::abyss(float* s, unsigned frames)
{
    Svf a = peak44, b = peak80, c = low;
    SvfTuning ta, tb;
    const SvfTuning tc(subLow, 1 / kSubLowQ);
    double ma = 0, mb = 0;
    // A peak of amplitude A^2 is the input plus its band scaled by k (A^2 - 1).
    auto tune = [&] {
        const double peak = 2.5 * std::max(gain.now, kSubLeastGain);
        const double ka = width44 / std::sqrt(peak), kb = width80 / std::sqrt(peak / 8);
        ta = SvfTuning(sub44, ka);
        tb = SvfTuning(sub80, kb);
        ma = ka * (peak - 1);
        mb = kb * (peak / 8 - 1);
    };
    tune();
    for (unsigned i = 0; i < frames; i++, s += 2) {
        if (Moving) {
            gain.step(glide);
            tune();
        }
        const Pair x{s[0], s[1]};
        Pair band, rest, extra, d;
        a.step(ta, x, band, rest);
        extra = band * ma;
        b.step(tb, x + extra, band, rest);
        extra = extra + band * mb;
        c.step(tc, extra, band, d);
        const Pair y = x * 0.5 + d * 0.6;
        s[0] = (float)y.l;
        s[1] = (float)y.r;
    }
    a.quiet();
    b.quiet();
    c.quiet();
    peak44 = a;
    peak80 = b;
    low = c;
}

void Enhancer::Bass::render(float* s, unsigned frames)
{
    // A change of mode may bring a gain that is meant for the next one, which
    // this one can take as well while it fades out.
    if (gate.running == 2) {
        gain.settled() ? abyss<false>(s, frames) : abyss<true>(s, frames);
    } else {
        const bool moving = fade < 1 || !gain.settled() || !corner.settled();
        if (gate.running == 1)
            moving ? add<true, true>(s, frames) : add<false, true>(s, frames);
        else
            moving ? add<true, false>(s, frames) : add<false, false>(s, frames);
    }
    gain.finish();
    corner.finish();
}

// ---- Clarity ----

void Enhancer::Clarity::configure(double sampleRate)
{
    rate = sampleRate;
    glide = 1 - std::exp(-1 / (kGlideSeconds * rate));
    gate.fall = gate.rise = 1 / (kCrossSeconds * rate);
    // The lift of a difference depends on the time between its two frames.
    // Keeping that of a 44.1 or 48 kHz stream keeps the sound at higher rates,
    // where one frame would leave almost nothing below 20 kHz.
    step = (size_t)std::max(1L, std::lround(rate / 48000));
    const double base = rate / (double)step;
    const double t = std::tan(kPi * (base / 2 - 1000) / base);
    smooth = t / (1 + t);
    shelf = tangent(8250, rate);
    low120 = tangent(120, rate);
    low120 /= 1 + low120;
    low1200 = tangent(1200, rate);
    low1200 /= 1 + low1200;
    midDelay = (size_t)(rate / 400);
    lowDelay = (size_t)(rate / 200);
    past.allocate(std::max(lowDelay, step * 2) + 1);
    gate.running = -1;
}

void Enhancer::Clarity::start()
{
    gate.running = gate.wanted;
    gate.mix = 0;
    gate.warm = (unsigned)(kWarmSeconds * rate);
    gain.now = gain.target;
    past.clear();
    high = Svf();
    bass = OnePole();
    for (OnePole& p : mid)
        p = OnePole();
    for (OnePole& p : treble)
        p = OnePole();
}

template <bool Moving>
void Enhancer::Clarity::natural(float* s, unsigned frames)
{
    // x + g (x - previous), then an average with the previous result: three
    // taps of the input.
    double c0 = 0, c1 = 0, c2 = 0;
    auto tune = [&] {
        const double g = gain.now;
        c0 = smooth * (1 + g);
        c1 = (1 - smooth) * (1 + g) - smooth * g;
        c2 = -(1 - smooth) * g;
    };
    tune();
    for (unsigned i = 0; i < frames; i++, s += 2) {
        if (Moving) {
            gain.step(glide);
            tune();
        }
        past.push(s);
        const Pair y = past.back(0) * c0 + past.back(step) * c1 + past.back(step * 2) * c2;
        s[0] = (float)y.l;
        s[1] = (float)y.r;
    }
}

template <bool Moving>
void Enhancer::Clarity::breeze(float* s, unsigned frames)
{
    Svf filter = high;
    SvfTuning tuning;
    double m0 = 0, m1 = 0, m2 = 0;
    const double k = std::sqrt(2.0); // a shelf slope of 1
    auto tune = [&] {
        const double a = std::sqrt(1 + gain.now);
        tuning = SvfTuning(shelf * std::sqrt(a), k);
        m0 = a * a;
        m1 = k * (1 - a) * a;
        m2 = 1 - a * a;
    };
    tune();
    for (unsigned i = 0; i < frames; i++, s += 2) {
        if (Moving) {
            gain.step(glide);
            tune();
        }
        const Pair x{s[0], s[1]};
        Pair band, low;
        filter.step(tuning, x, band, low);
        const Pair y = x * m0 + band * m1 + low * m2;
        s[0] = (float)y.l;
        s[1] = (float)y.r;
    }
    filter.quiet();
    high = filter;
}

template <bool Moving>
void Enhancer::Clarity::prism(float* s, unsigned frames)
{
    OnePole b = bass, m[6], t[3];
    std::copy(mid, mid + 6, m);
    std::copy(treble, treble + 3, t);
    double g = 1 + gain.now;
    for (unsigned i = 0; i < frames; i++, s += 2) {
        if (Moving) {
            gain.step(glide);
            g = 1 + gain.now;
        }
        // Delaying the input of each band, not its output, needs one line.
        past.push(s);
        const Pair h = t[2].high(low1200, t[1].high(low1200, t[0].high(low1200, {s[0], s[1]})));
        Pair v = m[2].low(low1200, m[1].low(low1200, m[0].low(low1200, past.back(midDelay))));
        v = m[5].high(low120, m[4].high(low120, m[3].high(low120, v)));
        const Pair y = (h * 1.2 + v) * g + b.low(low120, past.back(lowDelay));
        s[0] = (float)y.l;
        s[1] = (float)y.r;
    }
    b.quiet();
    for (OnePole& p : m)
        p.quiet();
    for (OnePole& p : t)
        p.quiet();
    bass = b;
    std::copy(m, m + 6, mid);
    std::copy(t, t + 3, treble);
}

void Enhancer::Clarity::render(float* s, unsigned frames)
{
    const bool moving = !gain.settled();
    if (gate.running == 0)
        moving ? natural<true>(s, frames) : natural<false>(s, frames);
    else if (gate.running == 1)
        moving ? breeze<true>(s, frames) : breeze<false>(s, frames);
    else
        moving ? prism<true>(s, frames) : prism<false>(s, frames);
    gain.finish();
}

// Horizon adds early reflections to the side signal. Cove mixes the
// low-frequency difference into the opposite ear, preserving the mono sum.
void Enhancer::setSpace(bool field, double width, double center, double depth, bool blend, int level)
{
    auto& x = space_;
    x.gate.on = field || blend;
    x.width.target = field ? clampTo(width, 0, 100, 40) / 100 : 0;
    x.center.target = field ? clampTo(center, -6, 6, 0) : 0;
    x.center.target = std::pow(10., x.center.target / 20) - 1;
    x.depth.target = field ? clampTo(depth, 0, 100, 30) / 100 : 0;
    level = std::clamp(level, 1, 3);
    // Opposite/direct low-frequency ratio, normalized to keep mono at unity.
    constexpr double ratios[] = {0.45, 0.60, 0.95};
    const double ratio = ratios[level - 1];
    x.feed.target = blend ? 2 * ratio / (1 + ratio) : 0;
    x.cutoff.target = level == 3 ? 650 : 700;
}

void Enhancer::Space::start()
{
    gate.running = 0;
    gate.mix = 0;
    gate.warm = unsigned(rate * kWarmSeconds);
    history.clear();
    midLevel = sideLevel = 0;
    low = 0;
    for (auto* v : {&width, &center, &depth, &feed, &cutoff})
        v->now = v->target;
}

void Enhancer::Space::render(float* s, unsigned frames)
{
    for (unsigned i = 0; i < frames; ++i, s += 2) {
        width.step(glide);
        center.step(glide);
        depth.step(glide);
        feed.step(glide);
        cutoff.step(glide);
        history.push(s);
        const Pair early = history.back(delay), late = history.back(3 * delay);
        const double mid = (double(s[0]) + s[1]) * 0.5;
        const double side = (double(s[0]) - s[1]) * 0.5;
        const double echo = (early.l - early.r - 0.5 * (late.l - late.r)) * 0.25;
        // Reduce widening when the stereo difference already dominates.
        midLevel += glide * (std::abs(mid) - midLevel);
        sideLevel += glide * (std::abs(side) - sideLevel);
        const double focus = midLevel / (midLevel + sideLevel + 1e-12);
        const double extra = side * width.now * (0.2 + 0.5 * focus) + depth.now * echo;
        const double w = 2 * kPi * cutoff.now / rate;
        low += w / (1 + w) * (side + extra - low);
        const double delta = extra - feed.now * low;
        s[0] += mid * center.now + delta;
        s[1] += mid * center.now - delta;
    }
    if (std::abs(low) < 1e-30) low = 0;
    if (midLevel < 1e-30) midLevel = 0;
    if (sideLevel < 1e-30) sideLevel = 0;
    for (auto* v : {&width, &center, &depth, &feed, &cutoff})
        v->finish();
}


void Enhancer::configure(double sampleRate)
{
    const double rate = clampTo(sampleRate, 8000, 384000, 48000);
    space_.rate = rate;
    space_.delay = size_t(0.0017 * rate + 0.5);
    space_.history.allocate(3 * space_.delay + 1);
    space_.glide = 1 / (rate * kGlideSeconds);
    space_.gate.rise = space_.gate.fall = 1 / (rate * kCrossSeconds);
    space_.gate.running = -1;
    bass_.configure(rate);
    clarity_.configure(rate);
}

void Enhancer::setBass(const BassSettings& s)
{
    bass_.gate.on = s.on && s.mode >= 0 && s.mode <= 2;
    if (bass_.gate.on)
        bass_.gate.wanted = s.mode;
    bass_.frequency = clampTo(s.frequency, 15, 150, 60);
    // The factor of the modes this follows goes up to 10, which is 20.8 dB.
    bass_.wantedGain = std::min(addedGain(clampTo(s.gainDb, 0, 21, 6)), 10.0);
    bass_.retarget();
}

void Enhancer::setClarity(const ClaritySettings& s)
{
    clarity_.gate.on = s.on && s.mode >= 0 && s.mode <= 2;
    if (clarity_.gate.on)
        clarity_.gate.wanted = s.mode;
    clarity_.gain.target = std::min(addedGain(clampTo(s.gainDb, 0, 15, 3.5)), 4.5);
}

void Enhancer::reset()
{
    // Starting clears the state of the mode; see run().
    bass_.gate.running = -1;
    clarity_.gate.running = -1;
    space_.gate.running = -1;
}

template <class Effect>
void Enhancer::run(Effect& e, float* s, unsigned frames)
{
    Gate& gate = e.gate;
    while (frames > 0) {
        if (gate.running < 0) {
            if (!gate.on)
                return;
            e.start();
        }
        if (gate.closing() && gate.mix <= 0) {
            gate.running = -1;
            continue;
        }
        if (!gate.closing() && gate.warm == 0 && gate.mix >= 1) {
            e.render(s, frames);
            return;
        }
        float dry[kChunk * 2];
        const unsigned n = gate.span(frames);
        std::memcpy(dry, s, sizeof(float) * 2 * n);
        e.render(s, n);
        gate.blend(s, dry, n);
        s += n * 2;
        frames -= n;
    }
}

void Enhancer::process(float* samples, unsigned frames)
{
    run(bass_, samples, frames);
    run(clarity_, samples, frames);
    run(space_, samples, frames);
}

} // namespace jdsp
