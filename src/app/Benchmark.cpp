#include "Benchmark.h"
#include "Defaults.h"
#include "Engine.h"
#include "Paths.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <random>
#include <vector>

namespace fs = std::filesystem;

namespace app {

namespace {

std::string firstFile(const std::string& folder, const char* extension)
{
    std::error_code ec;
    std::vector<std::string> names;
    for (const auto& entry : fs::directory_iterator(paths::assets() + "/" + folder, ec))
        if (entry.path().extension() == extension)
            names.push_back(entry.path().filename().string());
    std::sort(names.begin(), names.end());
    return names.empty() ? std::string() : folder + "/" + names.front();
}

struct Result {
    double average = 0, worst = 0; // share of the time of a block
};

Result measure(const jdsp::Settings& settings, unsigned block)
{
    const double rate = 48000;
    jdsp::Engine engine(paths::assets());
    engine.configure(rate, block);
    engine.apply(settings);

    std::mt19937 random(1);
    std::uniform_real_distribution<float> noise(-0.25f, 0.25f);
    std::vector<float> buffer((size_t)block * 2);
    const unsigned warm = (unsigned)(rate * 0.5 / block), blocks = (unsigned)(rate * 4 / block);
    const double period = block / rate;
    Result r;
    double total = 0;
    for (unsigned i = 0; i < warm + blocks; i++) {
        for (float& sample : buffer)
            sample = noise(random);
        const auto t0 = std::chrono::steady_clock::now();
        engine.process(buffer.data(), block);
        const double spent = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        if (i < warm)
            continue;
        total += spent;
        r.worst = std::max(r.worst, spent / period);
    }
    r.average = total / (blocks * period);
    return r;
}

} // namespace

int benchmark()
{
    jdsp::Settings light, usual, heavy;
    for (const auto& entry : dspDefaults()) {
        light.set(entry.first, entry.second);
        usual.set(entry.first, entry.second);
        heavy.set(entry.first, entry.second);
    }
    for (jdsp::Settings* s : {&light, &usual, &heavy}) {
        s->set("eq_enable", "true");
        s->set("eq_bands", "25.0;40.0;63.0;100.0;160.0;250.0;400.0;630.0;1000.0;1600.0;2500.0;4000.0;6300.0;10000.0;16000.0;"
                           "4;3;2;1;0;0;0;0;0;0;0;1;2;3;4");
        s->set("bass_enable", "true");
    }
    for (jdsp::Settings* s : {&usual, &heavy}) {
        s->set("magma_enable", "true");
        s->set("clarity_enable", "true");
        s->set("stereowide_enable", "true");
        s->set("reverb_enable", "true");
        s->set("tube_enable", "true");
        s->set("bs2b_crossfeed_enable", "true");
    }
    heavy.set("compander_enable", "true");
    heavy.set("compander_response", "95.0;200.0;400.0;800.0;1600.0;3400.0;7500.0;0.2;0.1;0;-0.1;0;0.1;0.2");
    heavy.set("geq_enable", "true");
    heavy.set("geq_nodes", "GraphicEQ: 30 3; 100 1; 1000 0; 8000 2; 16000 4;");
    heavy.set("convolver_enable", "true");
    heavy.set("convolver_file", firstFile("Convolver", ".irs"));
    heavy.set("ddc_enable", "true");
    heavy.set("ddc_file", firstFile("DDC", ".vdc"));

    const struct { const char* name; const jdsp::Settings* settings; } cases[] = {
        {"equalizer and bass", &light}, {"plus enhancers, reverb, widening, tube", &usual}, {"every effect", &heavy}};
    const struct { const char* name; unsigned block; } sizes[] = {{"short", 256}, {"balanced", 512}, {"long", 2048}};

    std::printf("BesselDSP %s, 48 kHz stereo, one core. Share of the time of each block.\n\n", APP_VERSION);
    std::printf("%-42s %-10s %8s %8s\n", "effects", "buffer", "average", "worst");
    double worstUsual[3] = {0, 0, 0};
    for (const auto& c : cases) {
        for (int i = 0; i < 3; i++) {
            const Result r = measure(*c.settings, sizes[i].block);
            std::printf("%-42s %-10s %7.1f%% %7.1f%%\n", c.name, sizes[i].name, r.average * 100, r.worst * 100);
            std::fflush(stdout);
            if (c.settings == &usual)
                worstUsual[i] = r.worst;
        }
    }
    // Half of the block leaves room for the rest of the phone.
    int pick = 2;
    for (int i = 2; i >= 0; i--)
        if (worstUsual[i] < 0.5)
            pick = i;
    std::printf("\nSuggested buffer for this device: %s%s\n", sizes[pick].name,
                worstUsual[pick] >= 0.5 ? " (and few effects at once: it is slow for all of them)" : "");
    return 0;
}

} // namespace app
