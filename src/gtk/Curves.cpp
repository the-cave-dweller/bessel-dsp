#include "Curves.h"
#include "Core.h"
#include "Engine.h"
#include <algorithm>

namespace ui {

namespace {

struct Job {
    Surface* surface;
    guint* slot;
    std::function<std::vector<double>()> exact;
};

const std::vector<double> kNoFreqs = {30, 100, 300, 1000, 3000, 10000};
const std::vector<double> kNoGains = {0, 0, 0, 0, 0, 0};

} // namespace

std::vector<double> engineCurve(const char* kind, int type, const std::vector<double>& freqs, const std::vector<double>& gains,
                                const std::vector<double>& at)
{
    const std::vector<float> r = jdsp::response(kind, type, freqs, gains, at);
    return std::vector<double>(r.begin(), r.end());
}

void showBands(Surface* surface, const std::vector<double>& freqs, const std::vector<double>& gains,
               std::function<std::vector<double>()> exact)
{
    surface->set(freqs, gains, eq::bandsQuick(freqs, gains, surface->at()));
    if (!exact)
        return;
    // Designing the filter takes a few milliseconds: only for the position
    // where the finger rests.
    GObject* widget = G_OBJECT(surface->widget());
    auto* slot = static_cast<guint*>(g_object_get_data(widget, "jd-refine"));
    if (!slot) {
        slot = new guint(0);
        g_object_set_data_full(widget, "jd-refine", slot, [](gpointer data) {
            auto* id = static_cast<guint*>(data);
            if (*id)
                g_source_remove(*id);
            delete id;
        });
    }
    if (*slot)
        g_source_remove(*slot);
    *slot = g_timeout_add_full(G_PRIORITY_DEFAULT_IDLE, 45, [](gpointer data) -> gboolean {
        auto* job = static_cast<Job*>(data);
        *job->slot = 0;
        const std::vector<double> r = job->exact();
        if (!r.empty())
            job->surface->setResponse(r);
        return G_SOURCE_REMOVE;
    }, new Job{surface, slot, std::move(exact)}, [](gpointer data) { delete static_cast<Job*>(data); });
}

Surface* graphicSurface(int height)
{
    Surface::Spec spec;
    spec.height = height;
    spec.high = 24000;
    return Surface::create(spec);
}

void showGraphic(Surface* surface, std::vector<eq::Node> nodes)
{
    std::sort(nodes.begin(), nodes.end(), [](const eq::Node& a, const eq::Node& b) { return a.freq < b.freq; });
    std::vector<double> freqs, gains;
    for (const eq::Node& n : nodes) {
        freqs.push_back(n.freq);
        gains.push_back(n.gain);
    }
    surface->fit(gains, 15);
    if (nodes.empty())
        surface->set(kNoFreqs, kNoGains, std::vector<double>(surface->at().size(), 0.0));
    else
        surface->set(freqs, gains, eq::nodesCurve(nodes, surface->at()));
}

Surface* parametricSurface(int height)
{
    Surface::Spec spec;
    spec.height = height;
    return Surface::create(spec);
}

void showParametric(Surface* surface, std::vector<eq::Band> bands, double preamp)
{
    std::sort(bands.begin(), bands.end(), [](const eq::Band& a, const eq::Band& b) { return a.freq < b.freq; });
    const std::vector<double> curve = eq::parametricCurve(bands, preamp, surface->at(), app::core().dsp.get("peq_engine")=="legacy"?48000:jdsp::processingRate(app::core().status().rate));
    surface->fit(curve, 15);
    if (bands.empty()) {
        surface->set(kNoFreqs, kNoGains, curve);
        return;
    }
    std::vector<double> freqs, gains;
    for (const eq::Band& b : bands) {
        freqs.push_back(b.freq);
        gains.push_back(b.gain);
    }
    surface->set(freqs, gains, curve);
}

} // namespace ui
