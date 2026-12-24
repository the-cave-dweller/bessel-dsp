// Presets, backups and script parameters. Argument: the folder of the bundled assets.
#include "Archive.h"
#include "Script.h"

#include <glib.h>
#include <glib/gstdio.h>

#include <algorithm>
#include <clocale>
#include <cstdio>
#include <string>
#include <vector>

static int failures = 0;

static void check(bool ok, const std::string& what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) failures++;
}

static std::string read(const std::string& path)
{
    char* data = nullptr;
    gsize size = 0;
    if (!g_file_get_contents(path.c_str(), &data, &size, nullptr)) return "<missing>";
    std::string out(data, size);
    g_free(data);
    return out;
}

static void write(const std::string& path, const std::string& data)
{
    char* folder = g_path_get_dirname(path.c_str());
    g_mkdir_with_parents(folder, 0755);
    g_free(folder);
    g_file_set_contents(path.c_str(), data.data(), gssize(data.size()), nullptr);
}

static bool exists(const std::string& path) { return g_file_test(path.c_str(), G_FILE_TEST_EXISTS); }

static void removeTree(const std::string& path)
{
    if (g_file_test(path.c_str(), G_FILE_TEST_IS_DIR)) {
        if (GDir* dir = g_dir_open(path.c_str(), 0, nullptr)) {
            while (const char* name = g_dir_read_name(dir)) removeTree(path + "/" + name);
            g_dir_close(dir);
        }
    }
    g_remove(path.c_str());
}

static bool run(const std::string& command, std::string* out = nullptr)
{
    const char* argv[] = {"sh", "-c", command.c_str(), nullptr};
    char* output = nullptr;
    int status = -1;
    const bool ok = g_spawn_sync(nullptr, const_cast<char**>(argv), nullptr, G_SPAWN_SEARCH_PATH, nullptr, nullptr, &output,
                                 nullptr, &status, nullptr) && status == 0;
    if (out && output) *out = output;
    g_free(output);
    return ok;
}

static const archive::Entry* find(const std::vector<archive::Entry>& entries, const std::string& name)
{
    for (const auto& e : entries)
        if (e.name == name) return &e;
    return nullptr;
}

static bool holds(const std::vector<archive::Entry>& entries, const std::string& name, const std::string& data)
{
    const auto* e = find(entries, name);
    return e && e->data == data;
}

static std::string binary()
{
    std::string s;
    for (int i = 0; i < 70000; i++) s += char(i * 7 % 256);
    return s;
}

static void testTar(const std::string& tmp)
{
    const std::string longName = "Convolver/" + std::string(130, 'n') + ".wav";
    const std::vector<archive::Entry> in = {{"a.bin", binary()}, {"empty", ""}, {longName, "long"}, {"block", std::string(512, 'b')}};
    const std::string tar = archive::pack(in);
    std::vector<archive::Entry> out;
    check(archive::unpack(tar, out) && out.size() == in.size(), "tar: round trip count");
    bool same = true;
    for (const auto& e : in) same = same && holds(out, e.name, e.data);
    check(same, "tar: binary, empty and long name data");

    write(tmp + "/t/mine.tar", tar);
    std::string listing;
    check(run("cd '" + tmp + "/t' && tar -tf mine.tar", &listing) && listing == "a.bin\nempty\n" + longName + "\nblock\n",
          "tar: system tar lists it");
    check(run("cd '" + tmp + "/t' && mkdir x && tar -xf mine.tar -C x") && read(tmp + "/t/x/a.bin") == binary()
              && read(tmp + "/t/x/empty").empty() && read(tmp + "/t/x/" + longName) == "long",
          "tar: system tar extracts it");

    const std::string deep = std::string(60, 'd') + "/" + std::string(70, 'f');
    write(tmp + "/u/" + deep, binary());
    check(run("cd '" + tmp + "/u' && tar --format=ustar -cf ../ustar.tar ./" + deep) && archive::unpack(read(tmp + "/ustar.tar"), out)
              && holds(out, deep, binary()),
          "tar: reads system ustar with prefix and ./");
    const std::string wide(150, 'g');
    write(tmp + "/g/" + wide, "gnu");
    check(run("cd '" + tmp + "/g' && tar --format=gnu -cf ../gnu.tar " + wide) && archive::unpack(read(tmp + "/gnu.tar"), out)
              && out.size() == 1 && holds(out, wide, "gnu"),
          "tar: reads system gnu long name");

    check(!archive::unpack(tar.substr(0, 1000), out), "tar: truncated is corrupt");
    check(!archive::unpack(std::string(1024, 'z'), out), "tar: garbage is corrupt");
    const std::vector<archive::Entry> dotted = {{"./a\\b", "1"}};
    check(archive::unpack(archive::pack(dotted), out) && holds(out, "a/b", "1"), "tar: backslashes and ./");
}

static void testGzip(const std::string& tmp)
{
    const std::string data = binary() + binary() + binary();
    const std::string packed = archive::gzip(data);
    std::string out;
    check(archive::gunzip(packed, out) && out == data, "gzip: round trip");
    check(archive::gunzip(archive::gzip(""), out) && out.empty(), "gzip: empty");
    check(!archive::gunzip(packed.substr(0, packed.size() / 2), out), "gzip: truncated fails");
    write(tmp + "/z.gz", packed);
    check(run("gzip -dc '" + tmp + "/z.gz' > '" + tmp + "/z.raw'") && read(tmp + "/z.raw") == data, "gzip: gzip -dc reads it");
}

static const char* SCRIPT = "desc: Test\nlevel:1<0,10,0.5>Level\nmode:0<0,2,1{A,B,C}>Mode\n\n@init\nlevel = 2;\nmode=1;\n@sample\nspl0*=level;\n";

static app::Values sample()
{
    app::Values v;
    for (const auto& k : archive::presetKeys()) v[k] = app::dspDefaults().at(k);
    v["limiter_threshold"] = "-0.1";
    v["output_postgain"] = "3.25";
    v["horizon_enable"] = v["cove_enable"] = "true";
    v["horizon_width"] = "72";
    v["horizon_center"] = "-2.5";
    v["horizon_depth"] = "66";
    v["cove_level"] = "3";
    v["bass_enable"] = "true";
    v["peq_bands"] = "PEQ: <a & \"b\"> 'c' ñandú 音;\nline\t2";
    v["liveprog_enable"] = "true";
    v["liveprog_file"] = "Liveprog/test.eel";
    v["ddc_file"] = "DDC/x.vdc";
    v["convolver_sample_rate_files"] = "{\"48000\":\"a.wav\"}";
    return v;
}

static bool samePreset(const app::Values& a, const app::Values& b)
{
    for (const auto& k : archive::presetKeys())
        if (!a.count(k) || !b.count(k) || a.at(k) != b.at(k)) {
            std::printf("     differs: %s\n", k.c_str());
            return false;
        }
    return true;
}

static void testPreset(const std::string& tmp)
{
    const std::string root = tmp + "/preset", other = tmp + "/preset2";
    write(root + "/Liveprog/test.eel", SCRIPT);
    const app::Values values = sample();
    const std::string preset = archive::makePreset(values, root);

    std::vector<archive::Entry> files;
    check(archive::unpack(preset, files) && files.size() == 17, "preset: 15 groups, script and metadata");
    const auto* limiter = find(files, "dsp_output_control.xml");
    check(limiter && limiter->data.find("<float name=\"limiter_threshold\" value=\"-0.1\" />") != std::string::npos, "xml: float -0.1");
    const auto* bass = find(files, "dsp_bass.xml");
    check(bass && bass->data.find("<boolean name=\"bass_enable\" value=\"true\" />") != std::string::npos, "xml: boolean");
    const auto* peq = find(files, "dsp_parametriceq.xml");
    check(peq && peq->data.find("&lt;a &amp; &quot;b&quot;&gt;") != std::string::npos, "xml: escapes");
    check(holds(files, "metadata", "version=3\napp_version=linux\napp_flavor=linux\nliveprog_included=true\nmin_version_code=26"),
          "preset: metadata");

    app::Values got = {{"powered_on", "false"}, {"reverb_enable", "true"}};
    check(archive::applyPreset(preset, other, got) == archive::Error::None, "preset: applies");
    check(samePreset(values, got) && got["powered_on"] == "false", "preset: same values, other keys kept");
    check(read(other + "/Liveprog/test.eel") == SCRIPT, "preset: script written when absent");

    std::string mine = SCRIPT;
    mine = "// mine\n" + mine;
    mine.replace(mine.find("level = 2;"), 10, "level = 7.5;");
    mine.replace(mine.find("mode=1;"), 7, "mode=2;");
    write(other + "/Liveprog/test.eel", mine);
    std::string expected = std::string("// mine\n") + SCRIPT;
    expected.replace(expected.find("level = 2;"), 10, "level = 2.00;");
    check(archive::applyPreset(preset, other, got) == archive::Error::None && read(other + "/Liveprog/test.eel") == expected,
          "preset: script merged, only values change");

    const std::string partial = archive::pack({{"dsp_bass.xml",
        "\xef\xbb\xbf<?xml version='1.0' ?>\r\n<!-- c -->\r\n<map>\r\n  <float name=\"bass_max_gain\" value=\"7.123456\" />\r\n"
        "  <float name=\"tube_drive\" value=\"abc\" />\r\n  <string name=\"unknown\">x</string>\r\n"
        "  <string name=\"ddc_file\">C:\\old\\DDC\\y.vdc</string>\r\n  <string name=\"geq_nodes\"><![CDATA[a<b]]>&#233;</string>\r\n</map>\r\n"}});
    got = values;
    check(archive::applyPreset(partial, other, got) == archive::Error::None, "preset: partial applies");
    check(got["bass_max_gain"] == "7.1235" && got["tube_drive"] == "2" && !got.count("unknown"), "preset: floats rounded, bad ones skipped");
    check(got["ddc_file"] == "DDC/y.vdc" && got["geq_nodes"] == "a<bé", "preset: old paths, CDATA and references");
    check(got["output_postgain"] == "0" && got["bass_enable"] == "false" && got["liveprog_file"].empty(), "preset: missing keys are defaults");

    got = values;
    check(archive::applyPreset("garbage", other, got) == archive::Error::Corrupt, "preset: short garbage rejected");
    const std::vector<archive::Entry> broken = {{"dsp_bass.xml", "<map><broken></map>"}};
    check(archive::applyPreset(archive::pack(broken), other, got) == archive::Error::Corrupt && got == values,
          "preset: broken XML rejected, values untouched");
    const std::string backup = archive::makeBackup(values, root);
    std::string plain;
    archive::gunzip(backup, plain);
    check(archive::applyPreset(backup, other, got) == archive::Error::IsBackup
              && archive::applyPreset(plain, other, got) == archive::Error::IsBackup,
          "preset: backup rejected");
}

static void testBackup(const std::string& tmp)
{
    const std::string root = tmp + "/backup", other = tmp + "/restore";
    const std::string longName = std::string(120, 'w') + ".WAV";
    const std::vector<std::pair<std::string, std::string>> library = {
        {"Convolver/a.irs", binary()}, {"Convolver/" + longName, "w"}, {"DDC/x.vdc", "ddc"},
        {"Liveprog/test.eel", SCRIPT}, {"Presets/P 10.tar", "p10"}, {"Presets/P 2.tar", ""}};
    for (const auto& [path, data] : library) write(root + "/" + path, data);
    write(root + "/DDC/notes.txt", "not part of it");

    const app::Values values = sample();
    const std::string backup = archive::makeBackup(values, root);
    std::string plain;
    std::vector<archive::Entry> files;
    check(archive::gunzip(backup, plain) && archive::unpack(plain, files) && files.size() == 15 + library.size() + 1,
          "backup: gzip with groups, files and metadata");
    check(files.size() > 20 && files[19].name == "Presets/P 2.tar" && files[20].name == "Presets/P 10.tar", "backup: natural order");

    write(other + "/Convolver/old.wav", "old");
    write(other + "/Convolver/keep.txt", "kept");
    app::Values got;
    int count = -1;
    check(archive::restoreBackup(backup, other, false, got, &count) == archive::Error::None && count == int(library.size()),
          "backup: restores");
    bool same = true;
    for (const auto& [path, data] : library) same = same && read(other + "/" + path) == data;
    check(same && samePreset(values, got), "backup: files and values");
    check(exists(other + "/Convolver/old.wav"), "backup: without clean the old files stay");

    check(archive::restoreBackup(plain, other, true, got, &count) == archive::Error::None && count == int(library.size()),
          "backup: plain tar accepted");
    check(!exists(other + "/Convolver/old.wav") && exists(other + "/Convolver/keep.txt"), "backup: clean empties the libraries only");

    check(archive::restoreBackup(archive::makePreset(values, root), other, true, got, &count) == archive::Error::NotBackup
              && exists(other + "/DDC/x.vdc"),
          "backup: preset rejected, nothing deleted");
    check(archive::restoreBackup(backup.substr(0, 100), other, true, got, &count) == archive::Error::NotBackup
              && archive::restoreBackup("junk", other, true, got, &count) == archive::Error::NotBackup,
          "backup: damaged rejected");

    const std::string hostile = archive::pack({{"DDC/../../evil.vdc", "e"}, {"Other/x.vdc", "o"}, {"Liveprog/run.sh", "s"},
                                               {"metadata", "is_backup=true"}});
    check(archive::restoreBackup(hostile, other, false, got, &count) == archive::Error::None && count == 1
              && exists(other + "/DDC/.._.._evil.vdc") && !exists(tmp + "/evil.vdc"),
          "backup: names cannot leave the library");

    const std::string name = archive::backupName();
    check(name.size() == std::string("besseldsp_backup_YYYY-MM-DD_HH-MM.tar.gz").size() && name.compare(0, 17, "besseldsp_backup_") == 0, "backup: name " + name);
    check(archive::safeName(" a/b:c?. . ") == "a_b_c_" && archive::safeName("..").empty(), "safeName");
}

static const script::Param* param(const script::Info& info, const std::string& key)
{
    for (const auto& p : info.params)
        if (p.key == key) return &p;
    return nullptr;
}

static bool is(const script::Param* p, double def, double min, double max, double step, double value, int digits)
{
    return p && p->hasDefault && p->def == def && p->min == min && p->max == max && p->step == step && p->value == value && p->digits == digits;
}

static void testScript(const std::string& assets)
{
    GDir* dir = g_dir_open((assets + "/Liveprog").c_str(), 0, nullptr);
    int scripts = 0, params = 0;
    while (dir) {
        const char* name = g_dir_read_name(dir);
        if (!name) break;
        params += int(script::parse(read(assets + "/Liveprog/" + name)).params.size());
        scripts++;
    }
    if (dir) g_dir_close(dir);
    check(scripts > 0 && params > 0, "script: parsed " + std::to_string(scripts) + " bundled, " + std::to_string(params) + " parameters");

    const std::string rotate = read(assets + "/Liveprog/3d_rotate.eel");
    const auto r = script::parse(rotate);
    check(r.description == "3D rotate (headphones) - pan + ITD + head shadow" && r.params.size() == 5, "3d_rotate: header");
    check(is(param(r, "period"), 8, 1, 30, 0.5, 8, 2) && is(param(r, "depth"), 0.9, 0, 1, 0.05, 0.9, 2)
              && is(param(r, "width"), 0.2, 0, 1, 0.05, 0.2, 2) && is(param(r, "shadow"), 0.8, 0, 1, 0.05, 0.8, 2)
              && is(param(r, "dir"), 1, -1, 1, 2, 1, 0),
          "3d_rotate: ranges, steps, values");
    check(param(r, "width") && param(r, "width")->text == "Keep original stereo (0 = full 3D)", "3d_rotate: label");

    const std::string wide = read(assets + "/Liveprog/autoWideness.eel");
    const auto w = script::parse(wide);
    check(w.description == "Auto-Wideness" && w.tags == std::vector<std::string>{"processing", "stereo"} && w.params.size() == 10,
          "autoWideness: header and tags");
    const auto* s7 = param(w, "slider7");
    check(is(s7, 0, 0, 2, 1, 0, 0) && s7->options == std::vector<std::string>{"Left and right", "Left", "Right"} && s7->text == "0% Signal",
          "autoWideness: list");
    check(is(param(w, "slider1"), -18, -60, 0, 1, -18, 0) && is(param(w, "slider11"), 20000, 20, 20000, 10, 20000, 0),
          "autoWideness: ranges");

    const auto d = script::parse(read(assets + "/Liveprog/depthsurround.eel"));
    check(is(param(d, "strength"), 800, 0, 1200, 0.1, 853.64, 2), "depthsurround: default step, value apart from default");

    if (const auto* p = param(r, "depth")) {
        const std::string changed = script::setValue(rotate, *p, 0.35);
        std::string expected = rotate;
        expected.replace(expected.find("depth  = 0.9;"), 13, "depth  = 0.35;");
        const auto again = script::parse(changed);
        check(changed == expected && param(again, "depth")->value == 0.35, "setValue: only that number");
    }
    if (const auto* p = param(w, "slider1")) {
        const auto again = script::parse(script::setValue(wide, *p, -33));
        check(param(again, "slider1")->value == -33 && param(again, "slider2")->value == -6, "setValue: negative integer");
    }
    script::Param tie;
    tie.key = "a";
    tie.digits = 0;
    check(script::setValue("a=1;", tie, 2.5) == "a=3;" && script::setValue("a=1;", tie, -0.0) == "a=0;", "setValue: ties and zero");
    tie.digits = 2;
    check(script::setValue("a=1;", tie, 0.125) == "a=0.13;" && script::setValue("b=1;", tie, 2) == "b=1;", "setValue: absent variable");
    const auto skipped = script::parse("x:1<0,2>X\ny:1<0,2>Y\nz:1<2,0>Z\nmy.x=1;\ny = 1;\nz=1;\n");
    check(skipped.params.size() == 1 && skipped.params[0].key == "y", "script: unassigned and empty ranges skipped");
    check(script::parse("\xe9 x\r\nv:<0,1>Caf\xe9\r\nv=1;\r\n").params.size() == 1, "script: latin-1 and CRLF");
}

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s assets\n", argv[0]);
        return 2;
    }
    // Decimal commas must not reach any file.
    for (const char* locale : {"es_ES.UTF-8", "es_ES.utf8", "es_MX.utf8", "de_DE.utf8"})
        if (std::setlocale(LC_ALL, locale)) break;
    std::printf("decimal point of the locale: %s\n", std::localeconv()->decimal_point);

    char* made = g_dir_make_tmp("jdsp-archive-XXXXXX", nullptr);
    if (!made) return 2;
    const std::string tmp = made;
    g_free(made);

    testTar(tmp);
    testGzip(tmp);
    testPreset(tmp);
    testBackup(tmp);
    testScript(argv[1]);
    removeTree(tmp);

    if (failures) std::printf("FAILED: %d failures\n", failures);
    else std::printf("PASSED: 0 failures\n");
    return failures != 0;
}
