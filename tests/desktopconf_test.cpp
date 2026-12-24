// Settings and presets of JamesDSP for Linux, brought into this program.
#include "Archive.h"
#include "DesktopConf.h"

#include <glib.h>
#include <glib/gstdio.h>

#include <cstdio>
#include <string>
#include <vector>

static int failures = 0;

static void check(bool ok, const std::string& what, const std::string& got = {})
{
    std::printf("%s %s%s%s\n", ok ? "ok  " : "FAIL", what.c_str(), got.empty() ? "" : ": ", got.c_str());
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

static int count(const std::string& folder)
{
    int n = 0;
    if (GDir* dir = g_dir_open(folder.c_str(), 0, nullptr)) {
        while (g_dir_read_name(dir)) n++;
        g_dir_close(dir);
    }
    return n;
}

// The file JDSP4Linux comes with.
static const char* kTheirs = R"(bass_enable=false
bass_maxgain=5
compander_enable=false
compander_granularity=2
compander_timeconstant=0.22
compander_time_freq_transforms=0
compander_response="95.0;200.0;400.0;800.0;1600.0;3400.0;7500.0;0;0;0;0;0;0;0"
convolver_enable=false
convolver_file=""
convolver_optimization_mode=0
convolver_waveform_edit="-80;-100;0;0;0;0"
crossfeed_bs2b_fcut=700
crossfeed_bs2b_feed=60
crossfeed_enable=false
crossfeed_mode=0
ddc_enable=false
ddc_file=""
reverb_bassboost=0.25000
reverb_decay=2.10000
reverb_delay=0.00000
reverb_enable=false
reverb_finaldry=-7.00000
reverb_finalwet=-9.00000
reverb_lfo_spin=0.70000
reverb_lfo_wander=0.30000
reverb_lpf_bass=600
reverb_lpf_damp=9000
reverb_lpf_input=18000
reverb_lpf_output=17000
reverb_osf=1
reverb_reflection_amount=0.30000
reverb_reflection_factor=1.00000
reverb_reflection_width=0.70000
reverb_wet=-8.00000
reverb_width=1.00000
liveprog_enable=false
liveprog_file=""
master_enable=true
master_limrelease=60
master_limthreshold=0
master_postgain=0
stereowide_enable=false
stereowide_level=60
graphiceq_enable=false
graphiceq_param="GraphicEQ: 25 0; 40 0; 63 0; 100 0; 160 0; 250 0; 400 0; 630 0; 1000 0; 1600 0; 2500 0; 4000 0; 6300 0; 10000 0; 16000 0"
tone_enable=false
tone_eq="25.0;40.0;63.0;100.0;160.0;250.0;400.0;630.0;1000.0;1600.0;2500.0;4000.0;6300.0;10000.0;16000.0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0"
tone_filtertype=0
tone_interpolation=0
tube_enable=false
tube_pregain=200
)";

// One a person has changed: Windows line ends, a group, comments, every effect on.
static std::string changed(const std::string& folder)
{
    return "[General]\r\n# my settings\r\n"
           "master_enable=true\r\nmaster_limthreshold=-1.50000\r\nmaster_limrelease=120\r\nmaster_postgain=3 # louder\r\n"
           "bass_enable=true\r\nbass_maxgain=9\r\n"
           "compander_enable=true\r\ncompander_time_freq_transforms=2\r\ncompander_granularity=3\r\ncompander_timeconstant=0.30000\r\n"
           "tone_enable=true\r\ntone_filtertype=3\r\ntone_interpolation=1\r\n"
           "tone_eq=\"25.0;40.0;63.0;100.0;160.0;250.0;400.0;630.0;1000.0;1600.0;2500.0;4000.0;6300.0;10000.0;16000.0;"
           "4;3;2;1;0;0;0;0;0;0;0;1;2;3;4\"\r\n"
           "graphiceq_enable=true\r\ngraphiceq_param=\"GraphicEQ: 20 3; 1000 0; 16000 -2\"\r\n"
           "tube_enable=true\r\ntube_pregain=450\r\n"
           "stereowide_enable=true\r\nstereowide_level=80\r\n"
           "crossfeed_enable=true\r\ncrossfeed_mode=99\r\ncrossfeed_bs2b_fcut=650\r\ncrossfeed_bs2b_feed=95\r\n"
           "reverb_enable=true\r\nreverb_osf=2\r\nreverb_reflection_amount=0.30000\r\nreverb_finalwet=-9.00000\r\nreverb_finaldry=-7.00000\r\n"
           "reverb_reflection_factor=1.00000\r\nreverb_reflection_width=0.70000\r\nreverb_width=1.00000\r\nreverb_wet=-8.00000\r\n"
           "reverb_lfo_wander=0.30000\r\nreverb_bassboost=0.25000\r\nreverb_lfo_spin=0.70000\r\nreverb_lpf_input=18000\r\n"
           "reverb_lpf_bass=600\r\nreverb_lpf_damp=9000\r\nreverb_lpf_output=17000\r\nreverb_decay=8.00000\r\nreverb_delay=35.00000\r\n"
           "ddc_enable=true\r\nddc_file=\"/home/someone/.config/jamesdsp/vdc/Phones.vdc\"\r\n"
           "convolver_enable=true\r\nconvolver_optimization_mode=2\r\nconvolver_waveform_edit=\"-80;-100;23;12;17;28\"\r\n"
           "convolver_file=\""
        + folder + "/irs/Room.wav\"\r\n"
                   "liveprog_enable=true\r\nliveprog_file=\"/home/someone/.config/jamesdsp/liveprog/mine.eel\"\r\n";
}

static void testSettings(const std::string& tmp)
{
    const std::string library = tmp + "/library";
    app::Values v;
    check(desktopconf::looksLike(kTheirs), "the file of JamesDSP for Linux is known");
    check(!desktopconf::looksLike("") && !desktopconf::looksLike("just some text\n") && !desktopconf::looksLike("volume=3\nmute=false\n")
              && !desktopconf::looksLike(std::string("master_enable=true\nbass_enable=true\n\0", 37))
              && !desktopconf::looksLike(archive::makePreset(v, library)),
          "other files are not taken for it");
    check(!desktopconf::convert("volume=3\n", "", library, v) && v.empty(), "and bring nothing");

    check(desktopconf::convert(kTheirs, "", library, v), "its defaults convert");
    check(v.size() == archive::presetKeys().size(), "every key of a preset is there", std::to_string(v.size()));
    check(v["limiter_threshold"] == "0" && v["limiter_release"] == "60" && v["output_postgain"] == "0", "output control");
    check(v["bass_enable"] == "false" && v["bass_max_gain"] == "5", "bass");
    check(v["compander_granularity"] == "2" && v["compander_timeconstant"] == "0.22" && v["compander_tftransforms"] == "0"
              && v["compander_response"] == "95.0;200.0;400.0;800.0;1600.0;3400.0;7500.0;0;0;0;0;0;0;0",
          "compander");
    check(v["eq_bands"] == app::dspDefaults().at("eq_bands") && v["eq_filter_type"] == "0" && v["eq_interpolation"] == "0", "equalizer");
    check(v["geq_nodes"].rfind("GraphicEQ: 25 0; 40 0;", 0) == 0, "graphic equalizer", v["geq_nodes"]);
    check(v["tube_drive"] == "2" && v["stereowide_mode"] == "60", "tube in dB and stereo width", v["tube_drive"]);
    check(v["bs2b_crossfeed_mode"] == "0" && v["crossfeed_custom"].empty(), "crossfeed mode");
    check(v["reverb_preset"] == "1" && v["reverb_custom"].empty(), "its reverb is a room type of the list", v["reverb_preset"]);
    check(v["ddc_file"].empty() && v["convolver_file"].empty() && v["liveprog_file"].empty(), "no files");
    check(v["peq_bands"] == "PEQ: " && v["magma_enable"] == "false", "what it does not have stays at its default");
}

static void testChanged(const std::string& tmp)
{
    const std::string theirs = tmp + "/config/jamesdsp", library = tmp + "/library";
    write(theirs + "/irs/Room.wav", "RIFFroom");
    write(theirs + "/vdc/Phones.vdc", "SR_44100:1,0,0,0,0\n");
    write(theirs + "/liveprog/mine.eel", "desc: mine\n@sample\nspl0=spl0;\n");
    write(theirs + "/presets/Night.conf", changed(theirs));
    // A script of the same name with other contents is already in the library.
    write(library + "/Liveprog/mine.eel", "desc: another\n");

    app::Values v;
    check(desktopconf::convert(changed(theirs), theirs + "/presets", library, v), "changed settings convert");
    check(v["limiter_threshold"] == "-1.5" && v["limiter_release"] == "120" && v["output_postgain"] == "3", "numbers, with a comment after one",
          v["output_postgain"]);
    check(v["bass_enable"] == "true" && v["bass_max_gain"] == "9" && v["compander_enable"] == "true" && v["compander_tftransforms"] == "2"
              && v["compander_granularity"] == "3" && v["compander_timeconstant"] == "0.3",
          "bass and compander");
    check(v["eq_enable"] == "true" && v["eq_filter_type"] == "3" && v["eq_interpolation"] == "1"
              && v["eq_bands"].rfind(";4;3;2;1;0;0;0;0;0;0;0;1;2;3;4") != std::string::npos,
          "equalizer bands");
    check(v["geq_enable"] == "true" && v["geq_nodes"] == "GraphicEQ: 20 3; 1000 0; 16000 -2", "graphic equalizer nodes");
    check(v["tube_enable"] == "true" && v["tube_drive"] == "4.5" && v["stereowide_mode"] == "80", "tube and stereo width");
    check(v["bs2b_crossfeed_enable"] == "true" && v["crossfeed_custom"] == "650;95" && v["bs2b_crossfeed_mode"] == "1",
          "crossfeed set by hand keeps its cut and feed", v["crossfeed_custom"]);
    check(v["reverb_enable"] == "true" && v["reverb_custom"] == "2;0.3;-9;-7;1;0.7;1;-8;0.3;0.25;0.7;18000;600;9000;17000;8;35",
          "reverb set by hand keeps every value", v["reverb_custom"]);
    check(v["reverb_preset"] != "15" && v["reverb_preset"] != "3", "with the nearest room type of the list behind", v["reverb_preset"]);
    check(v["convolver_mode"] == "2" && v["convolver_adv_imp"] == "-80;-100;23;12;17;28", "convolver options");
    check(v["convolver_file"] == "Convolver/Room.wav" && read(library + "/Convolver/Room.wav") == "RIFFroom",
          "impulse response found where it says", v["convolver_file"]);
    check(v["ddc_file"] == "DDC/Phones.vdc" && read(library + "/DDC/Phones.vdc") == "SR_44100:1,0,0,0,0\n",
          "DDC file of another computer found beside the preset", v["ddc_file"]);
    check(v["liveprog_file"] == "Liveprog/mine (2).eel" && read(library + "/Liveprog/mine.eel") == "desc: another\n"
              && read(library + "/Liveprog/mine (2).eel").rfind("desc: mine", 0) == 0,
          "a script whose name is taken gets a number", v["liveprog_file"]);

    app::Values again;
    check(desktopconf::convert(changed(theirs), theirs + "/presets", library, again) && again == v && count(library + "/Liveprog") == 2
              && count(library + "/Convolver") == 1,
          "a second time reuses the files");

    app::Values gone;
    removeTree(theirs + "/vdc");
    removeTree(library + "/DDC");
    check(desktopconf::convert(changed(theirs), theirs + "/presets", library, gone) && gone["ddc_file"].empty() && gone["ddc_enable"] == "true",
          "a file that is nowhere is left out");

    // As a preset of this program, and back.
    app::Values back;
    check(archive::applyPreset(archive::makePreset(v, library), library, back) == archive::Error::None && back["reverb_custom"] == v["reverb_custom"]
              && back["crossfeed_custom"] == "650;95" && back["tube_drive"] == "4.5" && back["liveprog_file"] == "Liveprog/mine (2).eel",
          "a preset keeps what was brought");
}

static void testFolder(const std::string& tmp)
{
    const std::string theirs = tmp + "/config/jamesdsp", library = tmp + "/library2";
    write(theirs + "/audio.conf", kTheirs);
    write(theirs + "/vdc/Phones.vdc", "SR_44100:1,0,0,0,0\n");
    write(theirs + "/presets/Day.conf", kTheirs);
    write(theirs + "/presets/notes.txt", "not a preset");
    write(theirs + "/presets/Broken.conf", "nothing here");
    write(theirs + "/irs/readme.txt", "not an impulse response");
    write(theirs + "/irs_favorites/Hall.irs", "irs");
    write(library + "/Liveprog/mine.eel", "desc: kept\n");

    g_setenv("XDG_CONFIG_HOME", (tmp + "/config").c_str(), TRUE);
    check(desktopconf::folder() == theirs, "its folder is found", desktopconf::folder());

    desktopconf::Brought b = desktopconf::bringAll(theirs, library, "JamesDSP for Linux");
    check(b.presets == 3 && exists(library + "/Presets/Night.tar") && exists(library + "/Presets/Day.tar")
              && exists(library + "/Presets/JamesDSP for Linux.tar") && count(library + "/Presets") == 3,
          "its presets and its settings become presets", std::to_string(b.presets));
    check(b.files == 3 && read(library + "/Convolver/Room.wav") == "RIFFroom" && read(library + "/Convolver/Hall.irs") == "irs"
              && read(library + "/DDC/Phones.vdc") == "SR_44100:1,0,0,0,0\n" && !exists(library + "/Convolver/readme.txt"),
          "its files come along", std::to_string(b.files));
    check(read(library + "/Liveprog/mine.eel") == "desc: kept\n", "a file already here is left alone");

    app::Values night;
    check(archive::applyPreset(read(library + "/Presets/Night.tar"), library, night) == archive::Error::None
              && night["convolver_file"] == "Convolver/Room.wav" && night["ddc_file"] == "DDC/Phones.vdc" && night["reverb_custom"].size() > 30,
          "a preset brought this way names its files in the library", night["convolver_file"]);

    b = desktopconf::bringAll(theirs, library, "JamesDSP for Linux");
    check(b.presets == 0 && b.files == 0 && count(library + "/Presets") == 3, "a second time brings nothing",
          std::to_string(b.presets) + " " + std::to_string(b.files));

    write(theirs + "/presets/Day.conf", std::string(kTheirs) + "bass_enable=true\n");
    b = desktopconf::bringAll(theirs, library, "JamesDSP for Linux");
    check(b.presets == 1 && exists(library + "/Presets/Day (2).tar"), "a preset that changed there comes as another",
          std::to_string(b.presets));

    g_setenv("XDG_CONFIG_HOME", (tmp + "/nothing").c_str(), TRUE);
    check(desktopconf::folder().empty(), "no folder, nothing to bring");
}

int main()
{
    char* made = g_dir_make_tmp("jdsp-desktopconf-XXXXXX", nullptr);
    const std::string tmp = made;
    g_free(made);
    testSettings(tmp);
    testChanged(tmp);
    testFolder(tmp);
    removeTree(tmp);
    std::printf("%s: %d failures\n", failures ? "FAILED" : "PASSED", failures);
    return failures ? 1 : 0;
}
