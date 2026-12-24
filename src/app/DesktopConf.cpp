#include "DesktopConf.h"
#include "Archive.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <glib.h>
#include <map>
#include <vector>

namespace fs = std::filesystem;

namespace desktopconf {
namespace {

using Lines = std::map<std::string, std::string>;

const gsize kLargestConf = 1 << 20;
const std::uintmax_t kLargestFile = 256u << 20;

std::string trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

// As JDSP4Linux reads a line: `key=value`, a `#` starts a comment anywhere,
// a `[group]` is skipped, and a text may come between double quotes.
Lines parse(const std::string& text)
{
    Lines lines;
    size_t at = 0;
    while (at <= text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        const std::string whole = trim(line);
        if (whole.empty() || whole[0] == '#' || whole[0] == '[') continue;
        line = line.substr(0, line.find('#'));
        const size_t equals = line.find('=');
        if (equals == std::string::npos) continue;
        const std::string key = trim(line.substr(0, equals));
        std::string value = trim(line.substr(equals + 1));
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"') value = value.substr(1, value.size() - 2);
        if (!key.empty()) lines[key] = value;
    }
    return lines;
}

bool isKey(const std::string& s)
{
    return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return g_ascii_islower(c) || g_ascii_isdigit(c) || c == '_'; });
}

bool number(const Lines& lines, const char* key, double& v)
{
    const auto it = lines.find(key);
    if (it == lines.end() || it->second.empty()) return false;
    char* end = nullptr;
    const double read = g_ascii_strtod(it->second.c_str(), &end);
    if (!end || *end || !std::isfinite(read)) return false;
    v = read;
    return true;
}

// No trailing zeros, always with a dot: 0.22000 is 0.22.
std::string text(double v)
{
    char buffer[G_ASCII_DTOSTR_BUF_SIZE];
    std::string s = g_ascii_formatd(buffer, sizeof buffer, "%.5f", v);
    s.erase(s.find_last_not_of('0') + 1);
    if (!s.empty() && s.back() == '.') s.pop_back();
    return s == "-0" ? "0" : s;
}

struct Same { const char* theirs; const char* mine; char kind; }; // b: switch, n: number, i: whole number, t: text

const std::vector<Same>& sameSettings()
{
    static const std::vector<Same> all = {
        {"master_limthreshold", "limiter_threshold", 'n'}, {"master_limrelease", "limiter_release", 'n'},
        {"master_postgain", "output_postgain", 'n'},
        {"compander_enable", "compander_enable", 'b'}, {"compander_timeconstant", "compander_timeconstant", 'n'},
        {"compander_granularity", "compander_granularity", 'n'}, {"compander_time_freq_transforms", "compander_tftransforms", 'i'},
        {"compander_response", "compander_response", 't'},
        {"bass_enable", "bass_enable", 'b'}, {"bass_maxgain", "bass_max_gain", 'n'},
        {"tone_enable", "eq_enable", 'b'}, {"tone_filtertype", "eq_filter_type", 'i'}, {"tone_interpolation", "eq_interpolation", 'i'},
        {"tone_eq", "eq_bands", 't'},
        {"graphiceq_enable", "geq_enable", 'b'}, {"graphiceq_param", "geq_nodes", 't'},
        {"ddc_enable", "ddc_enable", 'b'},
        {"convolver_enable", "convolver_enable", 'b'}, {"convolver_optimization_mode", "convolver_mode", 'i'},
        {"convolver_waveform_edit", "convolver_adv_imp", 't'},
        {"liveprog_enable", "liveprog_enable", 'b'},
        {"tube_enable", "tube_enable", 'b'},
        {"stereowide_enable", "stereowide_enable", 'b'}, {"stereowide_level", "stereowide_mode", 'n'},
        {"crossfeed_enable", "bs2b_crossfeed_enable", 'b'},
        {"reverb_enable", "reverb_enable", 'b'},
    };
    return all;
}

// ------------------------------------------------------------ the reverb
// JDSP4Linux keeps each value of the reverb; here it is a room type. These are
// the room types of the library, in the order it takes the values, with the
// delay in ms. `listed`: the interface offers it.
struct Room { int preset; bool listed; double v[17]; };

const std::vector<Room>& rooms()
{
    static const std::vector<Room> all = {
        {0, true, {1, 0.40, -9, -7, 1.6, 0.7, 1.0, 0, 0.25, 0.15, 0.7, 17000, 500, 7000, 10000, 3.2, 20}},
        {1, true, {1, 0.30, -9, -7, 1.0, 0.7, 1.0, -8, 0.30, 0.25, 0.7, 18000, 600, 9000, 17000, 2.1, 10}},
        {2, true, {1, 0.30, -9, -7, 1.0, 0.7, 1.0, -8, 0.25, 0.20, 0.5, 18000, 600, 7000, 9000, 2.3, 10}},
        {3, false, {1, 0.30, -9, -7, 1.2, 0.7, 1.0, -8, 0.25, 0.20, 0.7, 18000, 500, 8000, 16000, 2.8, 10}},
        {4, true, {1, 0.30, -9, -7, 1.2, 0.7, 1.0, -8, 0.20, 0.15, 0.5, 18000, 500, 6000, 8000, 2.9, 10}},
        {5, true, {1, 0.20, -9, -7, 1.4, 0.7, 1.0, -8, 0.15, 0.20, 1.0, 18000, 400, 9000, 14000, 3.8, 18}},
        {6, false, {1, 0.20, -9, -7, 1.5, 0.7, 1.0, -8, 0.20, 0.20, 0.5, 18000, 400, 5000, 7000, 4.2, 18}},
        {7, true, {1, 0.70, -8, -7, 0.7, -0.4, 0.8, -8, 0.20, 0.30, 1.6, 18000, 1000, 18000, 18000, 0.5, 5}},
        {8, true, {1, 0.70, -8, -7, 0.8, 0.6, 0.9, -8, 0.30, 0.30, 0.4, 18000, 300, 10000, 18000, 0.5, 5}},
        {9, true, {1, 0.50, -8, -7, 1.2, -0.4, 0.8, -8, 0.20, 0.10, 1.6, 18000, 1000, 18000, 18000, 0.8, 8}},
        {10, false, {1, 0.50, -8, -7, 1.2, 0.6, 0.9, -8, 0.30, 0.10, 0.4, 18000, 300, 10000, 18000, 1.2, 16}},
        {11, true, {1, 0.20, -8, -7, 2.2, -0.4, 0.9, -8, 0.20, 0.10, 1.6, 18000, 1000, 16000, 18000, 1.8, 10}},
        {12, false, {1, 0.20, -8, -7, 2.2, 0.6, 0.9, -8, 0.30, 0.10, 0.4, 18000, 500, 9000, 18000, 1.9, 20}},
        {13, false, {1, 0.50, -7, -6, 1.2, -0.4, 0.8, -70, 0.20, 0.10, 1.6, 18000, 1000, 18000, 18000, 0.8, 8}},
        {14, false, {1, 0.50, -7, -6, 1.2, 0.6, 0.9, -70, 0.30, 0.10, 0.4, 18000, 300, 10000, 18000, 1.2, 16}},
        {15, true, {2, 0.00, -30, -12, 1.0, 1.0, 1.0, -8, 0.20, 0.10, 1.6, 18000, 1000, 16000, 18000, 1.8, 0}},
        {16, true, {2, 0.00, -30, -12, 1.0, 1.0, 1.0, -8, 0.30, 0.20, 0.4, 18000, 500, 9000, 18000, 1.9, 0}},
        {17, true, {2, 0.10, -16, -14, 1.0, 0.1, 1.0, -5, 0.35, 0.05, 1.0, 18000, 100, 10000, 18000, 12, 0}},
        {18, true, {2, 0.10, -16, -14, 1.0, 0.1, 1.0, -5, 0.40, 0.05, 1.0, 18000, 100, 9000, 18000, 30, 0}},
    };
    return all;
}

// The keys of the 17 values, in that order, with what JDSP4Linux takes when one is missing.
struct ReverbKey { const char* key; double missing; double span; };

const ReverbKey kReverb[17] = {
    {"reverb_osf", 1, 3}, {"reverb_reflection_amount", 0.4, 1}, {"reverb_finalwet", -9, 80}, {"reverb_finaldry", -7, 80},
    {"reverb_reflection_factor", 1.6, 2}, {"reverb_reflection_width", 0.7, 2}, {"reverb_width", 1, 1}, {"reverb_wet", 0, 80},
    {"reverb_lfo_wander", 0.25, 0.5}, {"reverb_bassboost", 0.15, 0.5}, {"reverb_lfo_spin", 0.7, 10},
    {"reverb_lpf_input", 17000, 17800}, {"reverb_lpf_bass", 500, 1000}, {"reverb_lpf_damp", 7000, 17800},
    {"reverb_lpf_output", 10000, 17800}, {"reverb_decay", 3.2, 0}, {"reverb_delay", 20, 1000},
};

void reverb(const Lines& lines, app::Values& values)
{
    double v[17];
    bool any = false;
    for (int i = 0; i < 17; i++) {
        v[i] = kReverb[i].missing;
        any = number(lines, kReverb[i].key, v[i]) || any;
    }
    if (!any) return;

    const Room* nearest = nullptr;
    double least = 0;
    for (const Room& room : rooms()) {
        // A delay a few ms apart is the same room: the file that comes with JDSP4Linux has it at 0.
        bool same = std::fabs(v[16] - room.v[16]) <= 25;
        double distance = 0;
        for (int i = 0; i < 17; i++) {
            if (i < 16 && std::fabs(v[i] - room.v[i]) > 1e-3 * std::max(1.0, std::fabs(room.v[i]))) same = false;
            const double apart = i == 15 ? std::log(std::max(v[i], 0.01) / room.v[i]) / std::log(300.0) : (v[i] - room.v[i]) / kReverb[i].span;
            distance += apart * apart;
        }
        if (!room.listed) continue;
        if (same) {
            values["reverb_preset"] = std::to_string(room.preset);
            values["reverb_custom"].clear();
            return;
        }
        if (!nearest || distance < least) {
            nearest = &room;
            least = distance;
        }
    }
    // Not a room type of the list: the values themselves, and the room type
    // nearest to them for when they are dropped.
    std::string all;
    for (int i = 0; i < 17; i++) all += (i ? ";" : "") + text(v[i]);
    values["reverb_custom"] = all;
    values["reverb_preset"] = std::to_string(nearest->preset);
}

void crossfeed(const Lines& lines, app::Values& values)
{
    double mode;
    if (!number(lines, "crossfeed_mode", mode)) return;
    if (mode >= 0 && mode <= 5) {
        values["bs2b_crossfeed_mode"] = std::to_string(int(mode));
        return;
    }
    if (int(mode) != 99) return;
    // Set by hand. The feed is in tenths of a dB.
    double cut = 700, feed = 60;
    number(lines, "crossfeed_bs2b_fcut", cut);
    number(lines, "crossfeed_bs2b_feed", feed);
    values["crossfeed_custom"] = text(std::round(cut)) + ";" + text(std::round(feed));
    values["bs2b_crossfeed_mode"] = feed >= 80 ? "1" : "0";
}

// -------------------------------------------------------------- the files
bool readFile(const std::string& path, std::string& out, std::uintmax_t largest)
{
    std::error_code ec;
    if (!fs::is_regular_file(path, ec) || fs::file_size(path, ec) > largest || ec) return false;
    char* data = nullptr;
    gsize size = 0;
    if (!g_file_get_contents(path.c_str(), &data, &size, nullptr)) return false;
    out.assign(data, size);
    g_free(data);
    return true;
}

bool writeFile(const std::string& folder, const std::string& name, const std::string& data)
{
    return g_mkdir_with_parents(folder.c_str(), 0755) == 0
        && g_file_set_contents((folder + "/" + name).c_str(), data.data(), gssize(data.size()), nullptr);
}

const archive::Library* library(const char* folder)
{
    for (const archive::Library& l : archive::libraries())
        if (!std::strcmp(l.folder, folder)) return &l;
    return nullptr;
}

std::string extensionOf(const std::string& name)
{
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos || dot == 0) return {};
    char* lower = g_ascii_strdown(name.c_str() + dot, -1);
    const std::string e = lower;
    g_free(lower);
    return e;
}

bool accepts(const archive::Library& l, const std::string& name)
{
    const std::string e = extensionOf(name);
    return std::any_of(l.extensions.begin(), l.extensions.end(), [&](const char* x) { return e == x; });
}

// Puts the data in the library under the name. Another file that has the name
// keeps it, and this one gets a number. The name it got; empty when it could not be written.
std::string keep(const std::string& folder, const std::string& name, const std::string& data)
{
    const size_t dot = name.rfind('.');
    const std::string stem = name.substr(0, dot), extension = name.substr(dot);
    std::string target = name, current;
    for (int n = 2; n < 1000; n++) {
        if (!g_file_test((folder + "/" + target).c_str(), G_FILE_TEST_EXISTS)) return writeFile(folder, target, data) ? target : std::string();
        if (readFile(folder + "/" + target, current, kLargestFile) && current == data) return target;
        target = stem + " (" + std::to_string(n) + ")" + extension;
    }
    return {};
}

// The file an effect uses, as the settings name it: "Folder/name". `theirs`: the folders JDSP4Linux keeps them in.
std::string bring(const std::string& named, const std::string& beside, const std::string& root, const char* folder,
                  std::initializer_list<const char*> theirs)
{
    std::string path = named;
    std::replace(path.begin(), path.end(), '\\', '/');
    const std::string name = archive::safeName(path.substr(path.rfind('/') + 1));
    const archive::Library* l = library(folder);
    if (name.empty() || !l || !accepts(*l, name)) return {};

    std::vector<std::string> places;
    if (path[0] == '/') places.push_back(path);
    if (!beside.empty()) {
        places.push_back(beside + "/" + name);
        for (const char* sub : theirs) {
            places.push_back(beside + "/" + sub + "/" + name);
            places.push_back(beside + "/../" + sub + "/" + name);
        }
    }
    const std::string mine = root + "/" + folder;
    std::string data;
    for (const std::string& place : places) {
        if (!readFile(place, data, kLargestFile)) continue;
        const std::string got = keep(mine, name, data);
        if (!got.empty()) return std::string(folder) + "/" + got;
    }
    // Not where the settings say: the one of that name the library has, if any.
    return g_file_test((mine + "/" + name).c_str(), G_FILE_TEST_IS_REGULAR) ? std::string(folder) + "/" + name : std::string();
}

std::vector<std::string> filesOf(const std::string& folder)
{
    std::vector<std::string> names;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(folder, ec))
        if (entry.is_regular_file(ec)) names.push_back(entry.path().filename().string());
    std::sort(names.begin(), names.end());
    return names;
}

bool bringPreset(const std::string& conf, const std::string& name, const std::string& root, int& presets)
{
    std::string textOf;
    app::Values values;
    if (!readFile(conf, textOf, kLargestConf) || !convert(textOf, fs::path(conf).parent_path().string(), root, values)) return false;
    const std::string folder = root + "/Presets", preset = archive::makePreset(values, root);
    app::Values kept; // as a preset gives them back: its numbers have four decimals
    if (archive::presetValues(preset, kept) != archive::Error::None) return false;
    std::string target = name;
    for (int n = 2; n < 1000; n++) {
        std::string bytes;
        if (!readFile(folder + "/" + target + ".tar", bytes, kLargestFile)) break;
        // The same preset from an earlier time.
        app::Values there;
        if (archive::presetValues(bytes, there) == archive::Error::None && there == kept) return true;
        target = name + " (" + std::to_string(n) + ")";
    }
    if (!writeFile(folder, target + ".tar", preset)) return false;
    presets++;
    return true;
}

} // namespace

bool looksLike(const std::string& text)
{
    if (text.empty() || text.size() > kLargestConf || text.find('\0') != std::string::npos) return false;
    const Lines lines = parse(text);
    int known = 0;
    for (const auto& [key, value] : lines) {
        if (!isKey(key)) return false;
        for (const Same& s : sameSettings())
            if (key == s.theirs) known++;
        if (key == "master_enable" || key == "tube_pregain" || key == "crossfeed_mode" || !key.compare(0, 7, "reverb_")) known++;
    }
    // Names only JDSP4Linux uses, so the settings of another program are not taken for its own.
    const bool theirs = lines.count("master_enable") || lines.count("master_postgain") || lines.count("tone_eq") || lines.count("graphiceq_param")
        || lines.count("bass_maxgain") || lines.count("tube_pregain") || lines.count("stereowide_level") || lines.count("crossfeed_mode");
    return theirs && known >= 2;
}

bool convert(const std::string& textOf, const std::string& beside, const std::string& libraryRoot, app::Values& values)
{
    if (!looksLike(textOf)) return false;
    const Lines lines = parse(textOf);
    app::Values read;
    for (const std::string& key : archive::presetKeys()) read[key] = app::dspDefaults().at(key);

    for (const Same& s : sameSettings()) {
        const auto it = lines.find(s.theirs);
        if (it == lines.end()) continue;
        double v;
        switch (s.kind) {
        case 'b':
            if (it->second == "true" || it->second == "false") read[s.mine] = it->second;
            break;
        case 'n':
            if (number(lines, s.theirs, v)) read[s.mine] = text(v);
            break;
        case 'i':
            if (number(lines, s.theirs, v)) read[s.mine] = text(std::round(v));
            break;
        default:
            if (!it->second.empty()) read[s.mine] = it->second;
        }
    }
    // In hundredths there, in dB here.
    double drive;
    if (number(lines, "tube_pregain", drive)) read["tube_drive"] = text(drive / 100);
    reverb(lines, read);
    crossfeed(lines, read);

    const auto file = [&](const char* key, const char* folder, std::initializer_list<const char*> theirs) {
        const auto it = lines.find(key);
        read[key] = it == lines.end() ? std::string() : bring(it->second, beside, libraryRoot, folder, theirs);
    };
    file("ddc_file", "DDC", {"vdc"});
    file("convolver_file", "Convolver", {"irs", "irs_favorites"});
    file("liveprog_file", "Liveprog", {"liveprog"});

    for (auto& [key, value] : read) values[key] = std::move(value);
    return true;
}

std::string folder()
{
    // Where JDSP4Linux looks: the folder of settings of the account, read now and not as the program started.
    const char* set = g_getenv("XDG_CONFIG_HOME");
    const std::string at = (set && set[0] == '/' ? std::string(set) : std::string(g_get_home_dir()) + "/.config") + "/jamesdsp";
    std::error_code ec;
    if (fs::is_regular_file(at + "/audio.conf", ec)) return at;
    for (const char* sub : {"presets", "irs", "vdc"})
        if (!filesOf(at + "/" + sub).empty()) return at;
    return {};
}

Brought bringAll(const std::string& from, const std::string& libraryRoot, const std::string& settingsName)
{
    Brought brought;
    // The files first, so a preset that names one finds it in the library.
    const struct { const char* theirs; const char* mine; } folders[] = {
        {"irs", "Convolver"}, {"irs_favorites", "Convolver"}, {"vdc", "DDC"}, {"liveprog", "Liveprog"}};
    for (const auto& f : folders) {
        const archive::Library* l = library(f.mine);
        const std::string mine = libraryRoot + "/" + f.mine;
        for (const std::string& file : filesOf(from + "/" + f.theirs)) {
            const std::string name = archive::safeName(file);
            std::string data;
            // A file of the same name is taken for the same file: both programs come with the same scripts.
            if (name.empty() || !accepts(*l, name) || g_file_test((mine + "/" + name).c_str(), G_FILE_TEST_EXISTS)
                || !readFile(from + "/" + f.theirs + "/" + file, data, kLargestFile))
                continue;
            if (writeFile(mine, name, data)) brought.files++;
        }
    }
    for (const std::string& file : filesOf(from + "/presets")) {
        if (extensionOf(file) != ".conf") continue;
        const std::string name = archive::safeName(file.substr(0, file.size() - 5));
        if (!name.empty()) bringPreset(from + "/presets/" + file, name, libraryRoot, brought.presets);
    }
    const std::string name = archive::safeName(settingsName);
    if (!name.empty()) bringPreset(from + "/audio.conf", name, libraryRoot, brought.presets);
    return brought;
}

} // namespace desktopconf
