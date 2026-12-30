#pragma once
#include <memory>
#include <string>
namespace jdsp
{
// A locally selected stereo audio effect. Paths never come from settings or archives.
class Plugin
{
    struct Instance;
    std::unique_ptr<Instance> impl_;

  public:
    Plugin();
    ~Plugin();
    bool load(const std::string& bundle, double rate, unsigned block);
    static void process(void* plugin, float* l, float* r, size_t n);
};
}
