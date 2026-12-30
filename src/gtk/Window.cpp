// The window, its theme and the main screen: the output in use, the cards
// of the effects and the bar with the power button.
#include "Archive.h"
#include "Files.h"
#include "Themes.h"
#include "Ui.h"
#include <algorithm>
#include <vector>
#include <cmath>
#include <map>
#include <memory>

namespace ui {

namespace {

GtkWindow* theWindow = nullptr;
AdwNavigationView* theNavigation = nullptr;
AdwToastOverlay* theToasts = nullptr;
GtkCssProvider* themeProvider = nullptr;
guint meterTimer = 0;

// ---------------------------------------------------------------- theme
std::string mix(const char* a, const char* b, double share)
{
    GdkRGBA x, y;
    gdk_rgba_parse(&x, a);
    gdk_rgba_parse(&y, b);
    char out[16];
    g_snprintf(out, sizeof out, "#%02x%02x%02x", (int)std::lround((x.red + (y.red - x.red) * share) * 255),
               (int)std::lround((x.green + (y.green - x.green) * share) * 255),
               (int)std::lround((x.blue + (y.blue - x.blue) * share) * 255));
    return out;
}

std::string themeCss()
{
    const bool night = dark();
    const std::string name = prefs().get("theme");
    const Theme* theme = nullptr;
    for (const Theme& candidate : kThemes)
        if (name == candidate.id)
            theme = &candidate;
    std::string css;
    auto define = [&css](const char* colour, const std::string& value) { css += std::string("@define-color ") + colour + " " + value + ";\n"; };
    const bool black = night && prefs().flag("pure_black");
    if (!theme) {
        // The colours of the system; ours are derived from them.
        if (black) {
            define("window_bg_color", "#000000");
            define("view_bg_color", "#000000");
            define("headerbar_bg_color", "#000000");
            define("card_bg_color", "#141414");
        }
        define("jd_primary", "@accent_color");
        define("jd_container", night ? "mix(@window_bg_color, @accent_bg_color, 0.45)" : "mix(@window_bg_color, @accent_bg_color, 0.3)");
        define("jd_on_container", "@window_fg_color");
        define("jd_fab", "@accent_bg_color");
        define("jd_on_fab", "@accent_fg_color");
        define("jd_variant", "alpha(@window_fg_color, 0.12)");
        return css;
    }
    const Palette& p = night ? theme->dark : theme->light;
    const std::string background = black ? "#000000" : p.background, surface = black ? "#000000" : p.surface;
    const std::string cardColour = mix(surface.c_str(), p.primary, black ? 0.10 : 0.06), raised = mix(surface.c_str(), p.primary, 0.11);
    define("accent_bg_color", p.primary);
    define("accent_fg_color", p.onPrimary);
    define("accent_color", p.primary);
    define("window_bg_color", background);
    define("window_fg_color", p.onBackground);
    define("view_bg_color", surface);
    define("view_fg_color", p.onSurface);
    define("headerbar_bg_color", background);
    define("headerbar_fg_color", p.onBackground);
    define("headerbar_backdrop_color", background);
    define("card_bg_color", cardColour);
    define("card_fg_color", p.onSurface);
    define("dialog_bg_color", raised);
    define("dialog_fg_color", p.onSurface);
    define("popover_bg_color", raised);
    define("popover_fg_color", p.onSurface);
    define("sidebar_bg_color", background);
    define("jd_primary", p.primary);
    define("jd_container", p.secondaryContainer);
    define("jd_on_container", p.onSecondaryContainer);
    define("jd_fab", p.primaryContainer);
    define("jd_on_fab", p.onPrimaryContainer);
    define("jd_variant", p.surfaceVariant);
    // libadwaita 1.6 and later read variables; they came with GTK 4.16.
    if (gtk_get_minor_version() >= 16) {
        css += ":root {\n";
        auto var = [&css](const char* v, const std::string& value) { css += std::string("  --") + v + ": " + value + ";\n"; };
        var("accent-bg-color", p.primary);
        var("accent-fg-color", p.onPrimary);
        var("accent-color", p.primary);
        var("window-bg-color", background);
        var("window-fg-color", p.onBackground);
        var("view-bg-color", surface);
        var("view-fg-color", p.onSurface);
        var("headerbar-bg-color", background);
        var("headerbar-fg-color", p.onBackground);
        var("headerbar-backdrop-color", background);
        var("card-bg-color", cardColour);
        var("card-fg-color", p.onSurface);
        var("dialog-bg-color", raised);
        var("dialog-fg-color", p.onSurface);
        var("popover-bg-color", raised);
        var("popover-fg-color", p.onSurface);
        var("sidebar-bg-color", background);
        css += "}\n";
    }
    return css;
}

// ----------------------------------------------------------- main screen
std::string stateText(const audio::Status& s)
{
    std::string text;
    switch (s.state) {
    case audio::State::Off: text = t("x_state_off"); break;
    case audio::State::Connecting: text = t("x_state_connecting"); break;
    case audio::State::NoOutput: text = t("x_state_no_output"); break;
    case audio::State::Idle: text = t("x_state_idle"); break;
    case audio::State::Failed: text = t("x_state_failed"); break;
    case audio::State::Running:
        text = t("x_state_running");
        if (s.rate)
            text += " · " + number(s.rate / 1000.0, 1) + " kHz";
        break;
    }
    return prefs().flag("profiles") ? std::string(t("device_profile_status")) + " · " + text : text;
}

GtkWidget* deviceCard()
{
    GtkWidget* load = text("", "jd-load");
    gtk_label_set_wrap(GTK_LABEL(load), FALSE);
    gtk_widget_set_valign(load, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(load, t("x_load"));
    GtkWidget* symbol = icon("device_unknown");
    GtkWidget* device = row({" ", " "});
    adw_action_row_add_prefix(ADW_ACTION_ROW(device), symbol);
    adw_action_row_add_suffix(ADW_ACTION_ROW(device), load);
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(device), TRUE);
    on(device, "activated", [] {
        if (prefs().flag("profiles"))
            profileMenu();
        else
            openSettings("audio");
    });
    GtkWidget* meter = gtk_progress_bar_new();
    addStyle(meter, "jd-meter");
    gtk_accessible_update_state(GTK_ACCESSIBLE(meter), GTK_ACCESSIBLE_STATE_HIDDEN, TRUE, -1);

    GtkWidget* c = box(GTK_ORIENTATION_VERTICAL, 0, {rows({device}), meter});
    addStyle(c, "card");
    addStyle(c, "jd-card");
    gtk_widget_set_overflow(c, GTK_OVERFLOW_HIDDEN);

    // The level and the load only move while something plays and the window
    // is on screen: a closed or covered window costs nothing.
    auto tick = [meter, load]() -> bool {
        const audio::Meter m = core().meter();
        const double db = m.peak > 0 ? 20 * std::log10(m.peak) : -99;
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(meter), std::clamp((db + 60) / 60, 0.0, 1.0));
        gtk_label_set_text(GTK_LABEL(load), (fixed(m.load * 100.0, m.load < 0.1 ? 1 : 0) + "\u00a0%\n" + (db<=-99 ? "−∞" : fixed(db,1))+" dBFS").c_str());
        return true;
    };
    auto* ticker = new std::function<bool()>(tick);
    g_object_set_data_full(G_OBJECT(c), "jd-tick", ticker, [](gpointer data) {
        if (meterTimer)
            g_source_remove(meterTimer);
        meterTimer = 0;
        delete static_cast<std::function<bool()>*>(data);
    });
    auto update = [device, symbol, meter, load, ticker] {
        const audio::Status s = core().status();
        std::string name = s.output.description.empty() ? s.output.name : s.output.description;
        if (!s.output.portDescription.empty())
            name = s.output.portDescription + " · " + name;
        setTitle(device, name.empty() ? t("x_no_outputs") : name);
        setSummary(device, stateText(s));
        setIcon(symbol, outputIcon(s.output.kind));
        const bool moving = s.state == audio::State::Running && theWindow && !gtk_window_is_suspended(theWindow);
        if (moving && !meterTimer) {
            meterTimer = g_timeout_add(100, [](gpointer data) -> gboolean {
                return (*static_cast<std::function<bool()>*>(data))() ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
            }, ticker);
        } else if (!moving && meterTimer) {
            g_source_remove(meterTimer);
            meterTimer = 0;
        }
        if (!moving) {
            gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(meter), 0);
            gtk_label_set_text(GTK_LABEL(load), "");
        }
    };
    core().listen(c, app::Topic::Status, update);
    prefs().bind(c, {"profiles"}, update);
    onWhile(c, theWindow, "notify::suspended", update);
    return c;
}

// What stops the sound from being processed, and the way out of it.
GtkWidget* problemNote()
{
    GtkWidget* holder = box(GTK_ORIENTATION_VERTICAL, 0);
    auto update = [holder] {
        clear(holder);
        const audio::Status s = core().status();
        if (s.state != audio::State::Failed && s.state != audio::State::NoOutput)
            return;
        const bool failed = s.state == audio::State::Failed;
        std::string message = t(failed ? "x_problem_failed" : "x_problem_no_output");
        if (!s.detail.empty())
            message += "\n" + s.detail;
        GtkWidget* button = gtk_button_new();
        gtk_button_set_child(GTK_BUTTON(button), note(message, "warning"));
        addStyle(button, "flat");
        addStyle(button, "jd-problem");
        on(button, "clicked", [failed] {
            if (failed)
                core().restartAudio();
            else
                openSettings("audio");
        });
        gtk_box_append(GTK_BOX(holder), button);
    };
    update();
    return core().listen(holder, app::Topic::Status, update);
}

GtkWidget* bottomBar()
{
    GtkWidget* power = gtk_button_new();
    gtk_button_set_child(GTK_BUTTON(power), icon("power_settings", 28));
    addStyle(power, "jd-fab");
    gtk_widget_set_tooltip_text(power, t("power_button_alt"));
    gtk_accessible_update_property(GTK_ACCESSIBLE(power), GTK_ACCESSIBLE_PROPERTY_LABEL, t("power_button_alt"), -1);
    on(power, "clicked", [] { dsp().set("powered_on", !dsp().flag("powered_on")); });
    dsp().bind(power, {"powered_on"}, [power] { setStyle(power, "off", !dsp().flag("powered_on")); });

    GtkWidget* more = iconButton("more_vert", t("x_more"), {});
    on(more, "clicked", [more] {
        menu(more, {{t("action_revert"), "history", [] { confirm(t("revert_confirmation_title"), t("revert_confirmation"), [] { core().revert(); }); }},
                    {t("profiles_section_header"), "headphones", [] { openSettings("profiles"); }},
                    {t("x_quit"), "power_settings", [] { g_application_quit(g_application_get_default()); }}});
    });
    GtkWidget* start = box(GTK_ORIENTATION_HORIZONTAL, 2, {iconButton("settings", t("action_settings"), [] { openSettings(); })});
    GtkWidget* end = box(GTK_ORIENTATION_HORIZONTAL, 2,
                         {iconButton("folder_special", t("action_presets"), [] { openLibrary("Presets", {}, {}); }),
                          iconButton("app_blocking", t("action_blocked_apps"), [] { openApps(); }), more});
    GtkWidget* bar = gtk_center_box_new();
    gtk_center_box_set_start_widget(GTK_CENTER_BOX(bar), start);
    gtk_center_box_set_center_widget(GTK_CENTER_BOX(bar), power);
    gtk_center_box_set_end_widget(GTK_CENTER_BOX(bar), end);
    addStyle(bar, "jd-bottombar");
    return bar;
}

AdwNavigationPage* mainPage()
{
    GtkWidget* content = column({problemNote(), deviceCard(), cards()});
    GtkWidget* clamp = adw_clamp_new();
    adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 640);
    adw_clamp_set_child(ADW_CLAMP(clamp), content);
    GtkWidget* scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), clamp);

    GtkWidget* view = adw_toolbar_view_new();
    GtkWidget* bar = headerBar();
    adw_header_bar_set_title_widget(ADW_HEADER_BAR(bar), adw_window_title_new("BesselDSP", nullptr));
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(view), bar);
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(view), withStudio(scroll));
    adw_toolbar_view_add_bottom_bar(ADW_TOOLBAR_VIEW(view), bottomBar());
    AdwNavigationPage* page = adw_navigation_page_new(view, "BesselDSP");
    adw_navigation_page_set_tag(page, "main");

    // What the engine could not do is said once, not on every new stream.
    static std::map<std::string, gint64> said;
    core().listen(GTK_WIDGET(page), app::Topic::Engine, [] {
        const jdsp::Event& e = core().event();
        switch (e.kind) {
        case jdsp::EventKind::FileMissing: {
            const gint64 now = g_get_monotonic_time();
            auto it = said.find(e.file);
            if (it != said.end() && now - it->second < 600 * G_USEC_PER_SEC)
                break;
            said[e.file] = now;
            toast(tf("x_file_missing", {files::stem(e.file)}));
            break;
        }
        case jdsp::EventKind::ConvolverError:
            toast(t(e.text == "params" ? "message_convolver_advimp_invalid" : "message_irs_corrupt"));
            break;
        case jdsp::EventKind::DdcError:
            toast(t("message_vdc_corrupt"));
            break;
        case jdsp::EventKind::LiveprogResult:
            // The editor shows the result of a script in its own console.
            if (e.code <= 0 && !g_object_get_data(G_OBJECT(theWindow), "jd-editor"))
                toast(std::string(t("message_liveprog_compile_fail")) + (e.text.empty() ? "" : "\n" + files::stem(e.file) + ": " + e.text));
            break;
        default:
            break;
        }
    });
    return page;
}

gboolean closing(GtkWindow* w, gpointer)
{
    int width = 0, height = 0;
    gtk_window_get_default_size(w, &width, &height);
    if (width > 0 && height > 0 && !gtk_window_is_maximized(w)) {
        prefs().set("window_width", (double)width);
        prefs().set("window_height", (double)height);
    }
    return FALSE;
}

void destroyed(GtkWindow*, gpointer)
{
    theWindow = nullptr;
    theNavigation = nullptr;
    theToasts = nullptr;
}

void schemeChanged(GObject*, GParamSpec*, gpointer) { applyTheme(); }

void build()
{
    gtk_widget_set_default_direction(i18n::rightToLeft() ? GTK_TEXT_DIR_RTL : GTK_TEXT_DIR_LTR);
    AdwNavigationPage* pages[] = {mainPage()};
    adw_navigation_view_replace(theNavigation, pages, 1);
}

} // namespace

GtkWindow* window() { return theWindow; }
AdwNavigationView* navigation() { return theNavigation; }
AdwToastOverlay* toasts() { return theToasts; }

// Phone shells say that windows have no buttons through the decoration
// layout of the system, which the bars already follow. Not all of them do,
// so having only screens of the size of a phone counts too. It is looked at
// again when a screen comes or goes: a docked phone gets its buttons back.
std::vector<GtkWidget*> theBars;

bool phoneScreen()
{
    GdkDisplay* display = gdk_display_get_default();
    GListModel* monitors = display ? gdk_display_get_monitors(display) : nullptr;
    const guint count = monitors ? g_list_model_get_n_items(monitors) : 0;
    for (guint i = 0; i < count; i++) {
        GdkMonitor* monitor = GDK_MONITOR(g_list_model_get_item(monitors, i));
        GdkRectangle area;
        gdk_monitor_get_geometry(monitor, &area);
        g_object_unref(monitor);
        if (std::min(area.width, area.height) >= 600)
            return false;
    }
    return count > 0;
}

void fitBar(GtkWidget* bar, bool phone)
{
    adw_header_bar_set_show_start_title_buttons(ADW_HEADER_BAR(bar), !phone);
    adw_header_bar_set_show_end_title_buttons(ADW_HEADER_BAR(bar), !phone);
}

void barGone(gpointer, GObject* bar)
{
    theBars.erase(std::remove(theBars.begin(), theBars.end(), reinterpret_cast<GtkWidget*>(bar)), theBars.end());
}

void screensChanged(GListModel*, guint, guint, guint, gpointer)
{
    const bool phone = phoneScreen();
    for (GtkWidget* bar : theBars)
        fitBar(bar, phone);
}

GtkWidget* headerBar()
{
    static bool watching = false;
    if (!watching && gdk_display_get_default()) {
        watching = true;
        g_signal_connect(gdk_display_get_monitors(gdk_display_get_default()), "items-changed", G_CALLBACK(screensChanged), nullptr);
    }
    GtkWidget* bar = adw_header_bar_new();
    theBars.push_back(bar);
    g_object_weak_ref(G_OBJECT(bar), barGone, nullptr);
    fitBar(bar, phoneScreen());
    return bar;
}

bool dark() { return adw_style_manager_get_dark(adw_style_manager_get_default()); }

const char* outputIcon(const std::string& kind)
{
    if (kind == "headphones") return "headphones";
    if (kind == "bluetooth") return "bluetooth";
    if (kind == "hdmi") return "settings_input_hdmi";
    if (kind == "speaker") return "speaker";
    if (kind == "usb") return "usb";
    return "device_unknown";
}

void applyTheme()
{
    AdwStyleManager* style = adw_style_manager_get_default();
    const std::string mode = prefs().get("theme_mode");
    adw_style_manager_set_color_scheme(style, mode == "light" ? ADW_COLOR_SCHEME_FORCE_LIGHT
                                                : mode == "dark" ? ADW_COLOR_SCHEME_FORCE_DARK : ADW_COLOR_SCHEME_DEFAULT);
    GdkDisplay* display = gdk_display_get_default();
    if (!themeProvider) {
        themeProvider = gtk_css_provider_new();
        gtk_style_context_add_provider_for_display(display, GTK_STYLE_PROVIDER(themeProvider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
        GtkCssProvider* fixed = gtk_css_provider_new();
        gtk_css_provider_load_from_resource(fixed, RESOURCE_PATH "/style.css");
        gtk_style_context_add_provider_for_display(display, GTK_STYLE_PROVIDER(fixed), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 2);
        g_object_unref(fixed);
        gtk_icon_theme_add_resource_path(gtk_icon_theme_get_for_display(display), RESOURCE_PATH "/icons");
        g_signal_connect(style, "notify::dark", G_CALLBACK(schemeChanged), nullptr);
    }
    gtk_css_provider_load_from_string(themeProvider, themeCss().c_str());
}

void showWindow(AdwApplication* application)
{
    if (theWindow) {
        gtk_window_present(theWindow);
        return;
    }
    applyTheme();
    theWindow = GTK_WINDOW(adw_application_window_new(GTK_APPLICATION(application)));
    gtk_window_set_title(theWindow, "BesselDSP");
    gtk_window_set_icon_name(theWindow, APP_ID);
    gtk_window_set_default_size(theWindow, (int)prefs().num("window_width"), (int)prefs().num("window_height"));
    gtk_widget_set_size_request(GTK_WIDGET(theWindow), 320, 400);
    theNavigation = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
    theToasts = ADW_TOAST_OVERLAY(adw_toast_overlay_new());
    adw_toast_overlay_set_child(theToasts, GTK_WIDGET(theNavigation));
    adw_application_window_set_content(ADW_APPLICATION_WINDOW(theWindow), GTK_WIDGET(theToasts));

    g_signal_connect(theWindow, "close-request", G_CALLBACK(closing), nullptr);
    g_signal_connect(theWindow, "destroy", G_CALLBACK(destroyed), nullptr);

    prefs().bind(GTK_WIDGET(theWindow), {"theme", "theme_mode", "pure_black"}, [] { applyTheme(); });
    // Another language: every text is made again.
    auto shown = std::make_shared<std::string>(prefs().get("language"));
    prefs().bind(GTK_WIDGET(theWindow), {"language"}, [shown] {
        if (*shown == prefs().get("language"))
            return;
        *shown = prefs().get("language");
        i18n::load(*shown);
        later([] {
            if (!theWindow)
                return;
            build();
            openSettings("appearance");
        });
    });
    build();
    gtk_window_present(theWindow);
    // For screenshots and tests: opens a screen right away.
    if (const char* open = g_getenv("BESSEL_OPEN")) {
        const std::string screen = open;
        later([screen] {
            if (!theWindow)
                return;
            if (screen == "graphic") openGraphic();
            else if (screen == "parametric") openParametric();
            else if (screen == "params") openParams();
            else if (screen == "apps") openApps();
            else if (screen == "autoeq") openAutoEq();
            else if (screen == "settings") openSettings();
            else if (screen.rfind("settings:", 0) == 0) openSettings(screen.c_str() + 9);
            else if (screen.rfind("editor:", 0) == 0) openEditor(screen.substr(7));
            else if (screen.rfind("library:", 0) == 0) openLibrary(screen.substr(8), {}, {});
        }, 300);
    }
}

} // namespace ui
