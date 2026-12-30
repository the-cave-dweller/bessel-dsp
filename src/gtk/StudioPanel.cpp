#include "Studio.h"
#include "Ui.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace ui
{
namespace
{
struct Panel : std::enable_shared_from_this<Panel> {
    GtkWidget *area, *caption, *details, *undo, *redo, *a, *b, *toggle, *tools;
    studio::Plot plot;
    int mode = 0;
    unsigned serial = 0;
    bool dirty = true;
    bool wide = false, expanded = false, busy = false;
    void refresh()
    {
        setStyle(a, "suggested-action", !dsp().bankB());
        setStyle(b, "suggested-action", dsp().bankB());
        gtk_widget_set_sensitive(undo, dsp().canUndo());
        gtk_widget_set_sensitive(redo, dsp().canRedo());
        gtk_widget_set_visible(details, wide || expanded);
        gtk_widget_set_visible(toggle, !wide);
        if (wide || expanded) {
            updatePlot();
            gtk_widget_queue_draw(area);
        }
    }
    void invalidate()
    {
        mode = 0;
        dirty = true;
        serial++;
        refresh();
    }
    void updatePlot()
    {
        if (mode == 0 && dirty) {
            plot = studio::preview(dsp().values(), studio::rate(), studio::block());
            dirty = false;
        }
        auto& curves = mode == 2 ? plot.phase : mode == 3 ? plot.delay : plot.db;
        if (curves[0].empty())
            return;
        auto label = mode == 0   ? "x_studio_target"
                     : mode == 1 ? "x_studio_mag"
                     : mode == 2 ? "x_studio_phase"
                                 : "x_studio_delay";
        std::string name =
            std::string(t(label)) + "  ·  " + (mode ? std::to_string(studio::rate()) + " Hz" : plot.label);
        if (mode >= 2)
            name += mode == 2 ? "  (°)" : "  (ms)";
        if (mode < 2)
            name += "  ·  " + app::formatNumber(plot.peak, 1) + " dB";
        gtk_label_set_text(GTK_LABEL(caption), name.c_str());
    }
    void draw(cairo_t* c, int width, int height)
    {
        auto& curves = mode == 2 ? plot.phase : mode == 3 ? plot.delay : plot.db;
        if (curves[0].empty()) return;
        GdkRGBA fg;
        gtk_widget_get_color(area, &fg);
        double limit = mode == 2 ? 180 : mode == 3 ? 10 : 12;
        for (auto& values : curves)
            for (double v : values)
                if (std::isfinite(v))
                    limit = std::max(limit, std::min(mode == 3 ? 200. : 36., std::ceil(std::abs(v))));
        double w = width - 34, h = height - 26;
        auto ink = [&](double alpha) { cairo_set_source_rgba(c, fg.red, fg.green, fg.blue, alpha); };
        cairo_set_font_size(c, 10);
        for (int j = 0; j <= 3; j++) {
            double x = 26 + j * w / 3;
            ink(.18);
            cairo_move_to(c, x, 6);
            cairo_line_to(c, x, h + 6);
            cairo_stroke(c);
            ink(.84);
            cairo_move_to(c, x - (j == 3 ? 18 : 5), height - 4);
            cairo_show_text(c, std::array<const char*, 4>{"20", "200", "2k", "20k"}[j]);
        }
        for (int j = -1; j <= 1; j++) {
            double y = 6 + h * (j + 1) / 2;
            ink(j == 0 ? .33 : .13);
            cairo_move_to(c, 26, y);
            cairo_line_to(c, width - 7, y);
            cairo_stroke(c);
            ink(.84);
            cairo_move_to(c, 0, y + 4);
            cairo_show_text(c, app::formatNumber(-j * limit, 0).c_str());
        }
        for (int ch = 0; ch < 2; ch++) {
            auto& v = curves[ch];
            if (ch && v == curves[0])
                continue;
            if (ch)
                cairo_set_source_rgb(c, .94, .52, .18);
            else
                cairo_set_source_rgb(c, .12, .68, .62);
            cairo_set_line_width(c, 2);
            for (size_t i = 0; i < v.size(); i++) {
                double x = 26 + w * i / (v.size() - 1), y = 6 + h * (1 - std::clamp(v[i] / limit, -1., 1.)) / 2;
                if (!i || (mode == 2 && std::abs(v[i] - v[i - 1]) > 180))
                    cairo_move_to(c, x, y);
                else
                    cairo_line_to(c, x, y);
            }
            cairo_stroke(c);
        }
    }
    void run(const std::string& id)
    {
        if (id == "copy") {
            dsp().copyBank();
            toast(t("x_studio_copied"));
        } else if (id == "match")
            toast(t(studio::match() ? "x_studio_matched" : "x_studio_need"));
        else if (id == "trim")
            studio::headroom();
        else if (id == "vst")
            prompt(t("x_studio_vst"), core().pluginPath(), {t("x_studio_trusted")}, [](const std::string& path) {
                if (!core().setPlugin(path))
                    toast(t("x_studio_vsterror"));
            });
        else if (id == "help")
            inform(t("x_studio_more"), t("x_studio_help"));
        else if (id == "target") {
            expanded = true;
            invalidate();
        } else if (!id.empty() && !busy) {
            busy = true;
            gtk_widget_set_sensitive(tools, false);
            toast(t("x_studio_busy"));
            auto rev = serial;
            studio::analyze(id == "bench", [weak = weak_from_this(), rev, id](studio::Plot p, std::string out) {
                auto self = weak.lock();
                if (!self)
                    return;
                self->busy = false;
                gtk_widget_set_sensitive(self->tools, true);
                if (!out.empty()) {
                    if (id == "bench")
                        out = std::string(t("x_studio_benchtext")) + "\n\n" + out;
                    inform(t("x_studio_more"), out);
                } else if (self->serial == rev) {
                    self->plot = std::move(p);
                    self->expanded = true;
                    self->mode = id == "mag" ? 1 : id == "phase" ? 2 : 3;
                    self->refresh();
                }
            });
        }
    }
};
}
GtkWidget* withStudio(GtkWidget* scroll)
{
    auto p = std::make_shared<Panel>();
    p->area = gtk_drawing_area_new();
    p->caption = text("", "caption");
    p->details = box(GTK_ORIENTATION_VERTICAL, 3, {p->caption, p->area});
    gtk_widget_set_size_request(p->area, -1, 126);
    gtk_drawing_area_set_draw_func(
        GTK_DRAWING_AREA(p->area),
        [](GtkDrawingArea*, cairo_t* c, int w, int h, gpointer data) { static_cast<Panel*>(data)->draw(c, w, h); },
        p.get(), nullptr);
    p->a = textButton("A", [p] {
        dsp().selectBank(false);
        p->invalidate();
    });
    p->b = textButton("B", [p] {
        dsp().selectBank(true);
        p->invalidate();
    });
    p->undo = textButton(
        "↶",
        [p] {
            dsp().history(-1);
            p->invalidate();
        },
        "flat");
    p->redo = textButton(
        "↷",
        [p] {
            dsp().history(1);
            p->invalidate();
        },
        "flat");
    gtk_widget_set_tooltip_text(p->undo, t("x_studio_undo"));
    gtk_widget_set_tooltip_text(p->redo, t("x_studio_redo"));
    p->toggle = textButton(
        "EQ",
        [p] {
            p->expanded = !p->expanded;
            p->refresh();
        },
        "flat");
    gtk_widget_set_tooltip_text(p->toggle, t("x_studio_chart"));
    p->tools = textButton(
        "•••",
        [p] {
            choose(t("x_studio_more"),
                   {{"target", t("x_studio_target")},
                    {"mag", t("x_studio_mag")},
                    {"phase", std::string(t("x_studio_phase")) + " (°)"},
                    {"delay", std::string(t("x_studio_delay")) + " (ms)"},
                    {"trim", t("x_studio_head")},
                    {"copy", t("x_studio_copy")},
                    {"match", t("x_studio_match")},
                    {"bench", t("x_studio_bench")},
                    {"vst", t("x_studio_vst")},
                    {"help", t("x_studio_help")}},
                   "", [weak = p->weak_from_this()](auto id) {
                       if (auto s = weak.lock())
                           s->run(id);
                   });
        },
        "flat");
    gtk_widget_set_tooltip_text(p->tools, t("x_studio_more"));
    auto* strip = box(GTK_ORIENTATION_HORIZONTAL, 2, {p->toggle, p->undo, p->redo, p->a, p->b, p->tools});
    gtk_widget_set_halign(strip, GTK_ALIGN_CENTER);
    auto* panel = box(GTK_ORIENTATION_VERTICAL, 5, {strip, p->details});
    gtk_widget_set_margin_start(panel, 8);
    gtk_widget_set_margin_end(panel, 8);
    gtk_widget_set_margin_bottom(panel, 4);
    gtk_widget_set_hexpand(scroll, true);
    gtk_widget_set_vexpand(scroll, true);
    auto* layout = box(GTK_ORIENTATION_VERTICAL, 2, {scroll, panel});
    auto* bin = adw_breakpoint_bin_new();
    gtk_widget_set_size_request(bin, 280, 220);
    adw_breakpoint_bin_set_child(ADW_BREAKPOINT_BIN(bin), layout);
    auto* bp = adw_breakpoint_new(adw_breakpoint_condition_parse("min-width: 850sp"));
    auto resize = [layout, panel, p](bool wide) {
        p->wide = wide;
        gtk_orientable_set_orientation(GTK_ORIENTABLE(layout),
                                       wide ? GTK_ORIENTATION_HORIZONTAL : GTK_ORIENTATION_VERTICAL);
        gtk_widget_set_size_request(panel, wide ? 352 : -1, -1);
        gtk_widget_set_size_request(p->area, -1, wide ? 214 : 126);
        gtk_widget_set_margin_top(panel, wide ? 16 : 0);
        p->refresh();
    };
    on(bp, "apply", [resize] { resize(true); });
    on(bp, "unapply", [resize] { resize(false); });
    adw_breakpoint_bin_add_breakpoint(ADW_BREAKPOINT_BIN(bin), bp);
    dsp().bind(panel, {}, [p] { p->invalidate(); });
    core().listen(panel, app::Topic::Status, [p] { p->invalidate(); });
    return bin;
}
}
