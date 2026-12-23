// The previews of the equalizers, shared by the cards and their editors.
#pragma once
#include "Eq.h"
#include "Surface.h"
#include <functional>

namespace ui {

// Draws the bands with a quick curve now and the exact one a moment later.
void showBands(Surface* surface, const std::vector<double>& freqs, const std::vector<double>& gains,
               std::function<std::vector<double>()> exact);
// The response of the engine for the fixed band equalizers: "fir", "iir" or "comp".
std::vector<double> engineCurve(const char* kind, int type, const std::vector<double>& freqs, const std::vector<double>& gains,
                                const std::vector<double>& at);

Surface* graphicSurface(int height);
void showGraphic(Surface* surface, std::vector<eq::Node> nodes);
Surface* parametricSurface(int height);
void showParametric(Surface* surface, std::vector<eq::Band> bands, double preamp);

} // namespace ui
