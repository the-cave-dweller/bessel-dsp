// AutoEQ: the measured response of a pair of headphones, a target curve,
// and the correction between them played by the DDC effect. Also the search
// in the AutoEq catalogue that the graphic equalizer shares.
#include "Archive.h"
#include "Correction.h"
#include "Eq.h"
#include "Files.h"
#include "Paths.h"
#include "Ui.h"
#include <algorithm>
#include <cmath>
#include <memory>
#ifdef HAVE_AUTOEQ
#include <libsoup/soup.h>
#endif

namespace ui {

namespace {

const char* const kRepository = "https://raw.githubusercontent.com/jaakkopasanen/AutoEq/master/";
const char* const kWorkFile = "AutoEQ.vdc"; // what "apply" plays, in the DDC folder
const size_t kMostResults = 100;

std::string lower(const std::string& s)
{
    gchar* l = g_utf8_strdown(s.c_str(), -1);
    std::string out = l;
    g_free(l);
    return out;
}

std::string escaped(const std::string& s)
{
    gchar* e = g_uri_escape_string(s.c_str(), "!*'()", FALSE);
    std::string out = e;
    g_free(e);
    return out;
}

// ------------------------------------------------------------ catalogue
struct Entry {
    Headphone headphone;
    std::string key; // the name in lower case
};

// Empty until it is downloaded; kept while the program runs.
std::vector<Entry>& catalogue()
{
    static std::vector<Entry> all;
    return all;
}

// Lines like "- [Name](./source/type/Name) by source".
std::vector<Entry> readCatalogue(const std::string& index)
{
    std::vector<Entry> all;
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
        const std::string name = line.substr(3, middle - 3);
        all.push_back({{name, line.substr(middle + 4, by - middle - 4), line.substr(by + 5)}, lower(name)});
    }
    return all;
}

struct Search {
    AdwNavigationPage* page = nullptr;
    GtkWidget* input = nullptr;
    GtkWidget* results = nullptr;
    bool loading = false;
    std::function<void(const Headphone&, std::function<void(bool, const std::string&)>)> picked;

    void message(const std::string& s)
    {
        clear(results);
        gtk_box_append(GTK_BOX(results), empty(s));
    }
};

void showResults(const std::shared_ptr<Search>& s);

void pick(const std::shared_ptr<Search>& s, const Entry& entry, GtkWidget* line)
{
    // One at a time; the row says what is happening.
    gtk_widget_set_sensitive(s->results, FALSE);
    setSummary(line, t("preparing"));
    std::weak_ptr<Search> open = s;
    const std::string by = entry.headphone.by;
    // Another search may take the row away meanwhile.
    std::shared_ptr<GtkWidget> held(GTK_WIDGET(g_object_ref(line)), g_object_unref);
    s->picked(entry.headphone, [open, held, by](bool good, const std::string& error) {
        auto s = open.lock();
        if (!s || !s->page)
            return;
        if (!good) {
            gtk_widget_set_sensitive(s->results, TRUE);
            setSummary(held.get(), by);
            inform(t("autoeq_search"), std::string(t("x_no_network")) + (error.empty() ? "" : "\n" + error));
            return;
        }
        AdwNavigationPage* page = s->page;
        s->page = nullptr;
        closePage(page);
    });
}

void loadCatalogue(const std::shared_ptr<Search>& s)
{
    s->message(t("preparing"));
    if (s->loading)
        return;
    s->loading = true;
    std::weak_ptr<Search> open = s;
    download(std::string(kRepository) + "results/INDEX.md", [open](const std::string& body, const std::string& error) {
        if (catalogue().empty())
            catalogue() = readCatalogue(body);
        auto s = open.lock();
        if (!s || !s->page)
            return;
        s->loading = false;
        if (catalogue().empty())
            s->message(std::string(t("x_no_network")) + (error.empty() ? "" : "\n" + error));
        else
            showResults(s);
    });
}

void showResults(const std::shared_ptr<Search>& s)
{
    std::vector<std::string> words;
    glong letters = 0;
    gchar** parts = g_strsplit_set(lower(gtk_editable_get_text(GTK_EDITABLE(s->input))).c_str(), " \t", -1);
    for (gchar** p = parts; *p; p++)
        if (**p) {
            words.push_back(*p);
            letters += g_utf8_strlen(*p, -1);
        }
    g_strfreev(parts);
    if (letters < 2) {
        s->message(t("x_autoeq_source"));
        return;
    }
    if (catalogue().empty()) {
        loadCatalogue(s);
        return;
    }

    std::vector<GtkWidget*> lines;
    size_t found = 0;
    std::weak_ptr<Search> open = s; // the rows belong to the page that owns the search
    for (const Entry& entry : catalogue()) {
        if (!std::all_of(words.begin(), words.end(), [&entry](const std::string& w) { return entry.key.find(w) != std::string::npos; }))
            continue;
        if (++found > kMostResults)
            continue;
        GtkWidget* line = row({entry.headphone.name, entry.headphone.by});
        gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(line), TRUE);
        on(line, "activated", [open, entry, line] {
            if (auto s = open.lock())
                pick(s, entry, line);
        });
        lines.push_back(line);
    }
    if (lines.empty()) {
        s->message(t("autoeq_no_results"));
        return;
    }
    clear(s->results);
    if (found > lines.size())
        gtk_box_append(GTK_BOX(s->results), empty(tf("autoeq_partial_results_warning", {std::to_string(lines.size())})));
    gtk_box_append(GTK_BOX(s->results), rows(lines));
}

#ifdef HAVE_AUTOEQ
struct Download {
    SoupMessage* message;
    Got done;
};

void downloaded(GObject* session, GAsyncResult* result, gpointer data)
{
    std::unique_ptr<Download> d(static_cast<Download*>(data));
    GError* error = nullptr;
    GBytes* bytes = soup_session_send_and_read_finish(SOUP_SESSION(session), result, &error);
    const guint status = soup_message_get_status(d->message);
    g_object_unref(d->message);
    std::string body, reason;
    if (!bytes) {
        reason = error ? error->message : "";
    } else if (status != SOUP_STATUS_OK) {
        reason = "HTTP " + std::to_string(status);
    } else {
        gsize size = 0;
        const auto* start = static_cast<const char*>(g_bytes_get_data(bytes, &size));
        if (size)
            body.assign(start, size);
    }
    if (reason.empty() && body.empty())
        reason = t("x_failed");
    if (bytes)
        g_bytes_unref(bytes);
    g_clear_error(&error);
    d->done(body, reason);
}
#endif

} // namespace

bool online()
{
#ifdef HAVE_AUTOEQ
    return true;
#else
    return false;
#endif
}

void download(const std::string& address, Got done)
{
#ifdef HAVE_AUTOEQ
    static SoupSession* session = [] {
        SoupSession* s = soup_session_new();
        soup_session_set_timeout(s, 20);
        return s;
    }();
    SoupMessage* message = soup_message_new(SOUP_METHOD_GET, address.c_str());
    if (!message) {
        done({}, t("x_failed"));
        return;
    }
    soup_session_send_and_read_async(session, message, G_PRIORITY_DEFAULT, nullptr, downloaded, new Download{message, std::move(done)});
#else
    (void)address;
    done({}, t("x_failed"));
#endif
}

std::string headphoneFile(const Headphone& h, const std::string& suffix)
{
    // The paths of the index are escaped already; the name of the file is not in it.
    gchar* folder = g_uri_unescape_string(h.path.substr(h.path.find_last_of('/') + 1).c_str(), nullptr);
    const std::string address = std::string(kRepository) + "results/" + h.path + "/" + escaped(std::string(folder ? folder : h.name.c_str()) + suffix);
    g_free(folder);
    return address;
}

void searchHeadphones(std::function<void(const Headphone&, std::function<void(bool, const std::string&)>)> picked)
{
    auto s = std::make_shared<Search>();
    s->picked = std::move(picked);
    s->input = gtk_search_entry_new();
    gtk_widget_set_size_request(s->input, -1, 44);
    gtk_search_entry_set_placeholder_text(GTK_SEARCH_ENTRY(s->input), t("autoeq_enter_model"));
    gtk_search_entry_set_search_delay(GTK_SEARCH_ENTRY(s->input), 250);
    gtk_accessible_update_property(GTK_ACCESSIBLE(s->input), GTK_ACCESSIBLE_PROPERTY_LABEL, t("autoeq_enter_model"), -1);
    s->results = box(GTK_ORIENTATION_VERTICAL, 0);
    addStyle(s->results, "card");
    addStyle(s->results, "jd-card");
    gtk_widget_set_overflow(s->results, GTK_OVERFLOW_HIDDEN);
    s->message(t("x_autoeq_source"));

    // The search stays in sight while the results scroll under it.
    auto clamped = [](GtkWidget* child) {
        GtkWidget* clamp = adw_clamp_new();
        adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 640);
        adw_clamp_set_child(ADW_CLAMP(clamp), child);
        return clamp;
    };
    GtkWidget* scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), clamped(column({s->results})));
    gtk_widget_set_vexpand(scroll, TRUE);
    GtkWidget* top = box(GTK_ORIENTATION_VERTICAL, 0, {s->input});
    gtk_widget_set_margin_start(top, 12);
    gtk_widget_set_margin_end(top, 12);
    gtk_widget_set_margin_top(top, 6);
    gtk_widget_set_margin_bottom(top, 6);
    GtkWidget* content = box(GTK_ORIENTATION_VERTICAL, 0, {clamped(top), scroll});

    // The content owns the search; everything else only watches it.
    g_object_set_data_full(G_OBJECT(content), "jd-search", new std::shared_ptr<Search>(s),
                           [](gpointer data) { delete static_cast<std::shared_ptr<Search>*>(data); });
    std::weak_ptr<Search> open = s;
    on(content, "destroy", [open] {
        if (auto s = open.lock())
            s->page = nullptr;
    });
    on(s->input, "search-changed", [open] {
        if (auto s = open.lock())
            showResults(s);
    });

    PageSpec page;
    page.fill = true;
    s->page = openPage(t("autoeq_search"), content, page);
    // Here the keyboard is what the person came for.
    gtk_widget_grab_focus(s->input);
}

// ============================================================ correction
namespace {

// Targets of AutoEq offered by name: the file of each in its "targets" folder.
const char* const kTargets[] = {
    "Harman over-ear 2018", "Harman over-ear 2018 without bass", "Harman in-ear 2019", "Harman in-ear 2019 without bass",
    "AutoEq in-ear", "oratory1990 optimum hifi over-ear", "Diffuse field GRAS KEMAR", "Diffuse field 5128",
    "JM-1 with Harman filters", "LMG 5128 0.6", "Harman loudspeaker in-room flat 2013",
};

std::string folder() { return paths::config() + "/autoeq"; }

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

std::string targetCache(const std::string& name) { return folder() + "/target-" + archive::safeName(name) + ".csv"; }

struct Screen {
    autoeq::Curve measured, target;
    autoeq::Result result;
    std::string vdc, written; // written: what the file being played holds
    GtkWidget* headphones = nullptr;
    GtkWidget* targetRow = nullptr;
    GtkWidget* graph = nullptr;
    GtkWidget* fit = nullptr;
    GtkWidget* apply = nullptr;
    GtkWidget* save = nullptr;
    GtkWidget* share = nullptr;
    guint writing = 0; // pending write of the file being played
    bool fitting = false, again = false; // a fit is running; what it was given has changed since
    bool alive = true;
};
using ScreenPtr = std::shared_ptr<Screen>;

bool applied() { return dsp().flag("ddc_enable") && dsp().get("ddc_file") == std::string("DDC/") + kWorkFile; }

std::string profileName()
{
    const std::string name = prefs().get("autoeq_name");
    return name.empty() ? std::string("AutoEQ") : name;
}

void play(const ScreenPtr& s)
{
    std::string error;
    if (!files::write("DDC", kWorkFile, s->vdc, true, &error)) {
        toast(error);
        return;
    }
    s->written = s->vdc;
    core().filesChanged("DDC");
}

// ---------------------------------------------------------------- graph
void line(cairo_t* cr, const std::vector<double>& freq, const std::vector<double>& db, double width, double height, double top, double span)
{
    const double low = std::log(20.0), high = std::log(20000.0);
    for (size_t i = 0; i < freq.size() && i < db.size(); i++) {
        const double x = (std::log(freq[i]) - low) / (high - low) * width;
        const double y = (top - db[i]) / span * height;
        if (i)
            cairo_line_to(cr, x, y);
        else
            cairo_move_to(cr, x, y);
    }
}

void drawGraph(GtkDrawingArea* area, cairo_t* cr, int width, int height, gpointer data)
{
    auto* s = static_cast<Screen*>(data);
    GdkRGBA accent, ink;
    gtk_widget_get_color(GTK_WIDGET(area), &accent); // see .jd-surface in style.css
    gtk_widget_get_color(gtk_widget_get_parent(GTK_WIDGET(area)), &ink);
    const autoeq::Result& r = s->result;

    // The range that holds every curve, in steps of 5 dB.
    double top = 10, bottom = -10;
    std::vector<double> corrected(r.freq.size());
    for (size_t i = 0; i < r.freq.size(); i++) {
        corrected[i] = r.measured[i] + r.fitted[i];
        for (double v : {r.measured[i], r.target[i], corrected[i]}) {
            top = std::max(top, v);
            bottom = std::min(bottom, v);
        }
    }
    top = std::ceil(top / 5) * 5;
    bottom = std::floor(bottom / 5) * 5;
    const double span = top - bottom;

    cairo_set_line_width(cr, 1);
    cairo_set_source_rgba(cr, ink.red, ink.green, ink.blue, 0.12);
    for (double db = bottom; db <= top; db += 5) {
        const double y = std::round((top - db) / span * height) + 0.5;
        cairo_move_to(cr, 0, y);
        cairo_line_to(cr, width, y);
    }
    for (double f : {100.0, 1000.0, 10000.0}) {
        const double x = std::round((std::log(f) - std::log(20.0)) / (std::log(20000.0) - std::log(20.0)) * width) + 0.5;
        cairo_move_to(cr, x, 0);
        cairo_line_to(cr, x, height);
    }
    cairo_stroke(cr);
    cairo_set_source_rgba(cr, ink.red, ink.green, ink.blue, 0.55);
    cairo_set_font_size(cr, 10);
    for (const auto& mark : {std::pair<double, const char*>{100, "100"}, {1000, "1k"}, {10000, "10k"}}) {
        const double x = (std::log(mark.first) - std::log(20.0)) / (std::log(20000.0) - std::log(20.0)) * width;
        cairo_move_to(cr, x + 3, height - 4);
        cairo_show_text(cr, mark.second);
    }
    cairo_move_to(cr, 3, 11);
    cairo_show_text(cr, (number(top, 0) + " dB").c_str());
    if (!r.good)
        return;

    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_set_source_rgba(cr, ink.red, ink.green, ink.blue, 0.45);
    cairo_set_line_width(cr, 1.5);
    line(cr, r.freq, r.measured, width, height, top, span);
    cairo_stroke(cr);
    const double dashes[] = {5, 4};
    cairo_set_dash(cr, dashes, 2, 0);
    cairo_set_source_rgba(cr, ink.red, ink.green, ink.blue, 0.8);
    line(cr, r.freq, r.target, width, height, top, span);
    cairo_stroke(cr);
    cairo_set_dash(cr, nullptr, 0, 0);
    cairo_set_source_rgba(cr, accent.red, accent.green, accent.blue, 1);
    cairo_set_line_width(cr, 2.5);
    line(cr, r.freq, corrected, width, height, top, span);
    cairo_stroke(cr);
}

GtkWidget* legend(const char* key, const char* style)
{
    GtkWidget* mark = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_size_request(mark, 18, 3);
    gtk_widget_set_valign(mark, GTK_ALIGN_CENTER);
    addStyle(mark, "jd-legend");
    addStyle(mark, style);
    return box(GTK_ORIENTATION_HORIZONTAL, 6, {mark, text(t(key), "jd-hint")});
}

// --------------------------------------------------------------- update
std::string targetName()
{
    const std::string chosen = prefs().get("autoeq_target");
    if (chosen.empty())
        return t("x_autoeq_target_own");
    if (chosen == "file")
        return prefs().get("autoeq_target_name");
    return chosen;
}

void show(const ScreenPtr& s)
{
    const bool ready = s->result.good && !s->vdc.empty();
    setSummary(s->headphones, prefs().get("autoeq_name").empty()
                                  ? std::string(t("x_autoeq_choose"))
                                  : prefs().get("autoeq_name") + (prefs().get("autoeq_by").empty() ? "" : " · " + prefs().get("autoeq_by")));
    setSummary(s->targetRow, targetName());
    gtk_widget_queue_draw(s->graph);
    std::string state;
    if (s->measured.empty())
        state = t("x_autoeq_empty");
    else if (s->target.empty())
        state = t("x_autoeq_no_target");
    else if (s->fitting && !ready)
        state = t("preparing");
    else if (!ready)
        state = t("x_autoeq_no_data");
    else
        state = tf("x_autoeq_fit", {number(s->result.error, 1), std::to_string(s->result.filters.size()), number(s->result.preamp, 1)});
    gtk_label_set_text(GTK_LABEL(s->fit), state.c_str());

    const bool on = applied();
    gtk_button_set_label(GTK_BUTTON(s->apply), t(on ? "x_autoeq_stop" : "x_autoeq_apply"));
    setStyle(s->apply, "suggested-action", !on);
    setEnabled(s->apply, on || ready);
    setEnabled(s->save, ready);
    setEnabled(s->share, ready);

    // What is playing follows the sliders, without a write for every step of them.
    if (on && ready && !s->fitting && !s->writing && s->vdc != s->written) {
        s->writing = g_timeout_add_full(G_PRIORITY_DEFAULT, 200, [](gpointer data) -> gboolean {
            auto* open = static_cast<std::weak_ptr<Screen>*>(data);
            if (auto s = open->lock()) {
                s->writing = 0;
                if (s->alive && applied() && !s->vdc.empty() && s->vdc != s->written)
                    play(s);
            }
            return G_SOURCE_REMOVE;
        }, new std::weak_ptr<Screen>(s), [](gpointer data) { delete static_cast<std::weak_ptr<Screen>*>(data); });
    }
}

// The fit takes a moment on a phone: it runs on another thread, one at a
// time, and the last request is the one that stays.
struct Fit {
    std::weak_ptr<Screen> screen;
    autoeq::Curve measured, target;
    autoeq::Options options;
    autoeq::Result result;
    std::string vdc;
};

void compute(const ScreenPtr& s)
{
    if (s->fitting) {
        s->again = true;
        return;
    }
    auto* fit = new Fit;
    fit->screen = s;
    fit->measured = s->measured;
    fit->target = s->target;
    fit->options.maxGain = std::clamp(prefs().num("autoeq_gain"), 0.0, 12.0);
    fit->options.filters = std::clamp(static_cast<int>(prefs().num("autoeq_filters")), 3, 20);
    s->fitting = true;
    s->again = false;
    GTask* task = g_task_new(nullptr, nullptr, [](GObject*, GAsyncResult* result, gpointer) {
        auto* fit = static_cast<Fit*>(g_task_get_task_data(G_TASK(result)));
        auto s = fit->screen.lock();
        if (!s || !s->alive)
            return;
        s->fitting = false;
        s->result = std::move(fit->result);
        s->vdc = std::move(fit->vdc);
        if (s->again)
            compute(s);
        show(s);
    }, nullptr);
    g_task_set_task_data(task, fit, [](gpointer data) { delete static_cast<Fit*>(data); });
    g_task_run_in_thread(task, [](GTask* task, gpointer, gpointer data, GCancellable*) {
        auto* fit = static_cast<Fit*>(data);
        fit->result = autoeq::correct(fit->measured, fit->target, fit->options);
        if (fit->result.good)
            fit->vdc = autoeq::toVdc(fit->result.filters, fit->result.preamp);
        g_task_return_boolean(task, TRUE);
    });
    g_object_unref(task);
    show(s);
}

// The target of the choice: the one the measurement came with, a file of
// the user, or one of AutoEq, downloaded once and kept.
void loadTarget(const ScreenPtr& s)
{
    const std::string chosen = prefs().get("autoeq_target");
    s->target = {};
    std::string text;
    if (chosen.empty()) {
        if (readFile(folder() + "/measured.csv", text))
            autoeq::parseCurve(text, s->target, "target");
    } else if (chosen == "file") {
        if (readFile(folder() + "/target.txt", text))
            autoeq::parseCurve(text, s->target, "raw");
    } else if (readFile(targetCache(chosen), text)) {
        autoeq::parseCurve(text, s->target, "raw");
    } else if (online()) {
        std::weak_ptr<Screen> open = s;
        download(std::string(kRepository) + "targets/" + escaped(chosen + ".csv"), [open, chosen](const std::string& body, const std::string& error) {
            auto s = open.lock();
            if (!s || !s->alive || prefs().get("autoeq_target") != chosen)
                return;
            autoeq::Curve curve;
            if (!autoeq::parseCurve(body, curve, "raw")) {
                inform(t("x_autoeq_target"), std::string(t("x_no_network")) + (error.empty() ? "" : "\n" + error));
                return;
            }
            writeFile(targetCache(chosen), body);
            s->target = curve;
            compute(s);
        });
    }
    compute(s);
}

void loadMeasured(const ScreenPtr& s)
{
    std::string text;
    s->measured = {};
    if (readFile(folder() + "/measured.csv", text))
        autoeq::parseCurve(text, s->measured, "raw");
    loadTarget(s);
}

// relative: what is kept is the measurement as it departs from the target
// AutoEq used, so no other target can be put against it.
void setHeadphones(const std::string& name, const std::string& by, const std::string& data, bool relative = false)
{
    writeFile(folder() + "/measured.csv", data);
    prefs().set("autoeq_by", by);
    prefs().set("autoeq_relative", relative);
    prefs().set("autoeq_name", name);
    // A file of the user has no target of its own to offer.
    autoeq::Curve own;
    if (relative)
        prefs().set("autoeq_target", "");
    else if (prefs().get("autoeq_target").empty() && !autoeq::parseCurve(data, own, "target"))
        prefs().set("autoeq_target", kTargets[0]);
}

// Part of the catalogue has no measurement, only the equalization AutoEq
// worked out: its opposite is how far the headphones are from their target.
std::string fromEqualization(const std::string& graphic)
{
    std::string csv = "frequency,raw,target\n";
    for (const eq::Node& node : eq::parseGraphic(graphic))
        csv += number(node.freq, 2) + "," + number(-node.gain, 3) + ",0\n";
    return csv;
}

void measurementFromFile(const ScreenPtr& s)
{
    std::weak_ptr<Screen> open = s;
    openFiles(t("x_autoeq_headphones"), {".csv", ".txt"}, false, [open](const std::vector<std::string>& paths) {
        auto s = open.lock();
        std::string text;
        autoeq::Curve curve;
        if (!s || paths.empty())
            return;
        if (!readFile(paths[0], text) || !autoeq::parseCurve(text, curve, "raw")) {
            inform(t("x_autoeq_headphones"), t("x_autoeq_bad_file"));
            return;
        }
        setHeadphones(files::stem(paths[0].substr(paths[0].find_last_of('/') + 1)), "", text);
        loadMeasured(s);
    });
}

void chooseHeadphones(const ScreenPtr& s)
{
    std::weak_ptr<Screen> open = s;
    auto search = [open] {
        searchHeadphones([open](const Headphone& h, std::function<void(bool, const std::string&)> finished) {
            auto use = [open, h, finished](const std::string& data, bool relative) {
                setHeadphones(h.name, h.by, data, relative);
                finished(true, {});
                if (auto s = open.lock())
                    if (s->alive)
                        loadMeasured(s);
            };
            download(headphoneFile(h, ".csv"), [h, finished, use](const std::string& body, const std::string&) {
                autoeq::Curve curve;
                if (autoeq::parseCurve(body, curve, "raw")) {
                    use(body, false);
                    return;
                }
                download(headphoneFile(h, " GraphicEQ.txt"), [finished, use](const std::string& body, const std::string& error) {
                    const std::string data = fromEqualization(body);
                    autoeq::Curve curve;
                    if (autoeq::parseCurve(data, curve, "raw"))
                        use(data, true);
                    else
                        finished(false, error);
                });
            });
        });
    };
    if (!online()) {
        measurementFromFile(s);
        return;
    }
    ask(t("x_autoeq_headphones"), t("x_autoeq_headphones_text"), {{"", t("x_cancel")}, {"file", t("x_autoeq_from_file")}, {"search", t("autoeq_search"), 1}},
        [open, search](const std::string& answer) {
            auto s = open.lock();
            if (!s)
                return;
            if (answer == "search")
                search();
            else if (answer == "file")
                measurementFromFile(s);
        });
}

void chooseTarget(const ScreenPtr& s)
{
    if (prefs().flag("autoeq_relative")) {
        inform(t("x_autoeq_target"), t("x_autoeq_only_own"));
        return;
    }
    Options options;
    autoeq::Curve own;
    std::string text;
    if (readFile(folder() + "/measured.csv", text) && autoeq::parseCurve(text, own, "target"))
        options.push_back({"", std::string(t("x_autoeq_target_own")) + "\n" + t("x_autoeq_target_own_text")});
    for (const char* name : kTargets)
        if (online() || g_file_test(targetCache(name).c_str(), G_FILE_TEST_EXISTS))
            options.push_back({name, name});
    options.push_back({"file", std::string(t("x_autoeq_from_file")) +
                                   (prefs().get("autoeq_target") == "file" ? "\n" + prefs().get("autoeq_target_name") : std::string())});
    std::weak_ptr<Screen> open = s;
    choose(t("x_autoeq_target"), options, prefs().get("autoeq_target"), [open](const std::string& chosen) {
        auto s = open.lock();
        if (!s)
            return;
        if (chosen != "file") {
            prefs().set("autoeq_target", chosen);
            loadTarget(s);
            return;
        }
        openFiles(t("x_autoeq_target"), {".csv", ".txt"}, false, [open](const std::vector<std::string>& paths) {
            auto s = open.lock();
            std::string text;
            autoeq::Curve curve;
            if (!s || paths.empty())
                return;
            if (!readFile(paths[0], text) || !autoeq::parseCurve(text, curve, "raw")) {
                inform(t("x_autoeq_target"), t("x_autoeq_bad_file"));
                return;
            }
            writeFile(folder() + "/target.txt", text);
            prefs().set("autoeq_target_name", files::stem(paths[0].substr(paths[0].find_last_of('/') + 1)));
            prefs().set("autoeq_target", "file");
            loadTarget(s);
        });
    });
}

void toggle(const ScreenPtr& s)
{
    if (applied()) {
        // Back to what the DDC effect had before.
        const std::string before = prefs().get("autoeq_restore");
        const size_t cut = before.find('|');
        dsp().set("ddc_file", cut == std::string::npos ? std::string() : before.substr(cut + 1));
        dsp().set("ddc_enable", cut != std::string::npos && before.substr(0, cut) == "true");
        toast(t("x_autoeq_stopped"));
        return;
    }
    if (s->vdc.empty())
        return;
    prefs().set("autoeq_restore", std::string(dsp().flag("ddc_enable") ? "true" : "false") + "|" + dsp().get("ddc_file"));
    play(s);
    dsp().set("ddc_file", std::string("DDC/") + kWorkFile);
    dsp().set("ddc_enable", true);
    toast(t(dsp().flag("powered_on") ? "x_autoeq_applied" : "x_autoeq_applied_off"));
}

void saveProfile(const ScreenPtr& s)
{
    PromptSpec p;
    p.hint = t("filelibrary_new_file_name");
    p.check = [](const std::string& typed) { return archive::safeName(typed).empty() ? std::string(t("x_name_needed")) : std::string(); };
    std::weak_ptr<Screen> open = s;
    prompt(t("x_autoeq_save"), profileName(), p, [open](const std::string& typed) {
        auto s = open.lock();
        if (!s || s->vdc.empty())
            return;
        const std::string name = archive::safeName(typed), vdc = s->vdc;
        auto write = [name, vdc] {
            std::string error;
            if (!files::write("DDC", name + ".vdc", vdc, true, &error)) {
                toast(error);
                return;
            }
            core().filesChanged("DDC");
            toast(tf("x_autoeq_saved", {name}));
        };
        if (files::exists("DDC", name + ".vdc"))
            confirm(t("filelibrary_file_exists"), tf("x_autoeq_replace", {name}), write, t("x_replace"));
        else
            write();
    });
}

} // namespace

void openAutoEq()
{
    auto s = std::make_shared<Screen>();

    s->headphones = row({t("x_autoeq_headphones"), "", "headphones", {}, nullptr, true});
    s->targetRow = row({t("x_autoeq_target"), "", "chart_timeline_variant", {}, nullptr, true});
    on(s->headphones, "activated", [s] { chooseHeadphones(s); });
    on(s->targetRow, "activated", [s] { chooseTarget(s); });
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(s->headphones), TRUE);
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(s->targetRow), TRUE);

    s->graph = gtk_drawing_area_new();
    gtk_widget_set_size_request(s->graph, -1, 190);
    addStyle(s->graph, "jd-surface");
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(s->graph), drawGraph, s.get(), nullptr);
    onWhile(s->graph, adw_style_manager_get_default(), "notify::dark", [graph = s->graph] { gtk_widget_queue_draw(graph); });
    s->fit = text("", "jd-hint");
    GtkWidget* legends = box(GTK_ORIENTATION_HORIZONTAL, 14,
                             {legend("x_autoeq_measured", "measured"), legend("x_autoeq_target_short", "target"), legend("x_autoeq_result", "result")});
    GtkWidget* preview = box(GTK_ORIENTATION_VERTICAL, 8, {s->graph, legends, s->fit});
    addStyle(preview, "card");
    addStyle(preview, "jd-card");
    addStyle(preview, "jd-padded");

    s->apply = textButton("", [s] { toggle(s); }, "pill");
    gtk_widget_set_halign(s->apply, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(s->apply, 200, 48);
    s->save = textButton(t("x_autoeq_save"), [s] { saveProfile(s); });
    s->share = textButton(t("x_autoeq_export"), [s] {
        if (!s->vdc.empty())
            saveFile(archive::safeName(profileName()) + ".vdc", s->vdc, [](bool saved) {
                if (saved)
                    toast(t("x_saved"));
            });
    });
    gtk_widget_set_hexpand(s->save, TRUE);
    gtk_widget_set_hexpand(s->share, TRUE);
    GtkWidget* keep = box(GTK_ORIENTATION_HORIZONTAL, 10, {s->save, s->share});
    gtk_box_set_homogeneous(GTK_BOX(keep), TRUE);

    SliderSpec gain{t("x_autoeq_max_gain"), 0, 12, "dB", 1, 0.5};
    SliderSpec count{t("x_autoeq_filters"), 3, 20, "", 0, 1};
    GtkWidget* content = column({section("", {s->headphones, s->targetRow}), preview, s->apply, keep,
                                 section(t("x_autoeq_tuning"), {sliderRow(prefs(), "autoeq_gain", gain), sliderRow(prefs(), "autoeq_filters", count)}),
                                 note(t("x_autoeq_note"))});
    if (!openPage("AutoEQ", content))
        return;
    on(content, "destroy", [s] {
        s->alive = false;
        // What the sliders left pending is written now: the page goes, the sound stays.
        if (s->writing) {
            g_source_remove(s->writing);
            s->writing = 0;
            if (applied() && !s->vdc.empty() && s->vdc != s->written)
                play(s);
        }
    });
    prefs().bind(content, {"autoeq_gain", "autoeq_filters"}, [s] {
        if (s->alive)
            compute(s);
    });
    dsp().bind(content, {"ddc_enable", "ddc_file"}, [s] {
        if (s->alive)
            show(s);
    });
    loadMeasured(s);
}

} // namespace ui
