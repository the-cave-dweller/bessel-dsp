#include "Surface.h"
#include "Ui.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace ui {

namespace {

const int kPoints = 128;

std::string pretty(double f) { return f < 1000 ? number(f, 1) : number(f / 1000, 1) + "k"; }

} // namespace

Surface* Surface::create(const Spec& spec) { return new Surface(spec); }

Surface::Surface(const Spec& spec) : spec_(spec)
{
    for (int i = 0; i < kPoints; i++)
        at_.push_back(spec.low * std::pow(spec.high / spec.low, (double)i / (kPoints - 1)));
    response_.assign(kPoints, 0.0);

    area_ = gtk_drawing_area_new();
    gtk_widget_set_size_request(area_, -1, spec.height);
    gtk_widget_set_hexpand(area_, TRUE);
    addStyle(area_, "jd-surface");
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area_), draw, this, nullptr);
    g_object_set_data_full(G_OBJECT(area_), "jd-surface", this, [](gpointer data) { delete static_cast<Surface*>(data); });
    if (spec.knobs)
        interact();
}

double Surface::x(double freq) const { return std::log(freq / spec_.low) / std::log(spec_.high / spec_.low) * width_; }
double Surface::y(double db) const { return (1 - (db - spec_.min) / (spec_.max - spec_.min)) * height_; }

void Surface::set(const std::vector<double>& freqs, const std::vector<double>& gains, const std::vector<double>& response)
{
    freqs_ = freqs;
    gains_ = gains;
    setResponse(response);
}

void Surface::setResponse(const std::vector<double>& response)
{
    if (response.size() == at_.size())
        response_ = response;
    gtk_widget_queue_draw(area_);
}

void Surface::setRange(double min, double max, double grid)
{
    spec_.min = min;
    spec_.max = max;
    spec_.grid = grid;
    gtk_widget_queue_draw(area_);
}

void Surface::fit(const std::vector<double>& values, double least)
{
    double top = 0, bottom = 0;
    for (double v : values) {
        top = std::max(top, v);
        bottom = std::min(bottom, v);
    }
    const double max = std::max(least, std::ceil((top + 1) / 3) * 3), min = std::min(-least, std::floor((bottom - 1) / 3) * 3);
    setRange(min, max, max - min > 48 ? 6 : 3);
}

void Surface::draw(GtkDrawingArea*, cairo_t* cr, int width, int height, gpointer data)
{
    auto* s = static_cast<Surface*>(data);
    s->width_ = width;
    s->height_ = height;
    if (width < 2 || height < 2)
        return;
    // The colour of the widget is the accent of the theme (see style.css);
    // the text takes the colour of what holds it.
    GdkRGBA accent, ink;
    gtk_widget_get_color(s->area_, &accent);
    gtk_widget_get_color(gtk_widget_get_parent(s->area_), &ink);
    const Spec& spec = s->spec_;

    cairo_set_source_rgba(cr, ink.red, ink.green, ink.blue, 0.16);
    for (double db = spec.min + spec.grid; db < spec.max - spec.grid / 2; db += spec.grid) {
        cairo_set_line_width(cr, std::abs(db) < 1e-6 ? 2.5 : 1.4);
        cairo_move_to(cr, 0, s->y(db));
        cairo_line_to(cr, width, s->y(db));
        cairo_stroke(cr);
    }
    cairo_set_line_width(cr, 1.4);
    for (size_t i = 0; i < s->freqs_.size(); i++) {
        const double px = s->x(s->freqs_[i]);
        cairo_move_to(cr, px, height);
        cairo_line_to(cr, px, std::clamp(s->y(i < s->gains_.size() ? s->gains_[i] : 0), 0.0, (double)height));
    }
    cairo_stroke(cr);

    auto trace = [&] {
        for (size_t i = 0; i < s->at_.size(); i++) {
            if (i)
                cairo_line_to(cr, s->x(s->at_[i]), s->y(s->response_[i]));
            else
                cairo_move_to(cr, s->x(s->at_[i]), s->y(s->response_[i]));
        }
    };
    trace();
    cairo_line_to(cr, width, height);
    cairo_line_to(cr, 0, height);
    cairo_close_path(cr);
    cairo_pattern_t* fade = cairo_pattern_create_linear(0, 0, 0, height);
    cairo_pattern_add_color_stop_rgba(fade, 0, accent.red, accent.green, accent.blue, 0.75);
    cairo_pattern_add_color_stop_rgba(fade, 1, accent.red, accent.green, accent.blue, 0);
    cairo_set_source(cr, fade);
    cairo_fill(cr);
    cairo_pattern_destroy(fade);
    trace();
    cairo_set_source_rgba(cr, accent.red, accent.green, accent.blue, 1);
    cairo_set_line_width(cr, 3);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_stroke(cr);

    if (spec.knobs) {
        const bool focus = gtk_widget_has_visible_focus(s->area_);
        for (size_t i = 0; i < s->freqs_.size() && i < s->gains_.size(); i++) {
            cairo_arc(cr, s->x(s->freqs_[i]), s->y(s->gains_[i]), 6.5, 0, 2 * G_PI);
            cairo_set_source_rgba(cr, accent.red, accent.green, accent.blue, 1);
            cairo_fill_preserve(cr);
            if ((int)i == s->selected_ && focus) {
                cairo_set_source_rgba(cr, ink.red, ink.green, ink.blue, 1);
                cairo_set_line_width(cr, 2);
                cairo_stroke(cr);
            } else {
                cairo_new_path(cr);
            }
        }
    }

    // Gain above and frequency below each band, where there is room.
    PangoLayout* layout = gtk_widget_create_pango_layout(s->area_, nullptr);
    PangoFontDescription* font = pango_font_description_new();
    pango_font_description_set_absolute_size(font, 11 * PANGO_SCALE);
    pango_layout_set_font_description(layout, font);
    pango_font_description_free(font);
    cairo_set_source_rgba(cr, ink.red, ink.green, ink.blue, 0.9);
    double used = -1e9;
    for (size_t i = 0; i < s->freqs_.size(); i++) {
        const std::string top = fixed(i < s->gains_.size() ? s->gains_[i] : 0, spec.digits), bottom = pretty(s->freqs_[i]);
        int wt = 0, wb = 0, h = 0;
        pango_layout_set_text(layout, top.c_str(), -1);
        pango_layout_get_pixel_size(layout, &wt, &h);
        pango_layout_set_text(layout, bottom.c_str(), -1);
        pango_layout_get_pixel_size(layout, &wb, nullptr);
        const double half = std::max(wt, wb) / 2.0, px = std::clamp(s->x(s->freqs_[i]), half + 2, width - half - 2);
        if (px - half < used + 5)
            continue;
        used = px + half;
        cairo_move_to(cr, px - wb / 2.0, height - h - 3);
        pango_cairo_show_layout(cr, layout);
        pango_layout_set_text(layout, top.c_str(), -1);
        cairo_move_to(cr, px - wt / 2.0, 3);
        pango_cairo_show_layout(cr, layout);
    }
    g_object_unref(layout);
}

int Surface::nearest(double px) const
{
    int best = 0;
    for (size_t i = 1; i < freqs_.size(); i++)
        if (std::abs(x(freqs_[i]) - px) < std::abs(x(freqs_[(size_t)best]) - px))
            best = (int)i;
    return best;
}

void Surface::put(int band, double gain)
{
    if (band < 0 || band >= (int)gains_.size())
        return;
    selected_ = band;
    gain = std::clamp(std::round(std::round(gain / spec_.step) * spec_.step * 100) / 100, spec_.min, spec_.max);
    gtk_accessible_update_property(GTK_ACCESSIBLE(area_), GTK_ACCESSIBLE_PROPERTY_LABEL, (pretty(freqs_[(size_t)band]) + " Hz").c_str(),
                                   GTK_ACCESSIBLE_PROPERTY_VALUE_TEXT, fixed(gain, spec_.digits).c_str(), -1);
    if (onchange)
        onchange(band, gain);
}

void Surface::interact()
{
    gtk_widget_set_focusable(area_, TRUE);
    gtk_widget_set_cursor_from_name(area_, "ns-resize");

    // On a sheet nothing scrolls under it: the touch is taken at once.
    GtkGesture* drag = gtk_gesture_drag_new();
    gtk_widget_add_controller(area_, GTK_EVENT_CONTROLLER(drag));
    auto start = std::make_shared<double>(0);
    onPoint(drag, "drag-begin", [this, drag, start](double px, double py) {
        gtk_gesture_set_state(drag, GTK_EVENT_SEQUENCE_CLAIMED);
        gtk_widget_grab_focus(area_);
        held_ = nearest(px);
        *start = py;
        put(held_, spec_.max - py / height_ * (spec_.max - spec_.min));
    });
    onPoint(drag, "drag-update", [this, start](double, double dy) {
        if (held_ >= 0)
            put(held_, spec_.max - (*start + dy) / height_ * (spec_.max - spec_.min));
    });
    onPoint(drag, "drag-end", [this](double, double) { held_ = -1; });

    onKey(area_, [this](guint key, GdkModifierType state) {
        const double big = state & GDK_SHIFT_MASK ? 5 : 1;
        const int count = (int)freqs_.size();
        if (!count)
            return false;
        selected_ = std::clamp(selected_, 0, count - 1);
        const double now = gains_[(size_t)selected_];
        switch (key) {
        case GDK_KEY_Left: selected_ = std::max(0, selected_ - 1); break;
        case GDK_KEY_Right: selected_ = std::min(count - 1, selected_ + 1); break;
        case GDK_KEY_Up: put(selected_, now + spec_.step * big); break;
        case GDK_KEY_Down: put(selected_, now - spec_.step * big); break;
        case GDK_KEY_Page_Up: put(selected_, now + spec_.step * 10); break;
        case GDK_KEY_Page_Down: put(selected_, now - spec_.step * 10); break;
        case GDK_KEY_Home: put(selected_, 0); break;
        default: return false;
        }
        gtk_widget_queue_draw(area_);
        return true;
    });
    on(area_, "state-flags-changed", [this] { gtk_widget_queue_draw(area_); });
}

} // namespace ui
