#include "Correction.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <utility>

namespace autoeq {

namespace {

constexpr double pi = 3.14159265358979323846;
constexpr double ln10 = 2.30258509299404568402;

double clampTo(double x, double low, double high) { return std::min(std::max(x, low), high); }

// ---- Reading curves -------------------------------------------------------

bool isSpace(char c) { return c == ' ' || c == '\t'; }
bool isDigit(char c) { return c >= '0' && c <= '9'; }

std::string trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && isSpace(s[a])) a++;
    while (b > a && isSpace(s[b - 1])) b--;
    return s.substr(a, b - a);
}

std::string lower(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}

// Reads a number at `begin` and leaves `begin` after it. Not strtod, which
// follows the decimal separator of the locale: files do not.
bool readNumber(const char*& begin, const char* end, double& value)
{
    const auto r = std::from_chars(begin != end && *begin == '+' ? begin + 1 : begin, end, value);
    if (r.ec != std::errc() || !std::isfinite(value)) return false;
    begin = r.ptr;
    return true;
}

bool cellNumber(std::string s, double& value)
{
    s = lower(trim(s));
    for (const char* unit : {"hz", "db"})
        if (s.size() > 2 && s.compare(s.size() - 2, 2, unit) == 0) s = trim(s.substr(0, s.size() - 2));
    // With both separators in one number the last is the decimal one and the
    // other groups thousands.
    const size_t comma = s.rfind(','), dot = s.rfind('.');
    if (comma != std::string::npos) {
        const bool decimal = dot == std::string::npos || comma > dot;
        if (decimal && s.find(',') != comma) return false;
        std::string t;
        for (char c : s) {
            if (c == (decimal ? '.' : ',')) continue;
            t += c == ',' ? '.' : c;
        }
        s = t;
    }
    const char *p = s.data(), *end = p + s.size();
    return readNumber(p, end, value) && p == end;
}

std::vector<std::string> split(const std::string& line, char separator)
{
    std::vector<std::string> out;
    size_t at = 0;
    while (true) {
        const size_t next = line.find(separator, at);
        out.push_back(trim(line.substr(at, next == std::string::npos ? next : next - at)));
        if (next == std::string::npos) return out;
        at = next + 1;
    }
}

std::vector<std::string> words(const std::string& line)
{
    std::vector<std::string> out;
    for (size_t i = 0; i < line.size();) {
        while (i < line.size() && isSpace(line[i])) i++;
        const size_t start = i;
        while (i < line.size() && !isSpace(line[i])) i++;
        if (i > start) out.push_back(line.substr(start, i - start));
    }
    return out;
}

// The separator is chosen line by line. A comma is the hard case: in a line
// with semicolons it can only be a decimal one, and so it is inside words that
// are all numbers ("20,5 -3,2"). With commas alone it separates cells:
// "20,5,-3,2" cannot be told apart and is read as four of them.
std::vector<std::string> cells(const std::string& line)
{
    if (line.find(';') != std::string::npos) return split(line, ';');
    const bool comma = line.find(',') != std::string::npos, tab = line.find('\t') != std::string::npos;
    if (!comma) return tab ? split(line, '\t') : words(line);
    const auto byWord = words(line);
    double x;
    const bool decimal = byWord.size() > 1 && std::all_of(byWord.begin(), byWord.end(), [&](const std::string& w) {
        return isDigit(w.back()) && w.front() != ',' && cellNumber(w, x);
    });
    return decimal ? byWord : split(line, ',');
}

// Removes the quotes of spreadsheet cells; a decimal comma inside them would
// otherwise turn into a separator.
std::string unquoted(const std::string& line)
{
    std::string out;
    bool inside = false;
    for (char c : line) {
        if (c == '"') inside = !inside;
        else out += inside && c == ',' ? '.' : c;
    }
    return out;
}

} // namespace

bool parseCurve(const std::string& text, Curve& out, const std::string& column)
{
    out = {};
    const std::string wantedColumn = lower(trim(column));
    size_t freqColumn = 0, levelColumn = 1;
    bool named = false; // the header in use says "frequency"
    bool found = true;  // the column asked for exists
    std::vector<std::pair<double, double>> points;

    size_t at = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
    while (at < text.size()) {
        const size_t end = std::min(text.find_first_of("\r\n", at), text.size());
        std::string line = trim(text.substr(at, end - at));
        at = end + 1;
        if (line.empty() || line[0] == '*' || line[0] == '#' || line[0] == ';') continue;
        // A line in quotes is a comment unless its cells turn out to be
        // numbers or the names of the columns.
        const bool quoted = line[0] == '"';
        if (line.find('"') != std::string::npos) line = trim(unquoted(line));
        if (line.empty()) continue;

        const auto row = cells(line);
        double freq = 0, level = 0;
        if (freqColumn < row.size() && levelColumn < row.size() && cellNumber(row[freqColumn], freq)
            && cellNumber(row[levelColumn], level)) {
            if (freq > 0) points.emplace_back(freq, level);
            continue;
        }
        // Text before the first point is a title or the header. The one that
        // names the frequency wins, else the last.
        double x;
        if (!points.empty() || row.size() < 2 || cellNumber(row[0], x)) continue;
        size_t f = 0;
        while (f < row.size()) {
            const std::string name = lower(row[f]);
            if (name.find("freq") != std::string::npos || name == "hz" || name == "f") break;
            f++;
        }
        const bool names = f < row.size();
        if ((named || quoted) && !names) continue;
        named = names;
        freqColumn = names ? f : 0;
        levelColumn = freqColumn + 1 < row.size() ? freqColumn + 1 : 0;
        found = true;
        if (!wantedColumn.empty()) {
            size_t i = 0;
            while (i < row.size() && lower(row[i]) != wantedColumn) i++;
            if (i < row.size()) levelColumn = i;
            // Measuring programs call the measurement "SPL" or "dB", so for
            // "raw" the first level will do. Any other name asks for something
            // in particular: handing out the measurement as the "target" would
            // give a correction of nothing.
            else found = wantedColumn == "raw";
        }
    }
    if (!found) return false;

    std::stable_sort(points.begin(), points.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (size_t i = 0; i < points.size();) {
        double sum = 0;
        size_t j = i;
        for (; j < points.size() && points[j].first <= points[i].first * (1 + 1e-9); j++) sum += points[j].second;
        out.freq.push_back(points[i].first);
        out.db.push_back(sum / double(j - i));
        i = j;
    }
    if (!out.empty()) return true;
    out = {};
    return false;
}

double levelAt(const Curve& curve, double freq)
{
    const size_t n = std::min(curve.freq.size(), curve.db.size());
    if (!n) return 0;
    if (!(freq > curve.freq[0])) return curve.db[0];
    if (freq >= curve.freq[n - 1]) return curve.db[n - 1];
    const auto begin = curve.freq.begin();
    const size_t i = size_t(std::upper_bound(begin, begin + std::ptrdiff_t(n), freq) - begin);
    const double t = std::log(freq / curve.freq[i - 1]) / std::log(curve.freq[i] / curve.freq[i - 1]);
    return curve.db[i - 1] + t * (curve.db[i] - curve.db[i - 1]);
}

namespace {

// ---- Filters --------------------------------------------------------------

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; // a0 = 1
};

// Peaking filter of the RBJ cookbook, from its alpha.
Biquad peaking(double freq, double gain, double alpha, double rate)
{
    const double a = std::pow(10, gain / 40), c = -2 * std::cos(2 * pi * freq / rate), a0 = 1 + alpha / a;
    return {(1 + alpha * a) / a0, c / a0, (1 - alpha * a) / a0, c / a0, (1 - alpha / a) / a0};
}

Biquad peaking(const Filter& f, double rate)
{
    // There is no filter centred at half the sample rate or above.
    const double freq = clampTo(f.freq, 1e-3, 0.499 * rate);
    return peaking(freq, f.gain, std::sin(2 * pi * freq / rate) / (2 * std::max(f.q, 1e-3)), rate);
}

// |b0 + b1/z + b2/z^2|^2 written in sin^2(w/2): with cosines the bass would be
// the difference of nearly equal numbers.
double squared(double b0, double b1, double b2, double phi)
{
    const double sum = b0 + b1 + b2;
    return sum * sum - 4 * (b0 * b1 + 4 * b0 * b2 + b1 * b2) * phi + 16 * b0 * b2 * phi * phi;
}

double levelOf(const Biquad& s, double freq, double rate)
{
    const double w = std::sin(pi * clampTo(freq, 0, rate / 2) / rate), phi = w * w;
    const double num = squared(s.b0, s.b1, s.b2, phi), den = squared(1, s.a1, s.a2, phi);
    return 10 * std::log10(std::max(num, 1e-30) / std::max(den, 1e-30));
}

// ---- Fitting --------------------------------------------------------------

constexpr size_t gridPoints = 240; // 20 Hz to 20 kHz in steps of 1/24 octave
constexpr double fitRate = 48000;
constexpr double minFreq = 20, maxFreq = 16000, minQ = 0.3, maxQ = 6, minGain = -20;
using Row = std::array<double, gridPoints>;

// Four sums side by side, which the compiler can turn into vector
// instructions; it may not reorder a single one. Most of the time goes here.
double dot(const Row& a, const Row& b)
{
    static_assert(gridPoints % 4 == 0);
    double sum[4] = {};
    for (size_t i = 0; i < gridPoints; i += 4)
        for (size_t k = 0; k < 4; k++) sum[k] += a[i + k] * b[i + k];
    return sum[0] + sum[1] + sum[2] + sum[3];
}

double gridFreq(size_t i) { return i + 1 == gridPoints ? 20000 : 20 * std::pow(1000, double(i) / double(gridPoints - 1)); }

// Damped least squares (Levenberg-Marquardt) over the frequency, gain and Q of
// all filters at once. Levels in dB add up, so each filter only has to know
// its own derivatives, which makes this cheap enough to repeat after every
// filter that is added.
class Fitter {
public:
    Fitter(const std::vector<double>& wanted, const std::vector<double>& weight, double maxGain)
        : wanted_(wanted), weight_(weight), maxGain_(maxGain)
    {
        for (size_t i = 0; i < gridPoints; i++) {
            const double w = 2 * pi * gridFreq(i) / fitRate, half = std::sin(w / 2), whole = std::sin(w);
            phi_[i] = half * half;
            sine_[i] = whole * whole;
        }
    }

    std::vector<Filter> run(int count) const
    {
        std::vector<Filter> best;
        for (int i = 0; i < count && add(best); i++) refine(best, 12);
        double cost = refine(best, 60);
        // The greedy order can leave a filter where it is of little use: move
        // each to where most is missing, and keep it there if that helps.
        for (size_t i = 0; i < best.size(); i++) {
            std::vector<Filter> other = best;
            other.erase(other.begin() + std::ptrdiff_t(i));
            refine(other, 6);
            if (!add(other)) continue;
            const double c = refine(other, 25);
            if (c < cost * 0.995) {
                cost = c;
                best = other;
            }
        }
        refine(best, 60);
        return best;
    }

private:
    // Level of one filter over the grid and, when asked for, its derivatives by
    // the logarithm of the frequency, the gain and the logarithm of Q.
    void evaluate(const Filter& f, Row& level, Row* slopes) const
    {
        const double w0 = 2 * pi * f.freq / fitRate, s0 = std::sin(w0), half = std::sin(w0 / 2), phi0 = half * half;
        const double alpha = s0 / (2 * f.q), a2 = std::pow(10, f.gain / 20), turn = w0 * std::cos(w0) / s0;
        for (size_t i = 0; i < gridPoints; i++) {
            const double d = 2 * (phi0 - phi_[i]), dd = d * d, s = alpha * alpha * sine_[i];
            const double num = dd + s * a2, den = dd + s / a2;
            level[i] = 10 / ln10 * std::log(num / den);
            if (!slopes) continue;
            const double up = s * a2 / num, down = s / a2 / den;
            slopes[0][i] = 10 / ln10 * (2 * d * s0 * w0 * (1 / num - 1 / den) + 2 * turn * (up - down));
            slopes[1][i] = (up + down) / 2;
            slopes[2][i] = -20 / ln10 * (up - down);
        }
    }

    // What the filters raise above the limit counts three times over: the
    // headroom was chosen by the user, and ripple should fall below it.
    double excess(double fitted) const { return 3 * std::max(0.0, fitted - maxGain_); }

    // Keeps large filters from cancelling each other for a tiny gain in fit.
    static constexpr double ridge = 0.02;

    double costOf(const std::vector<Filter>& filters, Row& fitted) const
    {
        fitted.fill(0);
        double sum = 0;
        Row level;
        for (const Filter& f : filters) {
            evaluate(f, level, nullptr);
            for (size_t i = 0; i < gridPoints; i++) fitted[i] += level[i];
            sum += ridge * f.gain * f.gain;
        }
        for (size_t i = 0; i < gridPoints; i++) {
            const double e = wanted_[i] - fitted[i], x = excess(fitted[i]);
            sum += weight_[i] * e * e + x * x;
        }
        return sum;
    }

    double refine(std::vector<Filter>& filters, int rounds) const
    {
        Row fitted;
        double now = costOf(filters, fitted), damping = 1e-2;
        const size_t n = filters.size() * 3;
        if (!n) return now;
        std::vector<Row> slope(n);
        std::vector<double> normal(n * n), side(n), matrix, step;
        for (int round = 0; round < rounds; round++) {
            Row level, error, weight;
            for (size_t k = 0; k < filters.size(); k++) evaluate(filters[k], level, &slope[k * 3]);
            for (size_t i = 0; i < gridPoints; i++) {
                const double x = excess(fitted[i]);
                error[i] = weight_[i] * (wanted_[i] - fitted[i]) - 3 * x;
                weight[i] = weight_[i] + (x > 0 ? 9 : 0);
            }
            for (size_t r = 0; r < n; r++) {
                Row weighted;
                for (size_t i = 0; i < gridPoints; i++) weighted[i] = slope[r][i] * weight[i];
                side[r] = dot(error, slope[r]);
                for (size_t c = 0; c <= r; c++) normal[r * n + c] = dot(weighted, slope[c]);
            }
            for (size_t k = 0; k < filters.size(); k++) {
                const size_t g = k * 3 + 1;
                side[g] -= ridge * filters[k].gain;
                normal[g * n + g] += ridge;
            }
            // A value at its limit that would go beyond it stays out of this step.
            for (size_t r = 0; r < n; r++) {
                if (!pinned(filters[r / 3], r % 3, side[r])) continue;
                for (size_t c = 0; c < n; c++) normal[std::max(r, c) * n + std::min(r, c)] = 0;
                normal[r * n + r] = 1;
                side[r] = 0;
            }

            const double before = now;
            bool better = false;
            for (int attempt = 0; attempt < 6 && !better; attempt++) {
                matrix = normal;
                step = side;
                for (size_t r = 0; r < n; r++) matrix[r * n + r] += damping * matrix[r * n + r] + 1e-6;
                if (solve(matrix, step, n)) {
                    std::vector<Filter> next = filters;
                    for (size_t k = 0; k < next.size(); k++) {
                        // Half an octave at most: the slopes say nothing about what is further away.
                        Filter& f = next[k];
                        f.freq = clampTo(f.freq * std::exp(clampTo(step[k * 3], -0.35, 0.35)), minFreq, maxFreq);
                        f.gain = clampTo(f.gain + step[k * 3 + 1], minGain, maxGain_);
                        f.q = clampTo(f.q * std::exp(clampTo(step[k * 3 + 2], -0.7, 0.7)), minQ, maxQ);
                    }
                    Row nextFitted;
                    const double c = costOf(next, nextFitted);
                    if (c < now) {
                        better = true;
                        now = c;
                        filters = std::move(next);
                        fitted = nextFitted;
                    }
                }
                damping = clampTo(better ? damping * 0.3 : damping * 5, 1e-7, 1e7);
            }
            if (!better || before - now < 1e-4 * before) break;
        }
        return now;
    }

    bool pinned(const Filter& f, size_t which, double direction) const
    {
        const double value = which == 0 ? f.freq : which == 1 ? f.gain : f.q;
        const double low = which == 0 ? minFreq : which == 1 ? minGain : minQ;
        const double high = which == 0 ? maxFreq : which == 1 ? maxGain_ : maxQ;
        return (value <= low && direction < 0) || (value >= high && direction > 0);
    }

    // Cholesky, on the lower triangle; the answer replaces `x`.
    static bool solve(std::vector<double>& m, std::vector<double>& x, size_t n)
    {
        for (size_t r = 0; r < n; r++) {
            for (size_t c = 0; c <= r; c++) {
                double sum = m[r * n + c];
                for (size_t k = 0; k < c; k++) sum -= m[r * n + k] * m[c * n + k];
                if (r != c) m[r * n + c] = sum / m[c * n + c];
                else if (sum > 0) m[r * n + r] = std::sqrt(sum);
                else return false;
            }
        }
        for (size_t r = 0; r < n; r++) {
            for (size_t k = 0; k < r; k++) x[r] -= m[r * n + k] * x[k];
            x[r] /= m[r * n + r];
        }
        for (size_t r = n; r-- > 0;) {
            for (size_t k = r + 1; k < n; k++) x[r] -= m[k * n + r] * x[k];
            x[r] /= m[r * n + r];
        }
        return true;
    }

    // One more filter, on the lobe of the remaining error that weighs most.
    // False when nothing worth a filter is left.
    bool add(std::vector<Filter>& filters) const
    {
        Row fitted, rest;
        costOf(filters, fitted);
        for (size_t i = 0; i < gridPoints; i++) rest[i] = (wanted_[i] - fitted[i]) * std::sqrt(weight_[i]);
        double most = 0;
        Filter chosen;
        for (size_t i = 0; i < gridPoints;) {
            size_t end = i, peak = i;
            double energy = 0;
            for (; end < gridPoints && (rest[end] > 0) == (rest[i] > 0); end++) {
                energy += rest[end] * rest[end];
                if (std::fabs(rest[end]) > std::fabs(rest[peak])) peak = end;
            }
            const double height = std::fabs(rest[peak]);
            if (height > 0.05 && energy > most && (rest[peak] < 0 || maxGain_ > 0)) {
                most = energy;
                size_t a = peak, b = peak;
                while (a > i && std::fabs(rest[a]) > height / 2) a--;
                while (b + 1 < end && std::fabs(rest[b]) > height / 2) b++;
                const double octaves = std::max(double(b - a), 2.0) / 24;
                chosen.freq = clampTo(gridFreq(peak), minFreq, maxFreq);
                chosen.gain = clampTo(rest[peak], minGain, maxGain_);
                chosen.q = clampTo(1 / (2 * std::sinh(std::log(2) / 2 * octaves)), minQ, maxQ);
            }
            i = end;
        }
        if (most <= 0) return false;
        filters.push_back(chosen);
        return true;
    }

    const std::vector<double>& wanted_;
    const std::vector<double>& weight_;
    double maxGain_;
    Row phi_, sine_; // of the grid: sin^2(w/2) and sin^2(w)
};

// Width in octaves of the window of the smoothing. Above some 8 kHz a measurement changes
// with how the headphone sits on the head or the coupler: only its general
// level is worth correcting.
double smoothingWidth(double freq)
{
    constexpr double fine = 1.0 / 12, coarse = 2, from = 6000, to = 9000;
    const double t = clampTo(std::log(freq / from) / std::log(to / from), 0, 1);
    return fine * std::pow(coarse / fine, t);
}

} // namespace

std::vector<double> response(const std::vector<Filter>& filters, const std::vector<double>& freq, double rate)
{
    std::vector<double> out(freq.size(), 0.0);
    for (const Filter& f : filters) {
        const Biquad s = peaking(f, rate);
        for (size_t i = 0; i < freq.size(); i++) out[i] += levelOf(s, freq[i], rate);
    }
    return out;
}

Result correct(const Curve& measured, const Curve& target, const Options& options)
{
    Result r;
    if (measured.empty() || target.empty() || measured.freq.size() != measured.db.size() || target.freq.size() != target.db.size())
        return r;
    // Both curves have to cover the band where their levels are matched; with
    // less, any correction would only reflect a guess of the level.
    constexpr double matchLow = 300, matchHigh = 3000;
    const double first = std::max(measured.freq.front(), target.freq.front());
    const double last = std::min(measured.freq.back(), target.freq.back());
    if (!(first > 0) || first > matchLow || last < matchHigh) return r;
    const double lowest = clampTo(options.lowest, 20, 20000), highest = clampTo(options.highest, 20, 20000);
    if (!(lowest < highest)) return r;
    const double maxGain = clampTo(options.maxGain, 0, 20);

    const size_t n = gridPoints;
    r.freq.resize(n);
    r.measured.resize(n);
    r.target.resize(n);
    r.wanted.assign(n, 0);
    double offset = 0;
    int matched = 0;
    for (size_t i = 0; i < n; i++) {
        const double f = r.freq[i] = gridFreq(i);
        r.measured[i] = levelAt(measured, f);
        r.target[i] = levelAt(target, f);
        if (f < matchLow || f > matchHigh) continue;
        offset += r.target[i] - r.measured[i];
        matched++;
    }
    offset /= matched;
    for (double& level : r.measured) level += offset;

    // The difference is taken in finer steps than the result, so that narrow
    // ripple is averaged and not sampled. Where one of the curves ends it keeps
    // its last value: past that point only the other curve would shape it.
    constexpr size_t fine = 4;
    std::vector<double> difference((n - 1) * fine + 1);
    const double octave = double(difference.size() - 1) / std::log2(1000);
    for (size_t i = 0; i < difference.size(); i++) {
        const double f = clampTo(20 * std::exp2(double(i) / octave), first, last);
        difference[i] = levelAt(target, f) - levelAt(measured, f) - offset;
    }
    std::vector<double> weight(n, 0.25); // outside the range zero is wanted, but matters less
    for (size_t i = 0; i < n; i++) {
        if (r.freq[i] < lowest || r.freq[i] > highest) continue;
        const double half = smoothingWidth(r.freq[i]) / 2 * octave;
        const std::ptrdiff_t centre = std::ptrdiff_t(i * fine), reach = std::ptrdiff_t(half);
        const std::ptrdiff_t from = std::max<std::ptrdiff_t>(0, centre - reach);
        const std::ptrdiff_t to = std::min(std::ptrdiff_t(difference.size()) - 1, centre + reach);
        // At the top end this turns a steep fall into a gentle one, which is
        // all that filters centred up to 16 kHz can follow without piling up
        // against each other.
        double sum = 0, total = 0;
        for (std::ptrdiff_t k = from; k <= to; k++) {
            const double w = 1 + std::cos(pi * double(k - centre) / (half + 1));
            sum += w * difference[size_t(k)];
            total += w;
        }
        r.wanted[i] = std::min(sum / total, maxGain);
        weight[i] = 1;
    }

    r.filters = Fitter(r.wanted, weight, maxGain).run(std::min(std::max(options.filters, 1), 24));
    r.filters.erase(std::remove_if(r.filters.begin(), r.filters.end(), [](const Filter& f) { return std::fabs(f.gain) < 0.1; }),
                    r.filters.end());
    std::sort(r.filters.begin(), r.filters.end(), [](const Filter& a, const Filter& b) { return a.freq < b.freq; });

    r.fitted = response(r.filters, r.freq, fitRate);
    const double top = *std::max_element(r.fitted.begin(), r.fitted.end());
    if (top > 1e-6) r.preamp = -std::ceil(top * 10 - 1e-6) / 10;
    double sum = 0;
    int used = 0;
    for (size_t i = 0; i < n; i++) {
        if (weight[i] < 1) continue;
        sum += (r.wanted[i] - r.fitted[i]) * (r.wanted[i] - r.fitted[i]);
        used++;
    }
    r.error = used ? std::sqrt(sum / used) : 0;
    r.good = used > 0;
    return r;
}

// ---- DDC file ---------------------------------------------------------------
//
// Two lines, one for each sample rate, of five numbers for each section:
// b0, b1, b2, -a1, -a2, with a0 = 1. The denominator is stored with its sign
// turned: the player takes y = b0 x + b1 x1 + b2 x2 + c3 y1 + c4 y2.
//
// libjamesdsp plays most other rates through a resampler, with one of these two
// lines. For what is left (rates between both, and other builds of it) it
// rebuilds each section of the 48000 Hz line as a peaking filter: gain and
// centre from the peak of its response, width from b1. So the preamp is a
// peaking filter as well, so wide that it is flat over everything audible. The
// other ways do not survive the rebuilding:
//  - a section with only b0, common in these files, has no centre and no
//    width; it comes back with its poles on the unit circle, or as silence;
//  - the preamp in the numerator of one filter moves the peak and the b1 that
//    the filter is recognized by, and turns it into another one.

namespace {

constexpr double preampCentre = 1000;
// Flat from 20 Hz to 20 kHz within 0.0003 dB for -7 dB and 0.0015 for -20, with the poles still far enough
// from the unit circle for players that work in single precision.
constexpr double preampAlpha = 1000;

void append(std::string& line, const Biquad& s)
{
    for (double x : {s.b0, s.b1, s.b2, -s.a1, -s.a2}) {
        // printf would write the decimal comma of the locale. Fixed notation,
        // because not every reader of these files has to take an exponent.
        char number[64];
        const auto r = std::to_chars(number, number + sizeof number, x, std::chars_format::fixed, 16);
        if (line.back() != ':') line += ',';
        line.append(number, r.ptr);
    }
}

} // namespace

std::string toVdc(const std::vector<Filter>& filters, double preamp)
{
    std::string out;
    for (int rate : {44100, 48000}) {
        std::string line = "SR_" + std::to_string(rate) + ":";
        bool any = false;
        for (const Filter& f : filters) {
            // Without a peak there is nothing to rebuild the filter from at other rates.
            if (std::fabs(f.gain) < 0.001) continue;
            append(line, peaking(f, rate));
            any = true;
        }
        if (std::fabs(preamp) >= 0.001) append(line, peaking(preampCentre, preamp, preampAlpha, rate));
        // A file without sections is not valid: this one does nothing audible.
        else if (!any) append(line, peaking(Filter{preampCentre, 0.001, 1}, rate));
        out += line + "\n";
    }
    return out;
}

bool vdcResponse(const std::string& vdc, double rate, const std::vector<double>& freq, std::vector<double>& db)
{
    db.clear();
    const char* tag = rate == 44100 ? "SR_44100" : rate == 48000 ? "SR_48000" : nullptr;
    const size_t at = tag ? vdc.find(tag) : std::string::npos;
    if (at == std::string::npos) return false;
    const char *p = vdc.data() + at + 8, *end = vdc.data() + std::min(vdc.find("SR_", at + 8), vdc.size());
    std::vector<double> numbers;
    while (p < end) {
        double x;
        // Like the player, skips whatever is not a number.
        if (readNumber(p, end, x)) numbers.push_back(x);
        else p++;
    }
    if (numbers.size() < 5) return false;
    db.assign(freq.size(), 0.0);
    for (size_t k = 0; k + 5 <= numbers.size(); k += 5) {
        const Biquad s{numbers[k], numbers[k + 1], numbers[k + 2], -numbers[k + 3], -numbers[k + 4]};
        for (size_t i = 0; i < freq.size(); i++) db[i] += levelOf(s, freq[i], rate);
    }
    return true;
}

} // namespace autoeq
