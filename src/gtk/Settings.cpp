// The pages of settings.
#include "Archive.h"
#include "DesktopConf.h"
#include "Paths.h"
#include "Themes.h"
#include "Ui.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace ui {

namespace {

GtkWidget* hint(const std::string& s)
{
    GtkWidget* l = text(s, "jd-hint");
    gtk_widget_set_margin_start(l, 14);
    gtk_widget_set_margin_end(l, 14);
    return l;
}

// ---------------------------------------------------------------- sound
std::string outputName(const audio::Output& o)
{
    return o.portDescription.empty() ? o.description : o.description + "\n" + o.portDescription;
}

GtkWidget* outputRow()
{
    GtkWidget* r = row({t("x_output"), "", "volume_up", {}, nullptr, true});
    auto update = [r] {
        const std::string chosen = prefs().get("output_device");
        std::string shown = chosen.empty() ? std::string(t("x_output_auto")) : std::string(t("x_output_gone"));
        for (const audio::Output& o : core().outputs())
            if (o.name == chosen)
                shown = o.description;
        setSummary(r, shown);
    };
    prefs().bind(r, {"output_device"}, update);
    core().listen(r, app::Topic::Outputs, update);
    on(r, "activated", [] {
        const std::string chosen = prefs().get("output_device");
        Options options = {{"", std::string(t("x_output_auto")) + "\n" + t("x_output_auto_text")}};
        bool listed = chosen.empty();
        for (const audio::Output& o : core().outputs()) {
            options.push_back({o.name, outputName(o)});
            listed = listed || o.name == chosen;
        }
        if (!listed)
            options.push_back({chosen, chosen + "\n" + t("x_output_gone")});
        choose(t("x_output"), options, chosen, [](const std::string& name) { prefs().set("output_device", name); });
    });
    return r;
}

GtkWidget* codecRow()
{
    GtkWidget* r = row({t("x_codec"), "", "bluetooth", {}, nullptr, true});
    auto update = [r] {
        const auto list = core().status().codecs;
        gtk_widget_set_visible(r, !list.choices.empty() || !list.preferred.empty());
        std::string prefix = list.failed ? t("x_codec_failed") : t("x_codec_active");
        setSummary(r, prefix + list.label() + "\n" + t("x_codec_note"));
    };
    core().listen(r, app::Topic::Status, update);
    update();
    on(r, "activated", [] {
        const auto list = core().status().codecs;
        Options choices = {{"", t("x_codec_system")}};
        choices.insert(choices.end(), list.choices.begin(), list.choices.end());
        choose(t("x_codec"), choices, list.preferred, [device = list.device](const std::string& value) {
            core().selectCodec(device, value);
        });
    });
    return r;
}

void audioPage()
{
    GtkWidget* buffer = listRow(prefs(), "latency", t("x_buffer"), [] {
        return Options{{"0", std::string(t("x_buffer_short")) + "\n" + t("x_buffer_short_text")},
                       {"1", std::string(t("x_buffer_balanced")) + "\n" + t("x_buffer_balanced_text")},
                       {"2", std::string(t("x_buffer_long")) + "\n" + t("x_buffer_long_text")}};
    });
    GtkWidget* delay = hint("");
    auto shown = [delay] {
        const audio::Status s = core().status();
        gtk_widget_set_visible(delay, s.state == audio::State::Running);
        gtk_label_set_text(GTK_LABEL(delay), tf("x_delay_now", {number(s.delayMs, 0)}).c_str());
    };
    core().listen(delay, app::Topic::Status, shown);
    shown();

    GtkWidget* idle = listRow(prefs(), "idle_seconds", t("x_idle"), [] {
        Options o = {{"0", t("x_idle_never")}};
        for (int seconds : {2, 5, 10, 30})
            o.push_back({std::to_string(seconds), tf("x_idle_seconds", {std::to_string(seconds)})});
        o.push_back({"60", t("x_idle_minute")});
        return o;
    });

    GtkWidget* server = row({t("x_server")});
    auto named = [server] { setSummary(server, core().status().server.empty() ? std::string("—") : core().status().server); };
    core().listen(server, app::Topic::Status, named);
    named();

    openPage(t("x_audio"),
             column({section(t("x_output"), {outputRow(), codecRow(), row({t("action_blocked_apps"), "", "app_blocking", [] { openApps(); }, nullptr, true})}),
                     section(t("x_buffer"), {buffer}), delay,
                     section(t("powersave_suspend"), {idle}), hint(t("x_idle_text")),
                     section("", {switchRow(prefs(), "keep_volume", t("x_keep_volume"), t("x_keep_volume_off"), t("x_keep_volume_on")), server}),
                     note(t("x_audio_note"))}));
}

// ----------------------------------------------------------- appearance
void fill(cairo_t* cr, const char* colour)
{
    GdkRGBA c;
    gdk_rgba_parse(&c, colour);
    gdk_cairo_set_source_rgba(cr, &c);
}

void drawSwatch(GtkDrawingArea* area, cairo_t* cr, int width, int height, gpointer data)
{
    const Theme* theme = static_cast<const Theme*>(data);
    const double r = std::min(width, height) / 2.0 - 1, x = width / 2.0, y = height / 2.0;
    if (!theme) {
        // The colours of the system: the accent, read from the style of the widget.
        GdkRGBA accent;
        gtk_widget_get_color(GTK_WIDGET(area), &accent);
        gdk_cairo_set_source_rgba(cr, &accent);
        cairo_arc(cr, x, y, r, 0, 2 * G_PI);
        cairo_fill(cr);
        return;
    }
    const Palette& p = dark() ? theme->dark : theme->light;
    fill(cr, p.primary);
    cairo_arc(cr, x, y, r, 0, 2 * G_PI);
    cairo_fill(cr);
    fill(cr, p.primaryContainer);
    cairo_move_to(cr, x, y);
    cairo_arc(cr, x, y, r, 0, G_PI / 2);
    cairo_fill(cr);
    fill(cr, p.surface);
    cairo_move_to(cr, x, y);
    cairo_arc(cr, x, y, r, G_PI / 2, G_PI);
    cairo_fill(cr);
    fill(cr, p.outline);
    cairo_set_line_width(cr, 1);
    cairo_arc(cr, x, y, r, 0, 2 * G_PI);
    cairo_stroke(cr);
}

GtkWidget* themeButton(const Theme* theme)
{
    const std::string id = theme ? theme->id : "default";
    GtkWidget* swatch = gtk_drawing_area_new();
    gtk_widget_set_size_request(swatch, 40, 40);
    gtk_widget_set_halign(swatch, GTK_ALIGN_CENTER);
    addStyle(swatch, "jd-swatch");
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(swatch), drawSwatch, const_cast<Theme*>(theme), nullptr);
    onWhile(swatch, adw_style_manager_get_default(), "notify::dark", [swatch] { gtk_widget_queue_draw(swatch); });

    GtkWidget* name = gtk_label_new(t(theme ? theme->title : "theme_default"));
    gtk_label_set_wrap(GTK_LABEL(name), TRUE);
    gtk_label_set_wrap_mode(GTK_LABEL(name), PANGO_WRAP_WORD_CHAR); // four in a row on a narrow screen
    gtk_label_set_justify(GTK_LABEL(name), GTK_JUSTIFY_CENTER);
    gtk_label_set_lines(GTK_LABEL(name), 2);
    gtk_label_set_ellipsize(GTK_LABEL(name), PANGO_ELLIPSIZE_END);
    gtk_label_set_width_chars(GTK_LABEL(name), 6);
    gtk_label_set_max_width_chars(GTK_LABEL(name), 8);
    gtk_widget_set_valign(name, GTK_ALIGN_START);

    GtkWidget* button = gtk_button_new();
    gtk_button_set_child(GTK_BUTTON(button), box(GTK_ORIENTATION_VERTICAL, 6, {swatch, name}));
    addStyle(button, "flat");
    addStyle(button, "jd-theme");
    gtk_widget_set_valign(button, GTK_ALIGN_START);
    on(button, "clicked", [id] { prefs().set("theme", id); });
    prefs().bind(button, {"theme", "theme_mode", "pure_black"}, [button, swatch, id] {
        setStyle(button, "on", prefs().get("theme") == id);
        gtk_widget_queue_draw(swatch);
    });
    return button;
}

GtkWidget* themePicker()
{
    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 4);
    int at = 0;
    gtk_grid_attach(GTK_GRID(grid), themeButton(nullptr), at % 4, at / 4, 1, 1);
    for (const Theme& theme : kThemes) {
        at++;
        gtk_grid_attach(GTK_GRID(grid), themeButton(&theme), at % 4, at / 4, 1, 1);
    }
    GtkWidget* c = box(GTK_ORIENTATION_VERTICAL, 0, {grid});
    addStyle(c, "card");
    addStyle(c, "jd-card");
    addStyle(c, "jd-themes");
    return box(GTK_ORIENTATION_VERTICAL, 6, {text(t("appearance_app_theme"), "jd-section"), c});
}

GtkWidget* languageRow()
{
    GtkWidget* r = row({t("x_language"), "", "translate", {}, nullptr, true});
    prefs().bind(r, {"language"}, [r] {
        std::string shown = t("x_language_system");
        for (const auto& l : i18n::languages())
            if (l.first == prefs().get("language"))
                shown = l.second;
        setSummary(r, shown);
    });
    on(r, "activated", [] {
        Options options = {{"system", t("x_language_system")}};
        for (const auto& l : i18n::languages())
            options.push_back(l);
        choose(t("x_language"), options, prefs().get("language"), [](const std::string& code) { prefs().set("language", code); });
    });
    return r;
}

void appearancePage()
{
    GtkWidget* mode = listRow(prefs(), "theme_mode", t("appearance_theme_mode"), [] {
        return Options{{"system", t("appearance_theme_mode_default")}, {"light", t("appearance_theme_mode_light")}, {"dark", t("appearance_theme_mode_dark")}};
    });
    openPage(t("appearance_section_header"),
             column({section(t("appearance_title"), {mode, switchRow(prefs(), "pure_black", t("appearance_pure_black_mode"))}), themePicker(),
                     section("", {switchRow(prefs(), "show_icons", t("appearance_show_icons")), languageRow()})}));
}

// ------------------------------------------------------------- profiles
void copyProfile()
{
    const std::vector<app::Profile> all = core().profiles();
    if (all.size() < 2) {
        toast(t("device_profile_manage_copy_select_no_target"));
        return;
    }
    Options sources;
    for (const app::Profile& p : all)
        sources.push_back({p.id, p.name});
    choose(t("device_profile_manage_copy_select"), sources, "", [](const std::string& from) {
        Options targets;
        for (const app::Profile& p : core().profiles())
            if (p.id != from)
                targets.push_back({p.id, p.name});
        chooseMany(t("device_profile_manage_paste_select"), targets, t("paste"), [from](const std::vector<std::string>& to) {
            if (to.empty())
                return;
            core().copyProfile(from, to);
            toast(t("x_copied"));
        });
    });
}

void deleteProfiles()
{
    Options options;
    for (const app::Profile& p : core().profiles())
        options.push_back({p.id, p.name});
    if (options.empty()) {
        toast(t("x_no_profiles"));
        return;
    }
    chooseMany(t("x_profiles_delete"), options, t("delete"), [](const std::vector<std::string>& ids) {
        if (ids.empty())
            return;
        core().deleteProfiles(ids);
        toast(t("x_deleted"));
    });
}

void profilesPage()
{
    GtkWidget* known = box(GTK_ORIENTATION_VERTICAL, 0);
    auto list = [known] {
        clear(known);
        if (!prefs().flag("profiles"))
            return;
        std::vector<GtkWidget*> items;
        for (const app::Profile& p : core().profiles())
            items.push_back(row({p.name, p.active ? std::string(t("x_profile_active")) : std::string(), p.active ? "check" : nullptr}));
        if (items.empty())
            gtk_box_append(GTK_BOX(known), empty(t("x_no_profiles")));
        else
            gtk_box_append(GTK_BOX(known), section(t("profiles_section_header"), items));
    };
    prefs().bind(known, {"profiles"}, list);
    core().listen(known, app::Topic::Status, list);
    core().listen(known, app::Topic::Outputs, list);

    GtkWidget* manage = row({t("x_profiles_manage"), t("x_profiles_manage_text"), nullptr, [] { profileMenu(); }, nullptr, true});
    prefs().bind(manage, {"profiles"}, [manage] { setEnabled(manage, prefs().flag("profiles")); });

    openPage(t("profiles_section_header"),
             column({note(t("x_profiles_text")),
                     section("", {switchRow(prefs(), "profiles", t("profiles_enable"), t("profiles_enable_summary_off"), t("profiles_enable_summary_on")), manage}),
                     known}));
}

// --------------------------------------------------------------- backup
const char* restoreProblem(int error)
{
    switch (static_cast<archive::Error>(error)) {
    case archive::Error::NotBackup: return "x_error_not_backup";
    case archive::Error::Io: return "x_error_io";
    default: return "x_error_corrupt";
    }
}

void restore()
{
    openFiles(t("backup_restore"), {".gz", ".tar"}, false, [](const std::vector<std::string>& paths) {
        if (paths.empty())
            return;
        gchar* data = nullptr;
        gsize size = 0;
        if (!g_file_get_contents(paths[0].c_str(), &data, &size, nullptr)) {
            inform(t("backup_restore"), t("x_error_corrupt"));
            return;
        }
        auto bytes = std::make_shared<std::string>(data, size);
        g_free(data);
        const std::string name = paths[0].substr(paths[0].find_last_of('/') + 1);
        ask(t("backup_restore"), tf("x_restore_text", {name}),
            {{"", t("x_cancel")}, {"merge", t("x_restore_merge")}, {"clean", t("x_restore_clean"), 2}}, [bytes](const std::string& answer) {
                if (answer.empty())
                    return;
                int files = 0;
                const int error = core().restoreBackup(*bytes, answer == "clean", &files);
                if (error)
                    inform(t("backup_restore"), t(restoreProblem(error)));
                else
                    toast(tf("x_restore_done", {std::to_string(files)}));
            });
    });
}

void backupPage()
{
    GtkWidget* create = row({t("backup_create"), t("x_backup_text"), "save", [] {
        auto data=core().makeBackup();
        if (data.empty()) { inform(t("backup_create"),t("x_studio_backup_failed")); return; }
        saveFile(archive::backupName(), data, [](bool saved) {
            if (saved)
                toast(t("x_backup_saved"));
        });
    }});
    GtkWidget* load = row({t("backup_restore"), t("backup_restore_summary"), "settings_backup_restore", [] { restore(); }});
    std::vector<GtkWidget*> parts = {section(t("backup_manual_backup"), {create, load}), note(t("x_backup_compatible"))};
    // Only where JamesDSP for Linux has left something.
    if (!desktopconf::folder().empty()) {
        GtkWidget* bring = row({t("x_desktop_bring"), t("x_desktop_text"), "download", [] {
            int presets = 0, files = 0;
            core().bringDesktop(t("x_desktop_title"), &presets, &files);
            toast(presets || files ? tf("x_desktop_done", {std::to_string(presets), std::to_string(files)}) : t("x_desktop_nothing"));
        }});
        parts.push_back(section(t("x_desktop_title"), {bring}));
    }
    parts.push_back(note(t("x_desktop_note")));
    openPage(t("backup_settings"), column(parts));
}

// ----------------------------------------------------------------- misc
void miscPage()
{
    GtkWidget* repair = row({t("troubleshooting_repair_assets"), t("x_repair_text"), "history", [] {
        confirm(t("troubleshooting_repair_assets"), t("x_repair_text"), [] { toast(tf("x_repaired", {std::to_string(core().repairAssets())})); });
    }});
    GtkWidget* folder = row({t("x_open_library"), paths::library(), "folder_special", [] { openFolder(paths::library()); }});
    openPage(t("misc_settings"),
             column({section(t("app_behavior"), {switchRow(prefs(), "autostart", t("x_autostart"), t("x_autostart_off"), t("x_autostart_on")),
                                                  switchRow(prefs(), "background", t("x_background"), t("x_background_off"), t("x_background_on"))}),
                     section(t("assets"), {repair, folder})}));
}

// ------------------------------------------------------ troubleshooting
void troubleshootingPage()
{
    GtkWidget* status = text("", "jd-report");
    gtk_label_set_selectable(GTK_LABEL(status), TRUE);
    auto refresh = [status] { gtk_label_set_text(GTK_LABEL(status), core().report().c_str()); };
    core().listen(status, app::Topic::Status, refresh);
    core().listen(status, app::Topic::Outputs, refresh);
    refresh();
    GtkWidget* held = box(GTK_ORIENTATION_VERTICAL, 0, {status});
    addStyle(held, "card");
    addStyle(held, "jd-card");
    addStyle(held, "jd-padded");

    GtkWidget* restart = row({t("x_restart_audio"), t("x_restart_audio_text"), "refresh", [refresh] {
        core().restartAudio();
        toast(t("x_restarted"));
        later(refresh, 800);
    }});
    GtkWidget* save = row({t("x_report_save"), "", "save", [] {
        saveFile("bessel-dsp-report.txt", core().report(), [](bool saved) {
            if (saved)
                toast(t("x_saved"));
        });
    }});
    GtkWidget* copy = row({t("copy"), "", "content_copy", [status] {
        gdk_clipboard_set_text(gtk_widget_get_clipboard(status), core().report().c_str());
        toast(t("success"));
    }});
    GtkWidget* again = iconButton("refresh", t("x_report"), refresh);
    PageSpec page;
    page.actions = {again};
    openPage(t("troubleshooting"),
             column({section(t("troubleshooting_actions"), {restart}), text(t("x_report"), "jd-section"), held, section("", {copy, save})}), page);
}

// ---------------------------------------------------------------- about
GtkWidget* link(const std::string& title, const std::string& summary, const char* address)
{
    return row({title, summary, nullptr, [address] { openLink(address); }, icon("launch", 18)});
}

void aboutPage()
{
    GtkWidget* logo = gtk_image_new_from_icon_name(APP_ID);
    gtk_image_set_pixel_size(GTK_IMAGE(logo), 88);
    GtkWidget* name = text("BesselDSP", "title-1");
    gtk_label_set_xalign(GTK_LABEL(name), 0.5f);
    GtkWidget* what = text(t("x_app_name"), "jd-hint");
    gtk_label_set_xalign(GTK_LABEL(what), 0.5f);
    gtk_label_set_justify(GTK_LABEL(what), GTK_JUSTIFY_CENTER);
    GtkWidget* head = box(GTK_ORIENTATION_VERTICAL, 6, {logo, name, what});
    gtk_widget_set_margin_top(head, 10);
    gtk_widget_set_margin_bottom(head, 6);

    openPage(t("about_settings"),
             column({head, section(t("credits_build_info"), {row({t("credits_version"), APP_VERSION})}),
                     section(t("credits"),
                             {link("James Fung (james34602)", t("x_credits_dsp"), "https://github.com/james34602/JamesDSPManager"),
                              link("Tim Schneeberger (ThePBone)", t("x_credits_ui"), "https://github.com/timschneeb/RootlessJamesDSP"),
                              link("Audio4Linux", t("x_credits_fork"), "https://github.com/Audio4Linux/JDSP4Linux")}),
                     section(t("x_thanks"),
                             {link(t("x_thanks_translators"), t("x_thanks_translators_text"), "https://github.com/timschneeb/RootlessJamesDSP"),
                              link("Jaakko Pasanen", t("x_thanks_autoeq"), "https://github.com/jaakkopasanen/AutoEq"),
                              link("Cockos", t("x_thanks_eel"), "https://www.cockos.com/EEL2/"),
                              row({"Erik de Castro Lopo, David Reid, Ivano Primi, Daniel A. Atkinson", t("x_thanks_code")}),
                              link("Google, Pictogrammers", t("x_thanks_icons"), "https://pictogrammers.com/library/mdi/"),
                              link("GNOME", t("x_thanks_gtk"), "https://www.gnome.org/")}),
                     section(t("x_licence"), {link(t("x_licence_text"), "GPL-3.0", "https://www.gnu.org/licenses/gpl-3.0.html"),
                                               link(t("x_source"), "github.com/the-cave-dweller/bessel-dsp",
                                                    "https://github.com/the-cave-dweller/bessel-dsp")})}));
}

} // namespace

void profileMenu()
{
    ask(t("x_profiles_manage"), t("x_profiles_manage_text"),
        {{"", t("x_cancel")}, {"copy", t("device_profile_manage_copy")}, {"delete", t("device_profile_manage_delete"), 2}}, [](const std::string& answer) {
            if (answer == "copy")
                copyProfile();
            else if (answer == "delete")
                deleteProfiles();
        });
}

void openSettings(const char* page)
{
    const std::string wanted = page ? page : "";
    if (wanted == "audio") return audioPage();
    if (wanted == "appearance") return appearancePage();
    if (wanted == "profiles") return profilesPage();
    if (wanted == "backup") return backupPage();
    if (wanted == "misc") return miscPage();
    if (wanted == "troubleshooting") return troubleshootingPage();
    if (wanted == "about") return aboutPage();

    auto entry = [](const char* title, const char* summary, const char* symbol, const char* target) {
        return row({t(title), t(summary), symbol, [target] { openSettings(target); }, nullptr, true});
    };
    openPage(t("title_activity_settings"),
             column({section("", {entry("x_audio", "x_audio_text", "volume_up", "audio"),
                                  entry("appearance_section_header", "x_appearance_text", "color_lens", "appearance"),
                                  entry("profiles_section_header", "profiles_summary", "headphones", "profiles"),
                                  entry("backup_settings", "x_backup_summary", "settings_backup_restore", "backup"),
                                  entry("misc_settings", "x_misc_text", "tune_vertical_variant", "misc"),
                                  entry("troubleshooting", "x_troubleshooting_text", "troubleshoot", "troubleshooting"),
                                  entry("about_settings", "x_about_text", "info", "about")})}));
}

} // namespace ui
