#include "Defaults.h"
#include "Measure.h"
#include <fstream>
#include <iostream>

int main(int argc, char** argv)
{
    if (argc < 5)
        return 2;
    jdsp::Settings s;
    for (auto& v : app::dspDefaults())
        s.set(v.first, v.second);
    std::ifstream file(argv[1]);
    if (!file)
        return 3;
    auto parsed = jdsp::Settings::parse(std::string(std::istreambuf_iterator<char>(file), {}));
    for (auto& v : parsed.values())
        s.set(v.first, v.second);
    s.set("peq_engine", argv[2]);
    s.set("liveprog_enable", "false");
    const unsigned block = argc > 5 ? std::stoul(argv[5]) : 512;
    if (argc > 6) {
        jdsp::Engine e(".");
        e.configure(std::stoul(argv[6]), block);
        e.apply(s);
        std::ofstream out("render.raw", std::ios::binary);
        std::mt19937 gen(2718);
        std::vector<float> buf(block * 2);
        for (unsigned i = 0; i < 131072; i += block) {
            for (auto& x : buf)
                x = std::uniform_real_distribution<float>(-.1f, .1f)(gen);
            e.process(buf.data(), block);
            out.write((const char*)buf.data(), sizeof(float) * buf.size());
        }
        return !out.good();
    }
    const auto t = app::measureProfile(s, ".", 48000, block, std::stoul(argv[3]), std::stoi(argv[4]));
    std::cout << t.cpu << ',' << t.p99 << ',' << t.maximum << ',' << t.late << ',' << t.skipped << ',' << t.errors
              << std::endl;
}
