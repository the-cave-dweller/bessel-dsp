#include "Archive.h"
#include "Engine.h"
#include "Eq.h"
#include "Speakers.h"
#include "Store.h"
#include "Studio.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <glib.h>
#include <iostream>

namespace fs = std::filesystem;
int failures = 0;
void check(bool ok, const char* what)
{
    std::cout << (ok ? "OK   " : "FAIL ") << what << std::endl;
    failures += !ok;
}
std::string read(const fs::path& path)
{
    std::ifstream in(path);
    return std::string(std::istreambuf_iterator<char>(in), {});
}
int main(int argc, char** argv)
{
    gchar* tmp = g_dir_make_tmp("studio-XXXXXX", nullptr);
    if (!tmp)
        return 2;
    fs::path dir(tmp);
    g_free(tmp);
    {
        std::string legacy = "# raw\npeq_enable=true\npeq_bands=PEQ: 380 -3.000001 1.3 0; \nfuture_field=keep it\n";
        std::ofstream(dir / "old.conf") << legacy;
        std::ofstream(dir / "right.conf") << "ear_enable=true\near_right=PK 1000 3 1\ntest_field=b\n";
        app::Store s(app::dspDefaults());
        s.open(dir / "old.conf");
        check(s.get("peq_engine") == "legacy", "old profile uses original FIR");
        s.move(dir / "right.conf", false);
        check(s.get("ear_right") == "PK 1000 3 1" && s.get("future_field").empty(),
              "re-enable restores the destination and isolates unknown fields");
        s.move(dir / "old.conf", true);
        check(read(dir / "old.conf") == legacy, "read-only visits preserve original bytes");
        s.copyBank();
        s.selectBank(true);
        s.set("studio_trim", -4.25);
        check(s.history(-1) && s.num("studio_trim") == 0 && s.history(1) && s.num("studio_trim") == -4.25, "undo/redo");
        s.selectBank(false);
        check(s.num("studio_trim") == 0, "A/B independence");
        s.selectBank(true);
        check(s.num("studio_trim") == -4.25, "B retains changes");
        s.move(dir / "right.conf", true);
        check(!s.bankB() && !s.history(-1) && s.alternate().empty(), "banks cannot leak across outputs");
        check(read(dir/"old.conf.pre-studio")==legacy,"first edit backs up original bytes");
        s.move(dir / "old.conf", true);
        check(s.get("future_field") == "keep it" && s.get("test_field").empty() && s.num("studio_trim") == -4.25,
              "save and restore unknown fields");
        const auto preset = archive::makePreset(s.values(), dir);
        app::Values loaded;
        check(archive::presetValues(preset, loaded) == archive::Error::None && loaded["peq_engine"] == "legacy" &&
                  loaded["studio_trim"] == "-4.25",
              "studio preset roundtrip");
        const auto data = archive::makeBackup(s.values(), dir, {{"index.conf", "entry=abc"}, {"entry.conf", legacy}});
        std::vector<archive::Entry> got;
        check(archive::restoreBackup(data, dir, false, loaded, nullptr, &got) == archive::Error::None &&
                  got.size() == 2 && got[1].data == legacy,
              "profile backup preserves exact settings");
        const auto bad = archive::makeBackup(s.values(), dir, {{"../bad.conf", legacy}});
        check(archive::restoreBackup(bad, dir, false, loaded, nullptr, &got) == archive::Error::Corrupt,
              "reject profile path traversal");
    }
    {
        jdsp::Settings s;
        s.set("peq_enable", "true");
        s.set("peq_preamp", "-6");
        s.set("peq_engine", "auto");
        jdsp::Direct d;
        jdsp::EqPlan p(s, 512, 48000);
        check(d.update(p, 48000, true), "preamp works without PEQ bands");
        float l[2] = {1, 1}, r[2] = {1, 1};
        jdsp::Direct::process(&d, l, r, 2);
        check(std::abs(l[0] - .50118723) < 1e-6 && r[0] == l[0], "preamp gain in both channels");
        s.set("ear_enable", "true");
        s.set("ear_left", "PK 1000 6 1");
        s.set("peq_preamp", "0");
        d.update(jdsp::EqPlan(s, 512, 44100), 44100, true);
        float a[4410], b[4410];
        double e = 0, ref = 0;
        for (int i = 0; i < 4410; i++)
            a[i] = b[i] = float(std::sin(6.283185307179586 * i * 1000 / 44100));
        jdsp::Direct::process(&d, a, b, 4410);
        for (int i = 2205; i < 4410; i++) {
            e += a[i] * a[i];
            ref += b[i] * b[i];
        }
        check(std::abs(10 * std::log10(e / ref) - 6) < .001 && std::abs(ref - 1102.5) < .01,
              "independent EQ at 44.1 kHz");
        s.set("geq_enable", "true");
        check(!jdsp::EqPlan(s, 512, 48000).direct, "mixed EQ stays combined");
        std::string result;
        check(studio::parseEar("Filter 1: ON HPQ Fc 45 Hz Q 0.71\nFilter 2: ON NO Fc 60 Hz Q 10", result) &&
                  !studio::parseEar("HP 1 8 0", result),
              "APO extensions and validation");
        auto apo =
            eq::fromApo("Filter 1: ON LS Fc 100 Hz Gain 6 dB Q 0.70710678\nFilter 2: ON HSC Fc 8000 Hz Gain 3 dB Q 1");
        check(apo.bands.size() == 2 && std::abs(apo.bands[0].freq - 118.85022) < .001 && apo.bands[1].freq == 8000,
              "APO shelf corner and midpoint");
        check(jdsp::processingRate(88200) == 44100 && jdsp::processingRate(96000) == 48000, "internal sample rate");
    }
    {
        audio::Speakers sp;
        pa_channel_map sink{}, out{};
        pa_channel_map_init_stereo(&sink);
        check(sp.configure("5.1", 80, 48000, 512, sink, out) == 2, "stereo fallback");
        sink.channels = 6;
        sink.map[2] = PA_CHANNEL_POSITION_LFE;
        sink.map[3] = PA_CHANNEL_POSITION_FRONT_CENTER;
        sink.map[4] = PA_CHANNEL_POSITION_REAR_LEFT;
        sink.map[5] = PA_CHANNEL_POSITION_REAR_RIGHT;
        check(sp.configure("2.1", 80, 48000, 512, sink, out) == 3 && pa_channel_map_valid(&out), "valid LFE map");
        check(sp.configure("5.1", 80, 48000, 512, sink, out) == 6 && pa_channel_map_valid(&out), "valid surround map");
        float in[1024];
        std::fill_n(in, 1024, .25f);
        auto v = sp.route(in, 512) + 511 * 6;
        check(v[0] == .25 && v[1] == .25 && v[2] > .249 && v[2] < .251 && v[4] == 0,
              "front channels, bass, side cancellation");
    }
    if (argc > 1) {
        const auto bundle = dir / "Half.vst3";
#if defined(__aarch64__)
        const auto sub = bundle / "Contents/aarch64-linux";
#else
        const auto sub = bundle / "Contents/x86_64-linux";
#endif
        fs::create_directories(sub);
        fs::copy_file(argv[1], sub / "Half.so");
        jdsp::Engine engine("");
        engine.configure(48000, 512);
        check(engine.setPlugin(bundle), "trusted VST3 fixture loads");
        float buf[1024];
        std::fill_n(buf, 1024, .125f);
        engine.process(buf, 512);
        check(std::abs(buf[1023] - .0625) < .00001 && std::abs(buf[1022] - .0625) < .00001, "VST3 before limiter");
        check(!engine.setPlugin("unknown") && engine.setPlugin(""), "reject invalid bundle, unload");
    }
    if (argc>2) {
        std::vector<archive::Entry> profiles,restored;
        app::Values values=app::dspDefaults();
        for (auto& entry:fs::directory_iterator(argv[2])) {
            if (!entry.is_regular_file() || entry.path().extension()!=".conf") continue;
            profiles.push_back({entry.path().filename().string(),read(entry.path())});
        }
        auto bytes=archive::makeBackup(values,dir,profiles);
        bool ok=archive::restoreBackup(bytes,dir,false,values,nullptr,&restored)==archive::Error::None && restored.size()==profiles.size();
        for (size_t i=0;ok && i<profiles.size();i++) {
            ok=restored[i].name==profiles[i].name && restored[i].data==profiles[i].data;
            if (restored[i].name=="index.conf") continue;
            auto file=dir/("copy"+std::to_string(i)+".conf");
            std::ofstream(file)<<restored[i].data;
            app::Store store(app::dspDefaults());
            store.open(file);
            const auto all=store.values();
            store.set("studio_trim",-3.25);
            store.history(-1);store.flush();
            store.open(file);
            ok=ok && all==store.values();
        }
        check(ok && !profiles.empty(),"device files, backup, restore and edit/undo roundtrip");
        std::cout<<"Files tested "<<profiles.size()<<std::endl;
    }
    fs::remove_all(dir);
    return failures ? 1 : 0;
}
