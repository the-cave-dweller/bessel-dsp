#pragma once
#include "ParametricEq.h"
#include "Settings.h"
#include <array>

namespace jdsp
{
using Bands = std::vector<ParametricBand>;
bool earBands(const std::string& text, Bands& out);
unsigned processingRate(unsigned rate);

struct EqPlan {
    Bands common, ear[2];
    double trim = 0;
    bool direct = false;
    EqPlan(const Settings& s, unsigned block, double fs);
};

class Direct
{
    struct Section {
        Coeff c[2];
        double z1[2]{}, z2[2]{};
        void run(double& l, double& r);
    };
    struct Cascade {
        std::vector<Section> sections;
        double gain = 1;
        void tick(double& l, double& r);
        bool active() const { return !sections.empty() || gain != 1; }
    };
    Cascade now_, previous_;
    unsigned fade_ = 0;

  public:
    bool update(const EqPlan& plan, double fs, bool reset);
    bool transition(Direct& previous, bool reset);
    static void process(void* context, float* l, float* r, size_t n);
};
}
