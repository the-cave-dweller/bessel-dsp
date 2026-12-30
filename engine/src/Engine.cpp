#include "Engine.h"
#include "ParametricEq.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <locale.h>
#include <thread>
#include <utility>
#if defined(_M_X64) || defined(__x86_64__)
#include <xmmintrin.h>
#include <pmmintrin.h>
#define JDSP_HAS_SSE 1
#endif
#include <cstdint>

extern "C" {
#include "EELStdOutExtension.h"
#include "JdspImpResToolbox.h"
#include "PrintfStdOutExtension.h"
#include "jdsp_header.h"
}
#undef min
#undef max

namespace fs = std::filesystem;

namespace jdsp {

namespace {

const char* const kDefaultEq =
    "25;40;63;100;160;250;400;630;1000;1600;2500;4000;6300;10000;16000;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0";
const char* const kDefaultCompander = "95;200;400;800;1600;3400;7500;0;0;0;0;0;0;0";

// NSEEL_start() and NSEEL_quit() are process wide.
std::mutex globalLock;
int globalUsers = 0;

void useLibrary() // with globalLock
{
    if (globalUsers++ == 0) {
        JamesDSPGlobalMemoryAllocation();
        JdspImpResToolboxInit();
    }
}

fs::path widePath(const std::string& utf8)
{
#ifdef _WIN32
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), (int)utf8.size(), nullptr, 0);
    std::wstring w((size_t)(n > 0 ? n : 0), L'\0');
    if (n > 0)
        MultiByteToWideChar(CP_UTF8, 0, utf8.data(), (int)utf8.size(), &w[0], n);
    return fs::path(w);
#else
    return fs::path(utf8);
#endif
}

bool readFile(const std::string& path, std::string& out)
{
    std::ifstream in(widePath(path), std::ios::binary);
    if (!in)
        return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

// Name, size and date: an edited script or a replaced file has to reload.
std::string stamp(const std::string& path)
{
    std::error_code ec;
    fs::path p = widePath(path);
    if (!fs::is_regular_file(p, ec))
        return path + "|missing";
    auto size = fs::file_size(p, ec);
    auto time = fs::last_write_time(p, ec).time_since_epoch().count();
    return path + "|" + std::to_string(size) + "|" + std::to_string((long long)time);
}

std::string join(const Settings& s, std::initializer_list<const char*> keys)
{
    std::string out;
    for (const char* k : keys)
        out += s.text(k) + "\x1f";
    return out;
}

class FlushDenormals {
public:
#ifdef JDSP_HAS_SSE
    FlushDenormals() : saved_(_mm_getcsr()) { _mm_setcsr(saved_ | 0x8040); }
    ~FlushDenormals() { _mm_setcsr(saved_); }
private:
    unsigned saved_;
#elif defined(__aarch64__)
    // Bit 24 of FPCR is flush-to-zero. Without it the tail of a reverb or of
    // a recursive filter runs on denormals, many times slower on ARM cores.
    FlushDenormals()
    {
        __asm__ volatile("mrs %0, fpcr" : "=r"(saved_));
        uint64_t on = saved_ | (UINT64_C(1) << 24);
        __asm__ volatile("msr fpcr, %0" : : "r"(on));
    }
    ~FlushDenormals() { __asm__ volatile("msr fpcr, %0" : : "r"(saved_)); }
private:
    uint64_t saved_ = 0;
#elif defined(__arm__) && defined(__VFP_FP__) && !defined(__SOFTFP__)
    FlushDenormals()
    {
        __asm__ volatile("vmrs %0, fpscr" : "=r"(saved_));
        uint32_t on = saved_ | (UINT32_C(1) << 24);
        __asm__ volatile("vmsr fpscr, %0" : : "r"(on));
    }
    ~FlushDenormals() { __asm__ volatile("vmsr fpscr, %0" : : "r"(saved_)); }
private:
    uint32_t saved_ = 0;
#endif
};

} // namespace

Engine::Engine(std::string libraryRoot, Listener listener)
    : root_(std::move(libraryRoot)), listener_(std::move(listener))
{
    std::lock_guard<std::mutex> g(globalLock);
    useLibrary();
    setPrintfStdOutHandler(&Engine::onLog, this);
    setStdOutHandler(&Engine::onScriptOutput, this);
}

Engine::~Engine()
{
    destroy();
    std::lock_guard<std::mutex> g(globalLock);
    setPrintfStdOutHandler(nullptr, nullptr);
    setStdOutHandler(nullptr, nullptr);
    if (--globalUsers == 0) {
        JamesDSPGlobalMemoryDeallocation();
        JdspImpResToolboxFree();
    }
}

void Engine::onScriptOutput(const char* text, void* self)
{
    static_cast<Engine*>(self)->emit({EventKind::LiveprogOutput, text ? text : "", ""});
}

void Engine::onLog(const char* text, void* self)
{
    static_cast<Engine*>(self)->emit({EventKind::Log, text ? text : "", ""});
}

void Engine::destroy()
{
    if (!dsp_)
        return;
    JamesDSPFree(dsp_);
    std::free(dsp_);
    dsp_ = nullptr;
}

namespace {

// The DSP library reads the numbers of its files and strings with strtod():
// in a language that writes decimals with a comma it would read them wrong,
// and silently. The locale of this thread is set aside while it works.
class PlainNumbers {
public:
    PlainNumbers()
    {
        static const locale_t plain = newlocale(LC_NUMERIC_MASK, "C", static_cast<locale_t>(nullptr));
        if (plain)
            before_ = uselocale(plain);
    }
    ~PlainNumbers()
    {
        if (before_)
            uselocale(before_);
    }
    PlainNumbers(const PlainNumbers&) = delete;
    PlainNumbers& operator=(const PlainNumbers&) = delete;

private:
    locale_t before_ = static_cast<locale_t>(nullptr);
};

} // namespace

bool Engine::configure(double sampleRate, unsigned blockFrames)
{
    return rebuild(sampleRate, blockFrames, false);
}

void Engine::recover()
{
    if (broken_.exchange(false) && sampleRate_ > 0)
        rebuild(sampleRate_, blockFrames_, true);
}

bool Engine::rebuild(double sampleRate, unsigned blockFrames, bool force)
{
    PlainNumbers numbers;
    // The convolution planner takes log2(block) - 6 and needs 64 frames or more.
    if (!(sampleRate >= 8000 && sampleRate <= 384000) || blockFrames == 0 || blockFrames > 65536)
        return false;
    if (blockFrames < 64)
        blockFrames = 64;
    std::lock_guard<std::mutex> c(control_);
    if (!force && dsp_ && sampleRate == sampleRate_ && blockFrames == blockFrames_)
        return true;

    // Prepare crossfade storage before competing with the playback thread.
    std::vector<float> dry(2 * std::max<size_t>(blockFrames, size_t(sampleRate / 50) + 1));
    auto* fresh = static_cast<JamesDSPLib*>(std::calloc(1, sizeof(JamesDSPLib)));
    if (!fresh)
        return false;
    {
        std::lock_guard<std::mutex> g(globalLock);
        JamesDSPInit(fresh, (int)blockFrames, (float)sampleRate);
    }
    // Swapped in, so that its memory comes and goes outside of the lock.
    Enhancer enhancer;
    enhancer.configure(sampleRate);
    {
        ControlLock a(*this);
        destroy();
        dsp_ = fresh;
        std::swap(enhancer_, enhancer);
        sampleRate_ = sampleRate;
        blockFrames_ = blockFrames;
        callbackRate_.store(static_cast<unsigned>(sampleRate), std::memory_order_relaxed);
        dry_.swap(dry);
        fade_ = 0.0f;
    }
    signatures_.clear();
    applyAll(last_, true);
    if (!pluginPath_.empty()) installPlugin(pluginPath_);
    return true;
}

bool Engine::setPlugin(const std::string& path)
{
    std::lock_guard<std::mutex> c(control_);
    if (!installPlugin(path)) return false;
    pluginPath_=path;
    return true;
}
bool Engine::installPlugin(const std::string& path)
{
    std::unique_ptr<Plugin> next;
    if (!path.empty()) {
        next=std::make_unique<Plugin>();
        if (!next->load(path,dsp_?dsp_->fs:48000,std::max(2048u,blockFrames_*6))) return false;
    }
    ControlLock a(*this);
    plugin_.swap(next);
    if (dsp_) {
        dsp_->plugin=plugin_.get();
        dsp_->pluginProcess=plugin_?Plugin::process:nullptr;
    }
    return true;
}

void Engine::apply(const Settings& settings)
{
    PlainNumbers numbers;
    std::lock_guard<std::mutex> c(control_);
    last_ = settings;
    if (dsp_)
        applyAll(settings, false);
}

bool Engine::changed(const char* section, const std::string& signature, bool force)
{
    auto it = signatures_.find(section);
    if (!force && it != signatures_.end() && it->second == signature)
        return false;
    signatures_[section] = signature;
    return true;
}

std::string Engine::resolve(const std::string& file) const
{
    if (file.empty())
        return {};
    bool absolute = file[0] == '/' || file[0] == '\\' || (file.size() > 1 && file[1] == ':');
    return absolute ? file : root_ + "/" + file;
}

void Engine::applyAll(const Settings& s, bool force)
{
    enabled_ = s.flag("powered_on", true);

    if (changed("output", join(s, {"limiter_threshold", "limiter_release", "output_postgain"}), force)) {
        double threshold = s.number("limiter_threshold", -0.1);
        double release = s.number("limiter_release", 60);
        ControlLock a(*this);
        // A threshold of 0 dB would let rounding through as clipping. The
        // library itself keeps the release over 1.5 ms.
        JLimiterSetCoefficients(dsp_, threshold > -0.01 ? -0.01 : threshold, release);
        JamesDSPSetPostGain(dsp_, s.number("output_postgain", 0));
    }

    if (changed("space", join(s, {"horizon_enable", "horizon_width", "horizon_center", "horizon_depth",
                                   "cove_enable", "cove_level"}), force)) {
        ControlLock lock(*this);
        enhancer_.setSpace(s.flag("horizon_enable", false), s.number("horizon_width", 40),
                           s.number("horizon_center", 0), s.number("horizon_depth", 30),
                           s.flag("cove_enable", false), s.integer("cove_level", 2));
    }
    if (changed("magma", join(s, {"magma_enable", "magma_mode", "magma_freq", "magma_gain"}), force)) {
        BassSettings bass;
        bass.on = s.flag("magma_enable", false);
        bass.mode = s.integer("magma_mode", 0);
        bass.frequency = s.number("magma_freq", 60);
        bass.gainDb = s.number("magma_gain", 6);
        ControlLock a(*this);
        enhancer_.setBass(bass);
    }

    if (changed("clarity", join(s, {"clarity_enable", "clarity_mode", "clarity_gain"}), force)) {
        ClaritySettings clarity;
        clarity.on = s.flag("clarity_enable", false);
        clarity.mode = s.integer("clarity_mode", 0);
        clarity.gainDb = s.number("clarity_gain", 3.5);
        ControlLock a(*this);
        enhancer_.setClarity(clarity);
    }

    if (changed("compander", join(s, {"compander_enable", "compander_timeconstant", "compander_granularity",
                                      "compander_tftransforms", "compander_response"}), force)) {
        auto bands = parseNumberList(s.text("compander_response", kDefaultCompander));
        ControlLock a(*this);
        if (s.flag("compander_enable", false) && bands.size() == 14) {
            CompressorSetParam(dsp_, (float)s.number("compander_timeconstant", 0.22),
                               s.integer("compander_granularity", 2), s.integer("compander_tftransforms", 0), 0);
            CompressorSetGain(dsp_, bands.data(), bands.data() + 7, 1);
            CompressorEnable(dsp_, 1);
        } else {
            CompressorDisable(dsp_);
        }
    }

    if (changed("bass", join(s, {"bass_enable", "bass_max_gain"}), force)) {
        ControlLock a(*this);
        if (s.flag("bass_enable", false)) {
            BassBoostSetParam(dsp_, (float)s.number("bass_max_gain", 5));
            BassBoostEnable(dsp_);
        } else {
            BassBoostDisable(dsp_);
        }
    }

    if (changed("equalizer", join(s, {"eq_enable", "eq_filter_type", "eq_interpolation",
                                      "eq_bands"}), force)) {
        auto bands = parseNumberList(s.text("eq_bands", kDefaultEq));
        ControlLock a(*this);
        if (s.flag("eq_enable", false) && bands.size() == 30) {
            MultimodalEqualizerAxisInterpolation(dsp_, s.integer("eq_interpolation", 0),
                                                 s.integer("eq_filter_type", 0), bands.data(), bands.data() + 15);
            MultimodalEqualizerEnable(dsp_, 1);
        } else {
            MultimodalEqualizerDisable(dsp_);
        }
    }

    if (changed("arbitrary", join(s, {"geq_enable", "geq_nodes", "peq_enable", "peq_bands",
                                      "peq_preamp","peq_engine","ear_enable","ear_left","ear_right","studio_trim"}), force)) {
        const EqPlan plan(s, blockFrames_, dsp_->fs);
        std::string curve = combineEqualizers(s.flag("geq_enable", false), s.text("geq_nodes"),
                                              !plan.direct && s.flag("peq_enable", false), s.text("peq_bands"),
                                              s.number("peq_preamp", 0), s.text("peq_engine")=="legacy"?48000:dsp_->fs);
        const bool changedCurve=changed("fir_curve",curve,force);
        Direct prepared;
        prepared.update(plan,dsp_->fs,true);
        ControlLock a(*this);
        const bool active=prepared.transition(direct_,force);
        std::swap(prepared,direct_);
        dsp_->eqContext = &direct_;
        dsp_->eqProcess = active ? Direct::process : nullptr;
        if (changedCurve && !curve.empty()) {
            ArbitraryResponseEqualizerStringParser(dsp_, &curve[0]);
            ArbitraryResponseEqualizerEnable(dsp_, 1);
        } else if (changedCurve) {
            ArbitraryResponseEqualizerDisable(dsp_);
        }
    }

    if (changed("reverb", join(s, {"reverb_enable", "reverb_preset", "reverb_custom"}), force)) {
        ControlLock a(*this);
        if (s.flag("reverb_enable", false)) {
            // JamesDSP for Linux has no room types: it keeps each value of the
            // reverb. Settings brought from it carry them here, in the order
            // the library takes them and within the limits of its sliders.
            const std::vector<double> c = parseNumberList(s.text("reverb_custom"));
            const bool whole = c.size() == 17 && std::all_of(c.begin(), c.end(), [](double v) { return std::isfinite(v); });
            if (whole) {
                const auto in = [&c](int i, double low, double high) { return (float)std::clamp(c[i], low, high); };
                sf_advancereverb(&dsp_->reverb, (int)dsp_->fs, (int)in(0, 1, 4), in(1, 0, 1), in(2, -70, 10), in(3, -70, 10),
                                 in(4, 0.5, 2.5), in(5, -1, 1), in(6, 0, 1), in(7, -70, 10), in(8, 0.1, 0.6), in(9, 0, 0.5),
                                 in(10, 0, 10), in(11, 200, 18000), in(12, 50, 1050), in(13, 200, 18000), in(14, 200, 18000),
                                 in(15, 0.1, 30), in(16, -500, 500) / 1000.0f);
            } else {
                Reverb_SetParam(dsp_, s.integer("reverb_preset", 15));
            }
            ReverbEnable(dsp_);
        } else {
            ReverbDisable(dsp_);
        }
    }

    if (changed("stereowide", join(s, {"stereowide_enable", "stereowide_mode"}), force)) {
        ControlLock a(*this);
        StereoEnhancementDisable(dsp_);
        StereoEnhancementSetParam(dsp_, (float)(s.number("stereowide_mode", 60) / 100.0));
        if (s.flag("stereowide_enable", false))
            StereoEnhancementEnable(dsp_);
    }

    if (changed("crossfeed", join(s, {"bs2b_crossfeed_enable", "bs2b_crossfeed_mode", "crossfeed_custom"}), force)) {
        ControlLock a(*this);
        if (s.flag("bs2b_crossfeed_enable", false)) {
            // The cut in Hz and the feed in tenths of a dB that JamesDSP for
            // Linux lets one set by hand, in place of a mode.
            const std::vector<double> c = parseNumberList(s.text("crossfeed_custom"));
            const bool custom = c.size() == 2 && std::isfinite(c[0]) && std::isfinite(c[1]);
            CrossfeedChangeMode(dsp_, custom ? 1 : s.integer("bs2b_crossfeed_mode", 5));
            CrossfeedEnable(dsp_, 1);
            if (custom) {
                const unsigned cut = (unsigned)std::clamp(c[0], 300.0, 2000.0), feed = (unsigned)std::clamp(c[1], 10.0, 150.0);
                BS2BInit(&dsp_->advXF.bs2b[1], (unsigned)dsp_->fs, (int)(cut | (feed << 16)));
            }
        } else {
            CrossfeedDisable(dsp_);
        }
    }

    if (changed("tube", join(s, {"tube_enable", "tube_drive"}), force)) {
        ControlLock a(*this);
        if (s.flag("tube_enable", false)) {
            // In dB. The mobile wrapper divides by 100 here and ends up with 0.02 dB.
            VacuumTubeSetGain(dsp_, s.number("tube_drive", 2));
            VacuumTubeEnable(dsp_);
        } else {
            VacuumTubeDisable(dsp_);
        }
    }

    if (changed("ddc", join(s, {"ddc_enable"}) + stamp(resolve(s.text("ddc_file"))), force))
        applyDdc(s);

    std::string liveprog = resolve(s.text("liveprog_file"));
    if (changed("liveprog", join(s, {"liveprog_enable"}) + stamp(liveprog), force))
        applyLiveprog(s);

    auto rates = parseRateMap(s.text("convolver_sample_rate_files"));
    auto mapped = rates.find((int)sampleRate_);
    std::string impulse = mapped != rates.end() ? mapped->second : s.text("convolver_file");
    if (changed("convolver", join(s, {"convolver_enable", "convolver_mode", "convolver_adv_imp", "convolver_file"})
                + stamp(resolve(impulse)), force))
        applyConvolver(s);
}

void Engine::applyDdc(const Settings& s)
{
    std::string text;
    const std::string file = s.text("ddc_file");
    const bool wanted = s.flag("ddc_enable", false) && !file.empty();
    const bool on = wanted && readFile(resolve(file), text) && !text.empty();
    bool failed = false;
    {
        ControlLock a(*this);
        if (on) {
            failed = DDCStringParser(dsp_, &text[0]) < 0 || DDCEnable(dsp_, 1) <= 0;
            if (failed)
                DDCDisable(dsp_);
        } else {
            DDCDisable(dsp_);
        }
    }
    if (failed)
        emit({EventKind::DdcError, "", file});
    if (wanted && !on)
        emit({EventKind::FileMissing, "", file});
}

void Engine::applyLiveprog(const Settings& s)
{
    std::string file = s.text("liveprog_file"), code;
    bool on = s.flag("liveprog_enable", false) && readFile(resolve(file), code) && !code.empty();
    if (!on) {
        ControlLock a(*this);
        LiveProgDisable(dsp_);
        if (s.flag("liveprog_enable", false) && !file.empty())
            emit({EventKind::FileMissing, "", file});
        return;
    }
    int result = 0;
    std::string error;
    {
        ControlLock a(*this);
        LiveProgDisable(dsp_);
        result = LiveProgStringParser(dsp_, &code[0]);
        const char* reason = result > 0 ? nullptr : NSEEL_code_getcodeerror(dsp_->eel.vm);
        if (result <= 0)
            error = reason && *reason ? std::string(checkErrorCode(result)) + ": " + reason : checkErrorCode(result);
        else
            LiveProgEnable(dsp_);
    }
    emit({EventKind::LiveprogResult, error, file, result});
}

void Engine::applyConvolver(const Settings& s)
{
    std::string file = s.text("convolver_file");
    auto rates = parseRateMap(s.text("convolver_sample_rate_files"));
    auto mapped = rates.find((int)sampleRate_);
    std::error_code ec;
    if (mapped != rates.end() && fs::is_regular_file(widePath(resolve(mapped->second)), ec))
        file = mapped->second;
    std::string path = resolve(file);
    if (!s.flag("convolver_enable", false) || file.empty() || !fs::is_regular_file(widePath(path), ec)) {
        ControlLock a(*this);
        Convolver1DDisable(dsp_);
        if (s.flag("convolver_enable", false) && !file.empty())
            emit({EventKind::FileMissing, "", file});
        return;
    }

    int advanced[6] = {-80, -100, 0, 0, 0, 0};
    auto edit = parseNumberList(s.text("convolver_adv_imp", "-80;-100;0;0;0;0"));
    if (edit.size() == 6) {
        for (int i = 0; i < 6; i++)
            advanced[i] = (int)edit[i];
    } else {
        emit({EventKind::ConvolverError, "params", file});
    }

    // Reading and resampling take the longest and stay outside of the lock.
    int info[4] = {0, 0, 0, 0};
    float* impulse = ReadImpulseResponseToFloat(path.c_str(), (int)dsp_->fs, info,
                                                s.integer("convolver_mode", 0), advanced);
    if (!impulse || info[1] <= 0) {
        std::free(impulse);
        emit({EventKind::ConvolverError, impulse ? "empty" : "file", file});
        ControlLock a(*this);
        Convolver1DDisable(dsp_);
        return;
    }
    int ok;
    {
        ControlLock a(*this);
        Convolver1DDisable(dsp_);
        ok = Convolver1DLoadImpulseResponse(dsp_, impulse, (unsigned)info[0], (size_t)info[1], 1);
        if (ok > 0)
            Convolver1DEnable(dsp_);
    }
    std::free(impulse);
    if (ok > 0)
        emit({EventKind::ConvolverInfo, {}, file, info[0], info[1]});
    else
        emit({EventKind::ConvolverError, "file", file});
}

void Engine::process(float* samples, unsigned frames)
{
    if (frames == 0)
        return;
    const bool on = enabled_;
    if (!on && mix_ <= 0.0f) {
        resting_ = true;
        return;
    }

    FlushDenormals flush;
    // A slider moves the filters in well under a millisecond; wait for that,
    // but never long enough to miss the deadline of the block.
    // An overloaded audio thread takes the lock again as soon as it leaves it,
    // so waiting settings go first: otherwise the effect that overloads the
    // computer could not even be turned off.
    std::unique_lock<std::timed_mutex> lock(audio_, std::defer_lock);
    if (waiting_ > 0 || !lock.try_lock()) {
        using namespace std::chrono;
        const double rate = callbackRate_.load(std::memory_order_relaxed);
        const auto until = steady_clock::now() + microseconds(static_cast<long long>(0.4e6 * frames / rate));
        // Yield priority to a queued control update. Once the update holds
        // the mutex, sleep on the mutex instead of spinning on the CPU.
        while (waiting_ > 0 && steady_clock::now() < until)
            std::this_thread::sleep_until(std::min(until, steady_clock::now() + microseconds(40)));
        if (waiting_ == 0)
            (void)lock.try_lock_until(until);
    }
    if (!lock.owns_lock() || !dsp_) {
        // Decay from the last sample instead of cutting: no click.
        for (unsigned i = 0; i < frames; i++)
            for (int c = 0; c < 2; c++)
                samples[i * 2 + c] = tail_[c] *= 0.97f;
        fade_ = 0.0f;
        skipped_++;
        return;
    }

    for (unsigned i = 0; i < frames * 2; i++)
        if (!std::isfinite(samples[i]))
            samples[i] = 0.0f;
    const bool blending = !on || mix_ < 1.0f;
    if (blending) {
        if (dry_.size() < (size_t)frames * 2)
            dry_.resize((size_t)frames * 2);
        std::memcpy(dry_.data(), samples, sizeof(float) * 2 * frames);
    }

    if (resting_) {
        enhancer_.reset();
        resting_ = false;
    }
    if (enhancer_.active())
        enhancer_.process(samples, frames);
    dsp_->processFloatMultiplexd(dsp_, samples, samples, frames);

    const float step = 1.0f / (float)(0.01 * sampleRate_);
    float peak = 0.0f;
    bool broken = false;
    for (unsigned i = 0; i < frames; i++) {
        if (blending) {
            mix_ += on ? step : -step;
            mix_ = mix_ < 0.0f ? 0.0f : mix_ > 1.0f ? 1.0f : mix_;
        }
        if (fade_ < 1.0f)
            fade_ = fade_ + step > 1.0f ? 1.0f : fade_ + step;
        for (int c = 0; c < 2; c++) {
            float v = samples[i * 2 + c];
            if (!std::isfinite(v)) {
                v = 0.0f;
                broken = true;
            }
            v *= fade_;
            if (blending)
                v = v * mix_ + dry_[i * 2 + c] * (1.0f - mix_);
            samples[i * 2 + c] = v;
            float m = v < 0 ? -v : v;
            peak = m > peak ? m : peak;
        }
    }
    if (broken) {
        // The limiter keeps the bad envelope forever otherwise.
        dsp_->limiter.envOverThreshold = dsp_->limiter.threshold;
        fade_ = 0.0f;
        enhancer_.reset();
        broken_ = true; // a recursive filter may be stuck; recover() rebuilds it
    }
    tail_[0] = samples[frames * 2 - 2];
    tail_[1] = samples[frames * 2 - 1];
    if (peak > peak_.load(std::memory_order_relaxed))
        peak_.store(peak, std::memory_order_relaxed);
}

std::vector<float> response(const std::string& kind, int type, std::vector<double> freqs, std::vector<double> gains, std::vector<double> at)
{
    const bool iir = kind == "iir", compander = kind == "comp";
    const size_t bands = compander ? 7 : 15;
    if (freqs.size() != bands || gains.size() != bands || at.empty() || at.size() > 4096 || (iir && (type < 4 || type > 12 || type % 2)))
        return {};
    std::vector<float> r(at.size());
    const int n = (int)at.size();
    std::lock_guard<std::mutex> g(globalLock); // the interpolators are shared
    static const bool kept = (useLibrary(), true);
    (void)kept;
    if (compander) {
        ComputeCompResponse((int)bands, freqs.data(), gains.data(), n, at.data(), r.data());
    } else if (iir) {
        std::vector<double> re(at.size()), im(at.size());
        ComputeIIREqualizerCplx(48000, type, freqs.data(), gains.data(), n, at.data(), re.data(), im.data());
        ComputeIIREqualizerResponse(n, re.data(), im.data(), r.data());
    } else {
        ComputeEqResponse(freqs.data(), gains.data(), type != 0, n, at.data(), r.data());
    }
    return r;
}

} // namespace jdsp
