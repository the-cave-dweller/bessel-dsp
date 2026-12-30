// Text formats of the equalizers and the curves that preview them, with the
// rules of the mobile app.
#pragma once
#include <string>
#include <utility>
#include <vector>

namespace eq {

struct Node { double freq = 1000, gain = 0; };
struct Band { double freq = 1000, gain = 0, q = 1.41; int type = 0; }; // 0 peaking, 1 low shelf, 2 high shelf

std::vector<Node> parseGraphic(const std::string& text);   // "GraphicEQ: f g; f g; ..."
std::string formatGraphic(const std::vector<Node>& nodes);
std::vector<Band> parseParametric(const std::string& text); // "PEQ: f g q type; ..."
std::string formatParametric(const std::vector<Band>& bands);

// The text of Equalizer APO, which AutoEq and most tools write.
struct Apo { std::vector<Band> bands; double preamp = 0; int skipped = 0, disabled = 0, converted = 0, commands = 0; bool hasPreamp=false; };
std::string toApo(const std::vector<Band>& bands, double preamp);
Apo fromApo(const std::string& text);

// "f1;f2;...;g1;g2;..." of the fixed band equalizers.
bool parseBands(const std::string& text, size_t count, std::vector<double>& freqs, std::vector<double>& gains);
std::string formatBands(const std::vector<double>& freqs, const std::vector<double>& gains);

// Curves, in dB at the frequencies `at`.
std::vector<double> pchip(const std::vector<double>& xs, const std::vector<double>& ys, const std::vector<double>& at);
std::vector<double> bandsQuick(const std::vector<double>& freqs, const std::vector<double>& gains, const std::vector<double>& at);
std::vector<double> nodesCurve(const std::vector<Node>& sorted, const std::vector<double>& at);
std::vector<double> parametricCurve(const std::vector<Band>& bands, double preamp, const std::vector<double>& at, double fs = 48000);

// The presets of the 15 band equalizer: text key and gains.
const std::vector<std::pair<const char*, std::vector<double>>>& presets();

} // namespace eq
