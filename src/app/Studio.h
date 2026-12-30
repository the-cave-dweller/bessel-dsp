#pragma once
#include "Store.h"
#include <array>
namespace studio
{
struct Plot {
    std::array<std::vector<double>, 2> db, phase, delay;
    std::string label;
    double peak = -120, rms = 0;
};
unsigned rate();
unsigned block();
Plot preview(const app::Values& values, unsigned rate, unsigned block);
std::string summary(const std::string& key);
void headroom();
bool match();
bool parseEar(const std::string& input, std::string& result);
int worker(bool measure);
using Callback = std::function<void(Plot, std::string)>;
void analyze(bool measure, Callback callback);
}
