#include "AutoEq.h"
#include "Archive.h"
#include "Core.h"
#include "Eq.h"
#include "Files.h"
#include "Paths.h"
#include <glib.h>

namespace autoeq {

namespace {

const char* const kRepository = "https://raw.githubusercontent.com/jaakkopasanen/AutoEq/master/";
const char* const kWorkFile = "AutoEQ.vdc"; // what apply() plays, in the DDC folder

std::string escaped(const std::string& s)
{
    gchar* e = g_uri_escape_string(s.c_str(), "!*'()", FALSE);
    std::string out = e;
    g_free(e);
    return out;
}

std::string folder() { return paths::config() + "/autoeq"; }
std::string measuredPath() { return folder() + "/measured.csv"; }
std::string targetPath() { return folder() + "/target.txt"; }
std::string cachePath(const std::string& name) { return folder() + "/target-" + archive::safeName(name) + ".csv"; }

bool readFile(const std::string& path, std::string& data)
{
    gchar* text = nullptr;
    gsize size = 0;
    if (!g_file_get_contents(path.c_str(), &text, &size, nullptr))
        return false;
    data.assign(text, size);
    g_free(text);
    return true;
}

bool writeFile(const std::string& path, const std::string& data)
{
    g_mkdir_with_parents(folder().c_str(), 0700);
    return g_file_set_contents(path.c_str(), data.data(), static_cast<gssize>(data.size()), nullptr);
}

bool keep(app::Core& core, const std::string& name, const std::string& by, const std::string& csv, bool relative)
{
    Curve curve;
    if (!parseCurve(csv, curve, "raw") || !writeFile(measuredPath(), csv))
        return false;
    core.app.set("autoeq_by", by);
    core.app.set("autoeq_relative", relative);
    core.app.set("autoeq_name", name);
    // A file of the user has no target of its own to offer.
    Curve own;
    if (relative)
        core.app.set("autoeq_target", "");
    else if (core.app.get("autoeq_target").empty() && !parseCurve(csv, own, "target"))
        core.app.set("autoeq_target", targets().front());
    return true;
}

} // namespace

std::string indexAddress() { return std::string(kRepository) + "results/INDEX.md"; }

std::string fileAddress(const Headphone& h, const std::string& suffix)
{
    // The paths of the index are escaped already; the name of the file is not in it.
    gchar* last = g_uri_unescape_string(h.path.substr(h.path.find_last_of('/') + 1).c_str(), nullptr);
    const std::string address = std::string(kRepository) + "results/" + h.path + "/" + escaped(std::string(last ? last : h.name.c_str()) + suffix);
    g_free(last);
    return address;
}

std::string targetAddress(const std::string& target) { return std::string(kRepository) + "targets/" + escaped(target + ".csv"); }

std::vector<Headphone> readIndex(const std::string& index)
{
    std::vector<Headphone> all;
    for (size_t at = 0; at < index.size();) {
        size_t end = index.find('\n', at);
        if (end == std::string::npos)
            end = index.size();
        std::string line = index.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t middle = line.find("](./"), by = line.rfind(") by ");
        if (line.rfind("- [", 0) != 0 || middle == std::string::npos || middle <= 3 || by == std::string::npos || by <= middle + 4)
            continue;
        all.push_back({line.substr(3, middle - 3), line.substr(middle + 4, by - middle - 4), line.substr(by + 5)});
    }
    return all;
}

const std::vector<std::string>& targets()
{
    // The names of the files in the "targets" folder of AutoEq.
    static const std::vector<std::string> all = {
        "Harman over-ear 2018", "Harman over-ear 2018 without bass", "Harman in-ear 2019", "Harman in-ear 2019 without bass",
        "AutoEq in-ear", "oratory1990 optimum hifi over-ear", "Diffuse field GRAS KEMAR", "Diffuse field 5128",
        "JM-1 with Harman filters", "LMG 5128 0.6", "Harman loudspeaker in-room flat 2013",
    };
    return all;
}

void loadMeasured(Curve& measured)
{
    measured = {};
    std::string text;
    if (readFile(measuredPath(), text))
        parseCurve(text, measured, "raw");
}

bool hasOwnTarget()
{
    std::string text;
    Curve own;
    return readFile(measuredPath(), text) && parseCurve(text, own, "target");
}

bool setHeadphones(app::Core& core, const std::string& name, const std::string& by, const std::string& csv)
{
    return keep(core, name, by, csv, false);
}

bool setHeadphonesFromEqualization(app::Core& core, const std::string& name, const std::string& by, const std::string& graphic)
{
    std::string csv = "frequency,raw,target\n";
    for (const eq::Node& node : eq::parseGraphic(graphic))
        csv += app::formatNumber(node.freq, 2) + "," + app::formatNumber(-node.gain, 3) + ",0\n";
    return keep(core, name, by, csv, true);
}

Target loadTarget(app::Core& core, Curve& target)
{
    const std::string chosen = core.app.get("autoeq_target");
    target = {};
    std::string text;
    if (chosen.empty())
        return readFile(measuredPath(), text) && parseCurve(text, target, "target") ? Target::Ready : Target::Missing;
    if (chosen == "file")
        return readFile(targetPath(), text) && parseCurve(text, target, "raw") ? Target::Ready : Target::Missing;
    if (readFile(cachePath(chosen), text) && parseCurve(text, target, "raw"))
        return Target::Ready;
    return Target::Download;
}

bool keepTarget(const std::string& name, const std::string& csv)
{
    Curve curve;
    return parseCurve(csv, curve, "raw") && writeFile(cachePath(name), csv);
}

bool haveTarget(const std::string& name) { return g_file_test(cachePath(name).c_str(), G_FILE_TEST_EXISTS); }

bool setTargetFile(app::Core& core, const std::string& label, const std::string& text)
{
    Curve curve;
    if (!parseCurve(text, curve, "raw") || !writeFile(targetPath(), text))
        return false;
    core.app.set("autoeq_target_name", label);
    core.app.set("autoeq_target", "file");
    return true;
}

bool applied(app::Core& core) { return core.dsp.flag("ddc_enable") && core.dsp.get("ddc_file") == std::string("DDC/") + kWorkFile; }

bool refresh(app::Core& core, const std::string& vdc, std::string* error)
{
    if (!files::write("DDC", kWorkFile, vdc, true, error))
        return false;
    core.filesChanged("DDC");
    return true;
}

bool apply(app::Core& core, const std::string& vdc, std::string* error)
{
    if (vdc.empty())
        return false;
    if (!applied(core))
        core.app.set("autoeq_restore", std::string(core.dsp.flag("ddc_enable") ? "true" : "false") + "|" + core.dsp.get("ddc_file"));
    if (!refresh(core, vdc, error))
        return false;
    core.dsp.set("ddc_file", std::string("DDC/") + kWorkFile);
    core.dsp.set("ddc_enable", true);
    return true;
}

void stop(app::Core& core)
{
    if (!applied(core))
        return;
    // Back to what the DDC effect had before.
    const std::string before = core.app.get("autoeq_restore");
    const size_t cut = before.find('|');
    core.dsp.set("ddc_file", cut == std::string::npos ? std::string() : before.substr(cut + 1));
    core.dsp.set("ddc_enable", cut != std::string::npos && before.substr(0, cut) == "true");
}

std::string profileName(app::Core& core)
{
    const std::string name = archive::safeName(core.app.get("autoeq_name"));
    return name.empty() ? std::string("AutoEQ") : name;
}

bool saveProfile(app::Core& core, const std::string& name, const std::string& vdc, std::string* error)
{
    const std::string safe = archive::safeName(name);
    if (safe.empty() || vdc.empty() || !files::write("DDC", safe + ".vdc", vdc, true, error))
        return false;
    core.filesChanged("DDC");
    return true;
}

} // namespace autoeq
