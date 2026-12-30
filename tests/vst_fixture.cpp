// Minimal stereo processor for exercising the real Linux bundle loader.
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include <cstring>
using namespace Steinberg;
using namespace Steinberg::Vst;
namespace
{
struct Effect final : IComponent, IAudioProcessor {
    uint32 refs = 1;
    tresult queryInterface(const TUID id, void** out) override
    {
        if (!std::memcmp(id, IAudioProcessor_iid, 16))
            *out = static_cast<IAudioProcessor*>(this);
        else if (!std::memcmp(id, IComponent_iid, 16))
            *out = static_cast<IComponent*>(this);
        else
            return kNoInterface;
        ++refs;
        return kResultOk;
    }
    uint32 addRef() override { return ++refs; }
    uint32 release() override
    {
        auto n = --refs;
        if (!n)
            delete this;
        return n;
    }
    tresult initialize(FUnknown*) override { return kResultOk; }
    tresult terminate() override { return kResultOk; }
    tresult getControllerClassId(TUID) override { return kNotImplemented; }
    tresult setIoMode(IoMode) override { return kResultOk; }
    int32 getBusCount(MediaType type, BusDirection) override { return type == kAudio ? 1 : 0; }
    tresult getBusInfo(MediaType, BusDirection, int32, BusInfo&) override { return kNotImplemented; }
    tresult getRoutingInfo(RoutingInfo&, RoutingInfo&) override { return kNotImplemented; }
    tresult activateBus(MediaType, BusDirection, int32, TBool) override { return kResultOk; }
    tresult setActive(TBool) override { return kResultOk; }
    tresult setState(IBStream*) override { return kNotImplemented; }
    tresult getState(IBStream*) override { return kNotImplemented; }
    tresult setBusArrangements(SpeakerArrangement* a, int32, SpeakerArrangement* b, int32) override
    {
        return *a == *b ? kResultOk : kResultFalse;
    }
    tresult getBusArrangement(BusDirection, int32, SpeakerArrangement&) override { return kNotImplemented; }
    tresult canProcessSampleSize(int32) override { return kResultOk; }
    uint32 getLatencySamples() override { return 0; }
    tresult setupProcessing(ProcessSetup&) override { return kResultOk; }
    tresult setProcessing(TBool) override { return kResultOk; }
    tresult process(ProcessData& d) override
    {
        for (int j = 0; j < 2; j++)
            for (int i = 0; i < d.numSamples; i++)
                d.outputs[0].channelBuffers32[j][i] = .5f * d.inputs[0].channelBuffers32[j][i];
        return kResultOk;
    }
    uint32 getTailSamples() override { return 0; }
};
struct Factory final : IPluginFactory {
    tresult queryInterface(const TUID, void**) override { return kNoInterface; }
    uint32 addRef() override { return 1; }
    uint32 release() override { return 1; }
    tresult getFactoryInfo(PFactoryInfo*) override { return kNotImplemented; }
    int32 countClasses() override { return 1; }
    tresult getClassInfo(int32, PClassInfo* info) override
    {
        std::strcpy(info->category, kVstAudioEffectClass);
        return kResultOk;
    }
    tresult createInstance(FIDString, FIDString id, void** obj) override
    {
        if (std::memcmp(id, IComponent_iid, 16))
            return kNoInterface;
        *obj = static_cast<IComponent*>(new Effect);
        return kResultOk;
    }
};
}
extern "C" bool ModuleEntry(void*) { return true; }
extern "C" bool ModuleExit() { return true; }
extern "C" IPluginFactory* GetPluginFactory()
{
    static Factory f;
    return &f;
}
