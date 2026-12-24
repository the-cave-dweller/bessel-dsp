// Magma, Aurora, Horizon and Cove for one interleaved stereo stream.
//
// Threads: the object has no lock of its own. Its owner keeps set...(),
// configure() and reset() from overlapping with process(). The setters only
// store targets, and process() glides to them, so they are cheap and can be
// called at any moment of a playing stream.
#pragma once
#include <cstddef>
#include <vector>

namespace jdsp {

struct BassSettings {
    bool on = false;
    int mode = 0;          // 0 Velvet, 1 Granite, 2 Abyss
    double frequency = 60; // Hz, 15 to 150; Abyss has fixed corners
    double gainDb = 6;     // 0 to 20.8
};

struct ClaritySettings {
    bool on = false;
    int mode = 0;          // 0 Edge, 1 Breeze, 2 Prism
    double gainDb = 3.5;   // 0 to 14.8
};

class Enhancer {
public:
    Enhancer() { configure(48000); }

    // Allocates the delay lines and clears everything but the settings.
    void configure(double sampleRate);
    // Numbers out of range are clamped; an unknown mode leaves the effect off.
    void setSpace(bool field, double width, double center, double depth, bool blend, int level);
    void setBass(const BassSettings& s);
    void setClarity(const ClaritySettings& s);
    // Forgets the audio heard so far; the effects that are on fade in again.
    void reset();

    // False once all effects are off and have faded out.
    bool active() const { return bass_.gate.busy() || clarity_.gate.busy() || space_.gate.busy(); }
    // In place. The samples must be finite.
    void process(float* samples, unsigned frames);

private:
    // One value per channel. Double: the corners are as low as 15 Hz, and the
    // decay of a silent stream never gets to denormals between two blocks.
    struct Pair {
        double l = 0, r = 0;
    };
    friend Pair operator+(Pair a, Pair b) { return {a.l + b.l, a.r + b.r}; }
    friend Pair operator-(Pair a, Pair b) { return {a.l - b.l, a.r - b.r}; }
    friend Pair operator*(Pair a, double k) { return {a.l * k, a.r * k}; }

    // Fades an effect in and out against the dry signal, and makes a change of
    // mode go through dry, so that only one mode has to run at a time.
    struct Gate {
        bool on = false;
        int wanted = 0;
        int running = -1;   // -1: idle
        double mix = 0;     // 0 dry, 1 processed
        double rise = 0, fall = 0; // per frame
        unsigned warm = 0;  // frames left to run unheard, while filters and delays fill
        bool busy() const { return on || running >= 0; }
        bool closing() const { return !on || wanted != running; }
        unsigned span(unsigned frames) const;
        void blend(float* wet, const float* dry, unsigned frames);
    };

    // Exponential glide of a parameter.
    struct Glide {
        double now = 0, target = 0;
        bool settled() const { return now == target; }
        void step(double a) { now += a * (target - now); }
        void finish();
    };

    // State variable filter with trapezoidal integrators: same response as the
    // usual biquads, but its state stays valid while the corner moves.
    struct SvfTuning {
        double a1 = 0, a2 = 0, a3 = 0;
        SvfTuning() = default;
        SvfTuning(double g, double k) : a1(1 / (1 + g * (g + k))), a2(g * a1), a3(g * a2) {}
    };
    struct Svf {
        Pair s1, s2;
        void step(const SvfTuning& t, Pair x, Pair& band, Pair& low)
        {
            Pair d = x - s2;
            band = s1 * t.a1 + d * t.a2;
            low = s2 + s1 * t.a2 + d * t.a3;
            s1 = band * 2 - s1;
            s2 = low * 2 - s2;
        }
        void quiet();
    };
    struct OnePole {
        Pair s;
        Pair low(double g, Pair x)
        {
            Pair v = (x - s) * g;
            Pair y = v + s;
            s = y + v;
            return y;
        }
        Pair high(double g, Pair x) { return x - low(g, x); }
        void quiet();
    };

    // Past input, a power of two frames long.
    struct Ring {
        std::vector<float> data;
        size_t mask = 0, at = 0;
        void allocate(size_t frames);
        void clear();
        void push(const float* frame)
        {
            at = (at + 1) & mask;
            data[at * 2] = frame[0];
            data[at * 2 + 1] = frame[1];
        }
        Pair back(size_t frames) const
        {
            const float* p = &data[((at - frames) & mask) * 2];
            return {p[0], p[1]};
        }
    };

    struct Bass {
        Gate gate;
        Glide gain, corner; // corner as tan(pi f / rate)
        double rate = 48000, glide = 0;
        double frequency = 60, wantedGain = 1;
        double fade = 0, fadeStep = 0;
        double blocker = 0;
        double shelfPole = 0, shelfDepth = 0;
        size_t firHalf = 0, lag = 0;
        double sub44 = 0, sub80 = 0, subLow = 0;    // corners
        double width44 = 0, width80 = 0;            // 1/Q of the peaks
        Ring past;
        Svf low, peak44, peak80;
        OnePole shelf;
        Pair blockerIn, blockerOut;

        void configure(double sampleRate);
        void retarget();
        void start();
        void render(float* s, unsigned frames);
        template <bool Moving, bool Replace> void add(float* s, unsigned frames);
        template <bool Moving> void abyss(float* s, unsigned frames);
    };

    struct Clarity {
        Gate gate;
        Glide gain;
        double rate = 48000, glide = 0;
        size_t step = 1;                 // frames of the difference in Edge
        double smooth = 0;               // weight of the newest frame in its average
        double shelf = 0;                // corner of Breeze
        double low120 = 0, low1200 = 0;  // one-pole gains
        size_t midDelay = 0, lowDelay = 0;
        Ring past;
        Svf high;
        OnePole bass, mid[6], treble[3];

        void configure(double sampleRate);
        void start();
        void render(float* s, unsigned frames);
        template <bool Moving> void natural(float* s, unsigned frames);
        template <bool Moving> void breeze(float* s, unsigned frames);
        template <bool Moving> void prism(float* s, unsigned frames);
    };

    template <class Effect> static void run(Effect& e, float* s, unsigned frames);

    struct Space {
        Gate gate;
        Glide width, center, depth, feed, cutoff;
        Ring history;
        size_t delay = 1;
        double rate = 48000, glide = 0, low = 0;
        double midLevel = 0, sideLevel = 0;
        void start();
        void render(float* s, unsigned frames);
    } space_;

    Bass bass_;
    Clarity clarity_;
};

} // namespace jdsp
