// Headphone correction: from a measured frequency response and a target
// curve to a short set of filters, and those as a ViPER-DDC file (.vdc),
// which is what the DDC effect plays.
#pragma once
#include <string>
#include <vector>

namespace autoeq {

struct Curve {
    std::vector<double> freq, db; // ascending frequency in Hz, level in dB
    bool empty() const { return freq.size() < 2; }
};

// Reads a curve from the text of a file. Takes the CSV files of AutoEq (a
// header with "frequency" and the column asked for) and plain tables of two
// columns, frequency and level, separated by commas, semicolons, tabs or
// spaces, with or without a header and comment lines (REW, squig.link and
// spreadsheet exports), with either decimal separator where it is not
// ambiguous. `column` names the level column when there is a header ("raw",
// "target"); empty takes the first column after the frequency.
// False when no curve of at least two points could be read.
bool parseCurve(const std::string& text, Curve& out, const std::string& column = {});

// Level at a frequency: interpolated over the logarithm of the frequency,
// flat beyond both ends.
double levelAt(const Curve& curve, double freq);

struct Options {
    double maxGain = 6;   // dB, the most the correction may raise any frequency
    int filters = 10;     // sections of the result, 1 to 24
    double lowest = 20;   // Hz, nothing is corrected below
    double highest = 20000;
};

struct Filter {
    double freq = 1000, gain = 0, q = 1; // peaking filters
};

struct Result {
    bool good = false;
    std::vector<double> freq;     // where every curve below is given: logarithmic steps from 20 Hz to 20 kHz
    std::vector<double> measured; // level-matched to the target
    std::vector<double> target;
    std::vector<double> wanted;   // the correction asked for: target minus measured, smoothed and limited
    std::vector<double> fitted;   // what the filters do, without the preamp
    std::vector<Filter> filters;
    double preamp = 0;            // dB, zero or less: room for what the filters raise
    double error = 0;             // RMS difference in dB between wanted and fitted
};

Result correct(const Curve& measured, const Curve& target, const Options& options);

// Response in dB of the filters at each frequency, at a sample rate.
std::vector<double> response(const std::vector<Filter>& filters, const std::vector<double>& freq, double rate = 48000);

// The filters as the text of a .vdc file, with the preamp in it.
std::string toVdc(const std::vector<Filter>& filters, double preamp);
// Response in dB of the text of a .vdc file at 44100 or 48000 Hz, for
// checks and previews. False when it cannot be read.
bool vdcResponse(const std::string& vdc, double rate, const std::vector<double>& freq, std::vector<double>& db);

} // namespace autoeq
