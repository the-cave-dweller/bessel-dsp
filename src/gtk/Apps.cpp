// Which applications go through the effects: every one except those turned
// off here, or only those turned on.
#include "Ui.h"
#include <algorithm>
#include <memory>

namespace ui {

namespace {

std::string lower(const std::string& s)
{
    gchar* l = g_utf8_strdown(s.c_str(), -1);
    std::string out = l;
    g_free(l);
    return out;
}

struct Item {
    std::string id;
    GtkWidget* row;
    GtkWidget* toggle;
};

struct Screen {
    GtkWidget* about = nullptr;   // the label of the note
    GtkWidget* mode = nullptr;
    GtkWidget* modeSwitch = nullptr;
    GtkWidget* search = nullptr;
    GtkWidget* playing = nullptr; // list
    GtkWidget* nothing = nullptr;
    GtkWidget* listed = nullptr;  // title and list of the ones without sound
    GtkWidget* listedRows = nullptr;
    GtkWidget* empty = nullptr;   // the row that empties the list
    std::vector<Item> items;
    std::vector<std::string> silent;
    bool syncing = false;
};
using ScreenPtr = std::shared_ptr<Screen>;

bool has(const std::vector<std::string>& list, const std::string& id) { return std::find(list.begin(), list.end(), id) != list.end(); }

void setListed(const std::string& id, bool listed)
{
    std::vector<std::string> list = core().excluded();
    list.erase(std::remove(list.begin(), list.end(), id), list.end());
    if (listed)
        list.push_back(id);
    core().setExcluded(list);
}

std::string details(const audio::App& app)
{
    std::string out = t(app.playing ? "x_app_playing" : "x_app_paused");
    if (app.rate)
        out += " · " + number(app.rate / 1000.0, 1) + " kHz";
    if (!app.format.empty())
        out += " · " + app.format;
    if (app.channels)
        out += " · " + std::to_string(app.channels) + " ch";
    if (app.streams > 1)
        out += " · " + tf("x_app_streams", {std::to_string(app.streams)});
    return out;
}

GtkWidget* appIcon(const std::string& name)
{
    GtkIconTheme* theme = gtk_icon_theme_get_for_display(gdk_display_get_default());
    GtkWidget* image = gtk_image_new_from_icon_name(!name.empty() && gtk_icon_theme_has_icon(theme, name.c_str()) ? name.c_str() : "application-x-executable");
    addStyle(image, "jd-app");
    return image;
}

Item appRow(const ScreenPtr& screen, const audio::App& app)
{
    GtkWidget* toggle = gtk_switch_new();
    gtk_widget_set_valign(toggle, GTK_ALIGN_CENTER);
    GtkWidget* r = row({app.name.empty() ? app.id : app.name, "", nullptr, {}, toggle});
    adw_action_row_add_prefix(ADW_ACTION_ROW(r), appIcon(app.icon));
    adw_action_row_set_activatable_widget(ADW_ACTION_ROW(r), toggle);
    const std::string id = app.id;
    on(toggle, "notify::active", [screen, toggle, id] {
        if (screen->syncing)
            return;
        const bool processed = gtk_switch_get_active(GTK_SWITCH(toggle));
        setListed(id, prefs().flag("only_listed") ? processed : !processed);
    });
    return {id, r, toggle};
}

void sync(const ScreenPtr& screen)
{
    const std::vector<std::string> list = core().excluded();
    const bool only = prefs().flag("only_listed");
    const std::string wanted = lower(gtk_editable_get_text(GTK_EDITABLE(screen->search)));
    const std::vector<audio::App> all = core().apps();
    screen->syncing = true;

    gtk_label_set_text(GTK_LABEL(screen->about), t(only ? "x_apps_note_allow" : "x_apps_note_block"));
    gtk_switch_set_active(GTK_SWITCH(screen->modeSwitch), only);
    setSummary(screen->mode, t(only ? "x_apps_mode_on" : "x_apps_mode_off"));

    std::vector<audio::App> shown;
    for (const audio::App& app : all)
        if (wanted.empty() || lower(app.name + " " + app.id).find(wanted) != std::string::npos)
            shown.push_back(app);
    bool same = shown.size() == screen->items.size();
    for (size_t i = 0; same && i < shown.size(); i++)
        same = shown[i].id == screen->items[i].id;
    if (!same) {
        // Rows are kept while the applications are the same ones, so that a
        // switch is not replaced in the middle of its own animation.
        clear(screen->playing);
        screen->items.clear();
        for (const audio::App& app : shown) {
            screen->items.push_back(appRow(screen, app));
            gtk_list_box_append(GTK_LIST_BOX(screen->playing), screen->items.back().row);
        }
    }
    for (size_t i = 0; i < shown.size(); i++) {
        setTitle(screen->items[i].row, shown[i].name.empty() ? shown[i].id : shown[i].name);
        setSummary(screen->items[i].row, details(shown[i]));
        gtk_switch_set_active(GTK_SWITCH(screen->items[i].toggle), only ? has(list, shown[i].id) : !has(list, shown[i].id));
    }
    gtk_widget_set_visible(screen->playing, !shown.empty());
    gtk_widget_set_visible(screen->nothing, shown.empty());
    gtk_label_set_text(GTK_LABEL(screen->nothing), t(all.empty() ? "x_apps_empty" : "autoeq_no_results"));

    std::vector<std::string> silent;
    for (const std::string& id : list) {
        bool sounding = false;
        for (const audio::App& app : all)
            sounding = sounding || app.id == id;
        if (!sounding && (wanted.empty() || lower(id).find(wanted) != std::string::npos))
            silent.push_back(id);
    }
    if (silent != screen->silent) {
        screen->silent = silent;
        clear(screen->listedRows);
        for (const std::string& id : silent) {
            GtkWidget* remove = iconButton("close", std::string(t("x_app_remove")) + ": " + id, [id] { setListed(id, false); });
            GtkWidget* r = row({id, "", nullptr, {}, remove});
            adw_action_row_add_prefix(ADW_ACTION_ROW(r), appIcon(id));
            gtk_list_box_append(GTK_LIST_BOX(screen->listedRows), r);
        }
    }
    gtk_widget_set_visible(screen->listed, !silent.empty());
    gtk_widget_set_visible(screen->search, all.size() + list.size() >= 8 || !wanted.empty());
    setSummary(screen->empty, tf("x_apps_count", {std::to_string(list.size())}));
    setEnabled(screen->empty, !list.empty());
    screen->syncing = false;
}

} // namespace

void openApps()
{
    auto screen = std::make_shared<Screen>();

    GtkWidget* about = note("");
    screen->about = gtk_widget_get_last_child(about);

    screen->modeSwitch = gtk_switch_new();
    gtk_widget_set_valign(screen->modeSwitch, GTK_ALIGN_CENTER);
    gtk_widget_set_can_target(screen->modeSwitch, FALSE); // the row asks before it changes
    gtk_widget_set_can_focus(screen->modeSwitch, FALSE);
    screen->mode = row({t("x_apps_mode"), "", nullptr, [] {
        const bool only = prefs().flag("only_listed");
        auto change = [only] {
            core().setExcluded({});
            prefs().set("only_listed", !only);
        };
        // The list means the opposite in the other mode: it starts empty.
        if (core().excluded().empty())
            change();
        else
            confirm(t("x_apps_mode_title"), t("x_apps_mode_text"), change, t("continue_action"));
    }, screen->modeSwitch});

    screen->search = gtk_search_entry_new();
    gtk_search_entry_set_placeholder_text(GTK_SEARCH_ENTRY(screen->search), t("app_list_search"));
    on(screen->search, "search-changed", [screen] { sync(screen); });

    screen->playing = rows({});
    gtk_widget_remove_css_class(screen->playing, "jd-rows");
    addStyle(screen->playing, "boxed-list");
    screen->nothing = empty("");

    screen->listedRows = rows({});
    gtk_widget_remove_css_class(screen->listedRows, "jd-rows");
    addStyle(screen->listedRows, "boxed-list");
    screen->listed = box(GTK_ORIENTATION_VERTICAL, 6, {text(t("x_apps_listed"), "jd-section"), screen->listedRows});

    screen->empty = row({t("x_apps_clear"), "", "delete", [] {
        confirm(t("x_apps_clear"), t("x_apps_mode_text"), [] { core().setExcluded({}); }, t("x_apps_clear"), true);
    }});

    GtkWidget* content = column({about,
                                 section("", {screen->mode, switchRow(prefs(), "process_events", t("x_events"), t("x_events_off"), t("x_events_on"))}),
                                 screen->search,
                                 box(GTK_ORIENTATION_VERTICAL, 6, {text(t("x_apps_playing"), "jd-section"), screen->playing, screen->nothing}),
                                 screen->listed, section("", {screen->empty})});
    if (!openPage(t("action_blocked_apps"), content))
        return;
    prefs().bind(content, {"excluded_apps", "only_listed"}, [screen] { sync(screen); });
    core().listen(content, app::Topic::Apps, [screen] { sync(screen); });
}

} // namespace ui
