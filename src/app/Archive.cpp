#include "Archive.h"
#include "Script.h"

#include <gio/gio.h>
#include <glib/gstdio.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <ctime>
#include <map>

namespace archive {
namespace {

struct Group { const char* file; std::vector<const char*> keys; };

// File of shared preferences: the settings inside.
const std::vector<Group>& groups()
{
    static const std::vector<Group> all = {
        {"dsp_output_control", {"limiter_threshold", "limiter_release", "output_postgain"}},
        {"dsp_compander", {"compander_enable", "compander_timeconstant", "compander_granularity", "compander_tftransforms", "compander_response"}},
        {"dsp_bass", {"bass_enable", "bass_max_gain"}},
        {"dsp_equalizer", {"eq_enable", "eq_filter_type", "eq_interpolation", "eq_bands"}},
        {"dsp_parametriceq", {"peq_enable", "peq_bands", "peq_preamp"}},
        {"dsp_graphiceq", {"geq_enable", "geq_nodes"}},
        {"dsp_ddc", {"ddc_enable", "ddc_file"}},
        {"dsp_convolver", {"convolver_enable", "convolver_file", "convolver_sample_rate_files", "convolver_mode", "convolver_adv_imp"}},
        {"dsp_liveprog", {"liveprog_enable", "liveprog_file"}},
        {"dsp_tube", {"tube_enable", "tube_drive"}},
        {"dsp_stereowide", {"stereowide_enable", "stereowide_mode"}},
        {"dsp_crossfeed", {"bs2b_crossfeed_enable", "bs2b_crossfeed_mode"}},
        {"dsp_reverb", {"reverb_enable", "reverb_preset"}},
        // Not in the Android app, which keeps any dsp_*.xml of a preset and never reads this one.
        {"dsp_x_enhance", {"magma_enable", "magma_mode", "magma_freq", "magma_gain", "clarity_enable", "clarity_mode", "clarity_gain",
                           "horizon_enable", "horizon_width", "horizon_center", "horizon_depth", "cove_enable", "cove_level"}},
        {"dsp_x_desktop", {"reverb_custom", "crossfeed_custom", "peq_engine", "ear_enable", "ear_left",
                           "ear_right", "studio_trim", "speaker_layout", "sub_cutoff"}},
    };
    return all;
}

bool isFloat(const std::string& key)
{
    for (const char* f : {"limiter_threshold", "limiter_release", "output_postgain", "compander_timeconstant",
                          "compander_granularity", "bass_max_gain", "peq_preamp", "tube_drive", "stereowide_mode", "magma_freq",
                          "magma_gain", "clarity_gain", "horizon_width", "horizon_center", "horizon_depth"})
        if (key == f) return true;
    return false;
}

bool endsWith(const std::string& s, const char* end)
{
    const size_t n = std::strlen(end);
    return s.size() >= n && s.compare(s.size() - n, n, end) == 0;
}

std::string trim(const std::string& s)
{
    size_t from = 0, to = s.size();
    while (from < to && g_ascii_isspace(s[from])) from++;
    while (to > from && g_ascii_isspace(s[to - 1])) to--;
    return s.substr(from, to - from);
}

std::string base(const std::string& path) { return path.substr(path.rfind('/') + 1); }

std::string join(const std::string& a, const std::string& b) { return a + '/' + b; }

// ------------------------------------------------------------------- tar
void octal(char* at, int width, unsigned long long v) { g_snprintf(at, gulong(width), "%0*llo", width - 1, v); }

void pad(std::string& out) { out.append((512 - out.size() % 512) % 512, '\0'); }

void header(std::string& out, const std::string& name, size_t size, char type, unsigned long long now)
{
    char b[512] = {};
    std::memcpy(b, name.data(), std::min<size_t>(name.size(), 100));
    octal(b + 100, 8, 0644);
    octal(b + 108, 8, 0);
    octal(b + 116, 8, 0);
    octal(b + 124, 12, size);
    octal(b + 136, 12, now);
    std::memset(b + 148, ' ', 8);
    b[156] = type;
    std::memcpy(b + 257, "ustar\0" "00", 8);
    unsigned sum = 0;
    for (char c : b) sum += static_cast<unsigned char>(c);
    g_snprintf(b + 148, 7, "%06o", sum); // six digits, NUL, the space stays
    out.append(b, sizeof b);
}

// A header field ends at its first NUL or fills it.
std::string field(const char* at, size_t n)
{
    const void* end = std::memchr(at, 0, n);
    return std::string(at, end ? size_t(static_cast<const char*>(end) - at) : n);
}

// ---------------------------------------------- shared preferences (XML)
std::string escapeXml(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '&') out += "&amp;";
        else if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else if (c == '"') out += "&quot;";
        else out += c;
    }
    return out;
}

// Number as written by the other apps: independent of the locale, empty counts as zero.
bool toNumber(const std::string& s, double& v)
{
    const std::string t = trim(s);
    if (t.empty()) { v = 0; return true; }
    char* end = nullptr;
    v = g_ascii_strtod(t.c_str(), &end);
    return end == t.c_str() + t.size() && std::isfinite(v);
}

// Shortest text that reads back as the same number.
std::string numberText(double v)
{
    if (v == 0) return "0";
    char buffer[64];
    const double a = std::fabs(v);
    const auto format = a >= 1e-6 && a < 1e21 ? std::chars_format::fixed : std::chars_format::scientific;
    return std::string(buffer, std::to_chars(buffer, buffer + sizeof buffer, v, format).ptr);
}

std::string valueOf(const app::Values& values, const char* key)
{
    auto it = values.find(key);
    if (it != values.end()) return it->second;
    it = app::dspDefaults().find(key);
    return it != app::dspDefaults().end() ? it->second : std::string();
}

std::string toXml(const std::vector<const char*>& keys, const app::Values& values)
{
    std::string out = "<?xml version='1.0' encoding='utf-8' standalone='yes' ?>\n<map>\n";
    for (const char* k : keys) {
        const std::string name = k, v = valueOf(values, k);
        if (endsWith(name, "_enable")) {
            out += "    <boolean name=\"" + name + "\" value=\"" + escapeXml(v) + "\" />\n";
        } else if (isFloat(name)) {
            double n;
            out += "    <float name=\"" + name + "\" value=\"" + (toNumber(v, n) ? numberText(n) : "NaN") + "\" />\n";
        } else {
            out += "    <string name=\"" + name + "\">" + escapeXml(v) + "</string>\n";
        }
    }
    return out + "</map>\n";
}

struct XmlReader {
    app::Values* into;
    int depth = 0, roots = 0;
    std::string name, attribute, text;
    bool hasAttribute = false;

    void store()
    {
        const auto& keys = presetKeys();
        if (std::find(keys.begin(), keys.end(), name) == keys.end()) return;
        std::string v = hasAttribute ? attribute : text;
        if (isFloat(name)) {
            double n;
            if (!toNumber(v, n)) return;
            v = numberText(std::floor(n * 1e4 + 0.5) / 1e4);
        }
        // Older versions kept the whole path of the phone.
        if (name == "ddc_file" || name == "convolver_file" || name == "liveprog_file") {
            std::replace(v.begin(), v.end(), '\\', '/');
            const size_t last = v.rfind('/');
            if (last != std::string::npos && last > 0) {
                const size_t before = v.rfind('/', last - 1);
                if (before != std::string::npos) v.erase(0, before + 1);
            }
        }
        (*into)[name] = v;
    }

    static void start(GMarkupParseContext*, const gchar*, const gchar** names, const gchar** values, gpointer data, GError** error)
    {
        auto& r = *static_cast<XmlReader*>(data);
        if (r.depth == 0 && r.roots++) {
            g_set_error_literal(error, G_MARKUP_ERROR, G_MARKUP_ERROR_PARSE, "two roots");
            return;
        }
        if (++r.depth != 2) return;
        r.name.clear();
        r.text.clear();
        r.hasAttribute = false;
        for (int i = 0; names[i]; i++) {
            if (!std::strcmp(names[i], "name")) r.name = values[i];
            else if (!std::strcmp(names[i], "value")) { r.attribute = values[i]; r.hasAttribute = true; }
        }
    }
    static void end(GMarkupParseContext*, const gchar*, gpointer data, GError**)
    {
        auto& r = *static_cast<XmlReader*>(data);
        if (r.depth-- == 2) r.store();
    }
    static void characters(GMarkupParseContext*, const gchar* s, gsize n, gpointer data, GError**)
    {
        auto& r = *static_cast<XmlReader*>(data);
        if (r.depth >= 2) r.text.append(s, n);
    }
    // CDATA comes through here, with its marks.
    static void passthrough(GMarkupParseContext* c, const gchar* s, gsize n, gpointer data, GError** error)
    {
        if (n >= 12 && !std::memcmp(s, "<![CDATA[", 9)) characters(c, s + 9, n - 12, data, error);
    }
};

bool fromXml(const std::string& xml, app::Values& into)
{
    // XML reads every line ending as \n, and a byte order mark is not text.
    std::string text;
    text.reserve(xml.size());
    for (size_t i = xml.compare(0, 3, "\xef\xbb\xbf") ? 0 : 3; i < xml.size(); i++) {
        if (xml[i] != '\r') text += xml[i];
        else if (i + 1 >= xml.size() || xml[i + 1] != '\n') text += '\n';
    }
    static const GMarkupParser parser = {XmlReader::start, XmlReader::end, XmlReader::characters, XmlReader::passthrough, nullptr};
    XmlReader reader;
    reader.into = &into;
    GMarkupParseContext* context = g_markup_parse_context_new(&parser, GMarkupParseFlags(0), &reader, nullptr);
    const bool ok = g_markup_parse_context_parse(context, text.data(), gssize(text.size()), nullptr)
        && g_markup_parse_context_end_parse(context, nullptr);
    g_markup_parse_context_free(context);
    return ok;
}

// ------------------------------------------------------------- the files
std::string describe(const std::vector<std::pair<const char*, const char*>>& info)
{
    std::string out;
    for (const auto& [k, v] : info) {
        if (!out.empty()) out += '\n';
        out += k;
        out += '=';
        out += v;
    }
    return out;
}

const Entry* find(const std::vector<Entry>& files, const char* name)
{
    for (const Entry& e : files)
        if (e.name == name) return &e;
    return nullptr;
}

std::map<std::string, std::string> metadata(const std::vector<Entry>& files)
{
    std::map<std::string, std::string> info;
    const Entry* m = find(files, "metadata");
    if (!m) return info;
    for (size_t at = 0; at < m->data.size();) {
        size_t next = m->data.find('\n', at);
        if (next == std::string::npos) next = m->data.size();
        const std::string line = m->data.substr(at, next - at);
        const size_t equals = line.find('=');
        if (equals != std::string::npos) info[line.substr(0, equals)] = trim(line.substr(equals + 1));
        at = next + 1;
    }
    return info;
}

bool isPreferences(const std::string& name)
{
    if (name.size() <= 8 || name.compare(0, 4, "dsp_") || !endsWith(name, ".xml")) return false;
    return std::all_of(name.begin() + 4, name.end() - 4, [](char c) { return g_ascii_isalnum(c) || c == '_'; });
}

bool accepts(const Library& library, const std::string& name)
{
    char* lower = g_ascii_strdown(name.c_str(), -1);
    const std::string n = lower;
    g_free(lower);
    return std::any_of(library.extensions.begin(), library.extensions.end(), [&](const char* e) { return endsWith(n, e); });
}

bool readFile(const std::string& path, std::string& out)
{
    char* data = nullptr;
    gsize size = 0;
    if (!g_file_test(path.c_str(), G_FILE_TEST_IS_REGULAR) || !g_file_get_contents(path.c_str(), &data, &size, nullptr))
        return false;
    out.assign(data, size);
    g_free(data);
    return true;
}

// Replaces the file in one step, so a full disk leaves the old one.
bool writeFile(const std::string& folder, const std::string& name, const std::string& data)
{
    return g_mkdir_with_parents(folder.c_str(), 0755) == 0
        && g_file_set_contents(join(folder, name).c_str(), data.data(), gssize(data.size()), nullptr);
}

// The files of a library, sorted as a file manager does: "Preset 2" before "Preset 10".
std::vector<std::string> list(const std::string& root, const Library& library)
{
    std::vector<std::pair<std::string, std::string>> found; // sort key, name
    const std::string folder = join(root, library.folder);
    if (GDir* dir = g_dir_open(folder.c_str(), 0, nullptr)) {
        while (const char* name = g_dir_read_name(dir)) {
            if (!accepts(library, name) || !g_file_test(join(folder, name).c_str(), G_FILE_TEST_IS_REGULAR)) continue;
            char* shown = g_filename_display_name(name);
            char* folded = g_utf8_casefold(shown, -1);
            char* key = g_utf8_collate_key_for_filename(folded, -1);
            found.emplace_back(key, name);
            g_free(key);
            g_free(folded);
            g_free(shown);
        }
        g_dir_close(dir);
    }
    std::sort(found.begin(), found.end());
    std::vector<std::string> names;
    for (auto& f : found) names.push_back(std::move(f.second));
    return names;
}

app::Values presetDefaults()
{
    app::Values values;
    for (const std::string& k : presetKeys()) values[k] = app::dspDefaults().at(k);
    values["peq_engine"]="legacy";
    return values;
}

bool mergeScript(const std::string& folder, const std::string& name, const std::string& incoming)
{
    const std::string path = join(folder, name);
    if (!g_file_test(path.c_str(), G_FILE_TEST_EXISTS)) return writeFile(folder, name, incoming);
    std::string current;
    if (!readFile(path, current)) return false;

    const script::Info mine = script::parse(current);
    std::map<std::string, const script::Param*> byKey;
    for (const auto& p : mine.params) byKey[p.key] = &p;
    std::string merged = current;
    for (const auto& p : script::parse(incoming).params) {
        const auto it = byKey.find(p.key);
        if (it != byKey.end() && it->second->value != p.value) merged = script::setValue(merged, *it->second, p.value);
    }
    return merged == current || writeFile(folder, name, merged);
}

bool isGzip(const std::string& bytes) { return bytes.size() > 1 && bytes[0] == '\x1f' && bytes[1] == '\x8b'; }

// Runs the whole buffer through a converter; false on bad or truncated data, or with bytes left over.
bool convert(GConverter* converter, const std::string& in, std::string& out)
{
    out.clear();
    char buffer[65536];
    size_t at = 0;
    GConverterResult result = G_CONVERTER_CONVERTED;
    while (result != G_CONVERTER_FINISHED) {
        gsize read = 0, written = 0;
        result = g_converter_convert(converter, in.data() + at, in.size() - at, buffer, sizeof buffer,
                                     G_CONVERTER_INPUT_AT_END, &read, &written, nullptr);
        if (result == G_CONVERTER_ERROR) return false;
        at += read;
        out.append(buffer, written);
    }
    return at == in.size();
}

} // namespace

std::string pack(const std::vector<Entry>& entries)
{
    size_t total = 1024;
    for (const Entry& e : entries) total += e.data.size() + e.name.size() + 2048;
    std::string out;
    out.reserve(total);
    const auto now = static_cast<unsigned long long>(std::time(nullptr));
    for (const Entry& e : entries) {
        if (e.name.size() > 100) { // GNU long name
            header(out, "././@LongLink", e.name.size() + 1, 'L', now);
            out += e.name;
            out += '\0';
            pad(out);
        }
        header(out, e.name, e.data.size(), '0', now);
        out += e.data;
        pad(out);
    }
    out.append(1024, '\0');
    return out;
}

bool unpack(const std::string& tar, std::vector<Entry>& entries)
{
    entries.clear();
    std::map<std::string, size_t> index;
    std::string longName;
    for (size_t at = 0; at + 512 <= tar.size();) {
        const char* h = tar.data() + at;
        std::string name = field(h, 100);
        if (name.empty()) break;

        const std::string digits = trim(field(h + 124, 12));
        size_t size = 0, used = 0;
        for (; used < digits.size() && digits[used] >= '0' && digits[used] <= '7'; used++)
            size = size * 8 + size_t(digits[used] - '0');
        if ((!digits.empty() && !used) || size > tar.size() - at - 512) return false;

        const char type = h[156] ? h[156] : '0';
        const std::string prefix = std::memcmp(h + 257, "ustar", 5) ? std::string() : field(h + 345, 155);
        if (type == 'L') {
            longName = field(h + 512, size);
        } else {
            if (!longName.empty()) { name = std::move(longName); longName.clear(); }
            else if (!prefix.empty()) name = prefix + '/' + name;
            if (type == '0') {
                std::replace(name.begin(), name.end(), '\\', '/');
                if (!name.compare(0, 2, "./")) name.erase(0, 2);
                // The last one with a name wins, as when extracting.
                const auto [it, added] = index.emplace(name, entries.size());
                if (added) entries.push_back({name, std::string(h + 512, size)});
                else entries[it->second].data.assign(h + 512, size);
            }
        }
        at += 512 + (size + 511) / 512 * 512;
    }
    return true;
}

std::string gzip(const std::string& data)
{
    GZlibCompressor* c = g_zlib_compressor_new(G_ZLIB_COMPRESSOR_FORMAT_GZIP, -1);
    std::string out;
    if (!convert(G_CONVERTER(c), data, out)) out.clear();
    g_object_unref(c);
    return out;
}

bool gunzip(const std::string& data, std::string& out)
{
    GZlibDecompressor* d = g_zlib_decompressor_new(G_ZLIB_COMPRESSOR_FORMAT_GZIP);
    const bool ok = convert(G_CONVERTER(d), data, out);
    g_object_unref(d);
    return ok;
}

const std::vector<Library>& libraries()
{
    static const std::vector<Library> all = {
        {"Convolver", {".wav", ".irs", ".flac"}}, {"DDC", {".vdc"}}, {"Liveprog", {".eel"}}, {"Presets", {".tar"}}};
    return all;
}

const std::vector<std::string>& presetKeys()
{
    static const std::vector<std::string> keys = [] {
        std::vector<std::string> all;
        for (const Group& g : groups()) all.insert(all.end(), g.keys.begin(), g.keys.end());
        return all;
    }();
    return keys;
}

std::string safeName(const std::string& name)
{
    std::string s = name;
    for (char& c : s)
        if (static_cast<unsigned char>(c) < 0x20 || std::strchr("\\/:*?\"<>|", c)) c = '_';
    while (!s.empty() && (s.back() == '.' || s.back() == ' ')) s.pop_back();
    return trim(s);
}

std::string makePreset(const app::Values& values, const std::string& libraryRoot)
{
    std::vector<Entry> files;
    for (const Group& g : groups()) files.push_back({std::string(g.file) + ".xml", toXml(g.keys, values)});
    const std::string name = base(valueOf(values, "liveprog_file"));
    std::string code;
    const bool included = !name.empty() && readFile(join(join(libraryRoot, "Liveprog"), name), code);
    if (included) files.push_back({"liveprog", std::move(code)});
    files.push_back({"metadata", describe({{"version", "3"}, {"app_version", "linux"}, {"app_flavor", "linux"},
                                           {"liveprog_included", included ? "true" : "false"}, {"min_version_code", "26"}})});
    return pack(files);
}

namespace {

// The files of a preset and the settings in them.
Error readPreset(const std::string& bytes, std::vector<Entry>& files, app::Values& read)
{
    if (isGzip(bytes)) { // only backups are compressed
        std::string tar;
        return gunzip(bytes, tar) && unpack(tar, files) && metadata(files)["is_backup"] == "true" ? Error::IsBackup : Error::Corrupt;
    }
    if (!unpack(bytes, files)) return Error::Corrupt;
    if (metadata(files)["is_backup"] == "true") return Error::IsBackup;

    // What the preset does not mention goes back to its default.
    read = presetDefaults();
    int known = 0;
    for (const Entry& e : files) {
        if (!isPreferences(base(e.name))) continue;
        if (!fromXml(e.data, read)) return Error::Corrupt;
        known++;
    }
    return known ? Error::None : Error::Corrupt;
}

} // namespace

Error presetValues(const std::string& bytes, app::Values& values)
{
    std::vector<Entry> files;
    app::Values read;
    const Error e = readPreset(bytes, files, read);
    if (e == Error::None) values = std::move(read);
    return e;
}

Error applyPreset(const std::string& bytes, const std::string& libraryRoot, app::Values& values)
{
    std::vector<Entry> files;
    app::Values read;
    const Error e = readPreset(bytes, files, read);
    if (e != Error::None) return e;

    const Entry* code = find(files, "liveprog");
    const std::string target = safeName(base(read["liveprog_file"]));
    if (code && !target.empty() && !mergeScript(join(libraryRoot, "Liveprog"), target, code->data)) return Error::Io;
    for (auto& [k, v] : read) values[k] = std::move(v);
    return Error::None;
}

std::string makeBackup(const app::Values& values, const std::string& libraryRoot, const std::vector<Entry>& profiles)
{
    std::vector<Entry> entries;
    for (const Group& g : groups()) entries.push_back({std::string("shared_prefs/") + g.file + ".xml", toXml(g.keys, values)});
    for (const Library& library : libraries()) {
        for (const std::string& name : list(libraryRoot, library)) {
            std::string data;
            // A file that cannot be read is left out instead of losing the whole backup.
            if (readFile(join(join(libraryRoot, library.folder), name), data))
                entries.push_back({join(library.folder, name), std::move(data)});
        }
    }
    for (const auto& profile : profiles)
        entries.push_back({"BesselProfiles/"+profile.name,profile.data});
    entries.push_back({"metadata", describe({{"min_version_code", "26"}, {"flavor", "linux"}, {"is_backup", "true"},
                                             {"has_device_profiles", profiles.empty()?"false":"true"}})});
    std::string tar = pack(entries);
    entries.clear(); // libraries can be large and this is a phone
    entries.shrink_to_fit();
    return gzip(tar);
}

Error restoreBackup(const std::string& bytes, const std::string& libraryRoot, bool clean, app::Values& values, int* count, std::vector<Entry>* profiles)
{
    if (count) *count = 0;
    std::vector<Entry> files;
    {
        std::string tar;
        if (isGzip(bytes) && !gunzip(bytes, tar)) return Error::NotBackup;
        if (!unpack(isGzip(bytes) ? tar : bytes, files)) return Error::NotBackup;
    }
    if (metadata(files)["is_backup"] != "true") return Error::NotBackup;

    if (profiles) {
        profiles->clear();
        for (const auto& e:files) if (e.name.rfind("BesselProfiles/",0)==0) {
            const auto name=e.name.substr(15);
            if (!endsWith(name,".conf") || name.empty() || name!=safeName(name) ||
                name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-_")!=std::string::npos ||
                name.size()>120 || e.data.find('\0')!=std::string::npos) return Error::Corrupt;
            profiles->push_back({name,e.data});
        }
    }

    // The settings are read first: a damaged backup must not cost the libraries.
    app::Values read = presetDefaults();
    for (const Entry& e : files) {
        const size_t slash = e.name.find('/');
        if (slash != std::string::npos && !e.name.compare(0, slash, "shared_prefs")
            && isPreferences(e.name.substr(slash + 1)) && !fromXml(e.data, read))
            return Error::Corrupt;
    }

    if (clean)
        for (const Library& library : libraries())
            for (const std::string& name : list(libraryRoot, library))
                if (g_unlink(join(join(libraryRoot, library.folder), name).c_str()) != 0) return Error::Io;

    for (const Entry& e : files) {
        const size_t slash = e.name.find('/');
        if (slash == std::string::npos) continue;
        const std::string folder = e.name.substr(0, slash);
        std::string rest = e.name.substr(slash + 1);
        std::replace(rest.begin(), rest.end(), '/', '_');
        const std::string name = safeName(rest);
        for (const Library& library : libraries()) {
            if (folder != library.folder || !accepts(library, name)) continue;
            if (!writeFile(join(libraryRoot, folder), name, e.data)) return Error::Io;
            if (count) ++*count;
        }
    }
    for (auto& [k, v] : read) values[k] = std::move(v);
    return Error::None;
}

std::string backupName()
{
    GDateTime* now = g_date_time_new_now_local();
    char* name = g_date_time_format(now, "besseldsp_backup_%Y-%m-%d_%H-%M.tar.gz");
    std::string out = name;
    g_free(name);
    g_date_time_unref(now);
    return out;
}

} // namespace archive
