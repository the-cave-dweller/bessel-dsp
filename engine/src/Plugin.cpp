#include "Plugin.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsthostapplication.h"
#include <atomic>
#include <cmath>
#include <cstring>
#include <dlfcn.h>
#include <filesystem>
#include <vector>

namespace jdsp
{
using namespace Steinberg;
using namespace Steinberg::Vst;

struct Plugin::Instance final : IHostApplication {
    std::atomic<uint32> refs{1};
    void* module = nullptr;
    IPluginFactory* factory = nullptr;
    IComponent* fx = nullptr;
    IAudioProcessor* processor = nullptr;
    bool entered = false, initialized = false, active = false, running = false;
    std::vector<float> output[2];
    tresult PLUGIN_API queryInterface(const TUID id, void** obj) override
    {
        if (std::memcmp(id, IHostApplication_iid, 16) && std::memcmp(id, FUnknown_iid, 16)) {
            *obj = nullptr;
            return kNoInterface;
        }
        *obj = static_cast<IHostApplication*>(this);
        addRef();
        return kResultOk;
    }
    uint32 PLUGIN_API addRef() override { return ++refs; }
    uint32 PLUGIN_API release() override { return --refs; }
    tresult PLUGIN_API getName(String128 name) override
    {
        const char16_t text[] = u"BesselDSP";
        std::memcpy(name, text, sizeof text);
        return kResultOk;
    }
    tresult PLUGIN_API createInstance(TUID, TUID, void** obj) override
    {
        *obj = nullptr;
        return kNoInterface;
    }
    ~Instance()
    {
        if (running)
            processor->setProcessing(false);
        if (active)
            fx->setActive(false);
        if (processor)
            processor->release();
        if (initialized)
            fx->terminate();
        if (fx)
            fx->release();
        if (factory)
            factory->release();
        if (entered)
            if (auto exitModule = (bool (*)())dlsym(module, "ModuleExit"))
                exitModule();
        if (module)
            dlclose(module);
    }
    bool open(const std::string& bundle, double rate, unsigned block)
    {
        namespace fs = std::filesystem;
        fs::path path(bundle);
        if (!path.is_absolute() || path.extension() != ".vst3")
            return false;
#if defined(__aarch64__)
        const char* arch = "aarch64-linux";
#elif defined(__x86_64__)
        const char* arch = "x86_64-linux";
#else
        const char* arch = "unsupported";
        return false;
#endif
        std::error_code ec;
        auto file = path / "Contents" / arch / (path.stem().string() + ".so");
        if (!fs::is_regular_file(file, ec))
            return false;
        module = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!module)
            return false;
        auto entry = (bool (*)(void*))dlsym(module, "ModuleEntry");
        auto get = (IPluginFactory * (*)()) dlsym(module, "GetPluginFactory");
        if (!get || !entry || !entry(module))
            return false;
        entered = true;
        factory = get();
        if (!factory)
            return false;
        for (int i = 0; i < factory->countClasses(); i++) {
            PClassInfo info{};
            if (factory->getClassInfo(i, &info) != kResultOk || std::strcmp(info.category, kVstAudioEffectClass))
                continue;
            void* obj = nullptr;
            if (factory->createInstance(info.cid, IComponent_iid, &obj) == kResultOk && obj) {
                fx = static_cast<IComponent*>(obj);
                break;
            }
        }
        if (!fx || fx->initialize(this) != kResultOk)
            return false;
        initialized = true;
        void* obj = nullptr;
        if (fx->queryInterface(IAudioProcessor_iid, &obj) != kResultOk || !obj)
            return false;
        processor = static_cast<IAudioProcessor*>(obj);
        if (fx->getBusCount(kAudio, kInput) != 1 || fx->getBusCount(kAudio, kOutput) != 1 ||
            processor->canProcessSampleSize(kSample32) != kResultOk)
            return false;
        SpeakerArrangement stereo = SpeakerArr::kStereo;
        if (processor->setBusArrangements(&stereo, 1, &stereo, 1) != kResultOk)
            return false;
        ProcessSetup setup{kRealtime, kSample32, int32(block), rate};
        if (processor->setupProcessing(setup) != kResultOk || fx->activateBus(kAudio, kInput, 0, true) != kResultOk ||
            fx->activateBus(kAudio, kOutput, 0, true) != kResultOk)
            return false;
        for (auto& out : output)
            out.resize(block);
        if (fx->setActive(true) != kResultOk)
            return false;
        active = true;
        running = processor->setProcessing(true) == kResultOk;
        return running;
    }
};
Plugin::Plugin() = default;
Plugin::~Plugin() = default;
bool Plugin::load(const std::string& bundle, double rate, unsigned block)
{
    auto p = std::make_unique<Instance>();
    if (!p->open(bundle, rate, block))
        return false;
    impl_ = std::move(p);
    return true;
}
void Plugin::process(void* plugin, float* l, float* r, size_t n)
{
    auto& p = *static_cast<Plugin*>(plugin)->impl_;
    if (n > p.output[0].size())
        return;
    float *in[] = {l, r}, *out[] = {p.output[0].data(), p.output[1].data()};
    AudioBusBuffers input, output;
    input.numChannels = output.numChannels = 2;
    input.channelBuffers32 = in;
    output.channelBuffers32 = out;
    ProcessData data;
    data.numSamples = int32(n);
    data.numInputs = data.numOutputs = 1;
    data.inputs = &input;
    data.outputs = &output;
    if (p.processor->process(data) != kResultOk)
        return;
    for (int ch = 0; ch < 2; ch++)
        for (size_t i = 0; i < n; i++) {
            const auto val = (output.silenceFlags & (1ULL << ch)) ? 0.f : out[ch][i];
            if (std::isfinite(val))
                in[ch][i] = val;
        }
}
}
