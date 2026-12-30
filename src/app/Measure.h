#pragma once
#include "Engine.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <random>
#include <thread>

namespace app
{
struct Timing {
    double cpu = 0, p99 = 0, maximum = 0;
    unsigned late = 0, skipped = 0, errors = 0;
};
inline Timing measureProfile(const jdsp::Settings& settings, const std::string& root, unsigned rate, unsigned block,
                             unsigned count, bool paced = false)
{
    using Clock = std::chrono::steady_clock;
    Timing t;
    jdsp::Engine engine(root, [&](const jdsp::Event& e) {
        using K = jdsp::EventKind;
        if (e.kind == K::FileMissing || e.kind == K::ConvolverError || e.kind == K::DdcError)
            t.errors++;
    });
    if (!engine.configure(rate, block)) {
        t.errors++;
        return t;
    }
    engine.apply(settings);
    std::mt19937 random(228);
    std::vector<float> src(block * 128 * 2), buf(block * 2);
    for (auto& x : src)
        x = std::uniform_real_distribution<float>(-.1f, .1f)(random);
    std::vector<double> times;
    times.reserve(count);
    auto period = std::chrono::duration<double>(double(block) / rate);
    auto cpu = [] {
        timespec ts{};
        clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
        return double(ts.tv_sec) * 1e6 + ts.tv_nsec * .001;
    };
    auto start = Clock::now();
    for (unsigned i = 0; i < count + 24; i++) {
        if (paced)
            std::this_thread::sleep_until(start + i * period);
        std::copy_n(src.data() + i % 128 * block * 2, block * 2, buf.data());
        const double c0 = cpu();
        const auto t0 = Clock::now();
        engine.process(buf.data(), block);
        const auto dt = Clock::now() - t0;
        const double spent = cpu() - c0;
        if (i < 24)
            continue;
        t.cpu += spent;
        times.push_back(std::chrono::duration<double, std::micro>(dt).count());
        if (dt > period)
            ++t.late;
    }
    t.cpu /= count;
    t.skipped = engine.skippedBlocks();
    std::sort(times.begin(), times.end());
    t.p99 = times[std::size_t(std::ceil(.99 * count)) - 1];
    t.maximum = times.back();
    return t;
}
}
