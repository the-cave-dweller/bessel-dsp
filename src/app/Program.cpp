#include "Program.h"
#include "Studio.h"
#include "Benchmark.h"
#include "Core.h"
#include "Files.h"
#include "Guardian.h"
#include "I18n.h"
#include <clocale>
#include <cstring>
#include <glib-unix.h>

namespace app {

namespace {

Core* theCore = nullptr;
Front theFront;

gboolean quitNow(gpointer application)
{
    g_application_quit(G_APPLICATION(application));
    return G_SOURCE_REMOVE;
}

void startup(GApplication* application, gpointer)
{
    theCore = new Core;
    if (!theCore->start())
        g_printerr("bessel-dsp: the folders of the user cannot be written\n");
    i18n::load(theCore->app.get("language"));
    // It keeps processing without a window, until it is told to quit.
    g_application_hold(application);
    for (int sig : {SIGTERM, SIGINT, SIGHUP})
        g_unix_signal_add(sig, quitNow, application);
}

void shutdown(GApplication*, gpointer)
{
    if (theFront.end)
        theFront.end();
    // The streams go back to the output and the virtual sink is removed.
    delete theCore;
    theCore = nullptr;
}

int commandLine(GApplication* application, GApplicationCommandLine* line, gpointer)
{
    GVariantDict* options = g_application_command_line_get_options_dict(line);
    gboolean hidden = FALSE, quit = FALSE, status = FALSE;
    const gchar *power = nullptr, *preset = nullptr;
    g_variant_dict_lookup(options, "hidden", "b", &hidden);
    g_variant_dict_lookup(options, "quit", "b", &quit);
    g_variant_dict_lookup(options, "status", "b", &status);
    g_variant_dict_lookup(options, "power", "&s", &power);
    g_variant_dict_lookup(options, "load-preset", "&s", &preset);
    if (quit) {
        g_application_quit(application);
        return 0;
    }
    int result = 0;
    bool command = false;
    if (power) {
        command = true;
        const std::string wanted = power;
        if (wanted == "on" || wanted == "off")
            theCore->dsp.set("powered_on", wanted == "on");
        else if (wanted == "toggle")
            theCore->dsp.set("powered_on", !theCore->dsp.flag("powered_on"));
        else {
            g_application_command_line_printerr(line, "--power takes on, off or toggle\n");
            result = 2;
        }
    }
    if (preset) {
        command = true;
        std::string name = preset;
        if (files::extension(name) != ".tar")
            name += ".tar";
        if (!theCore->loadPreset(name)) {
            g_application_command_line_printerr(line, "The preset \"%s\" could not be loaded\n", preset);
            result = 1;
        }
    }
    if (status) {
        command = true;
        g_application_command_line_print(line, "Power: %s\n%s", theCore->dsp.flag("powered_on") ? "on" : "off", theCore->report().c_str());
    }
    if (!hidden && !command && theFront.show)
        theFront.show();
    return result;
}

int localOptions(GApplication*, GVariantDict* options, gpointer)
{
    if (g_variant_dict_contains(options, "version")) {
        g_print("bessel-dsp %s\n", APP_VERSION);
        return 0;
    }
    if (g_variant_dict_contains(options, "benchmark"))
        return benchmark();
    return -1; // go on
}

} // namespace

bool sideProcess(int argc, char** argv, int& status)
{
    if (argc == 2 && (!std::strcmp(argv[1],"--studio-bench") || !std::strcmp(argv[1],"--studio-curve"))) {
        status=studio::worker(!std::strcmp(argv[1],"--studio-bench"));
        return true;
    }
    if (argc > 1 && !std::strcmp(argv[1], "--guardian")) {
        status = audio::guardianMain();
        return true;
    }
    return false;
}

void setLocale()
{
    std::setlocale(LC_ALL, "");
    // The DSP library and the files it shares with other versions read and
    // write numbers with a point, whatever the language.
    std::setlocale(LC_NUMERIC, "C");
}

int run(GApplication* application, int argc, char** argv, Front front)
{
    theFront = std::move(front);
    const GOptionEntry entries[] = {
        {"hidden", 0, 0, G_OPTION_ARG_NONE, nullptr, "Start without showing the window", nullptr},
        {"power", 'p', 0, G_OPTION_ARG_STRING, nullptr, "Turn the effects on or off", "on|off|toggle"},
        {"load-preset", 'l', 0, G_OPTION_ARG_STRING, nullptr, "Load a preset of the library", "NAME"},
        {"status", 's', 0, G_OPTION_ARG_NONE, nullptr, "Print the state of the processing", nullptr},
        {"quit", 'q', 0, G_OPTION_ARG_NONE, nullptr, "Quit the running program", nullptr},
        {"benchmark", 0, 0, G_OPTION_ARG_NONE, nullptr, "Measure the processor time the effects take on this device", nullptr},
        {"version", 'v', 0, G_OPTION_ARG_NONE, nullptr, "Print the version", nullptr},
        {nullptr, 0, 0, G_OPTION_ARG_NONE, nullptr, nullptr, nullptr},
    };
    g_application_add_main_option_entries(application, entries);
    g_signal_connect(application, "startup", G_CALLBACK(startup), nullptr);
    g_signal_connect(application, "shutdown", G_CALLBACK(shutdown), nullptr);
    g_signal_connect(application, "command-line", G_CALLBACK(commandLine), nullptr);
    g_signal_connect(application, "handle-local-options", G_CALLBACK(localOptions), nullptr);
    const int status = g_application_run(application, argc, argv);
    theFront = {};
    return status;
}

void windowClosed(GApplication* application)
{
    if (theCore && !theCore->app.flag("background"))
        g_idle_add(quitNow, application);
}

} // namespace app
