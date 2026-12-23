// A round control turned with the finger, for values that are set by ear.
#include "Ui.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace ui {

namespace {

const double kHalfSweep = 135; // degrees to each side of the top; the gap is at the bottom
const double kGrip = 8;        // pixels the finger moves before the knob takes the gesture

struct Knob {
    Store* store = nullptr;
    std::string key;
    KnobSpec spec;
    GtkWidget* area = nullptr;
    double startX = 0, startY = 0;
    double angle = 0, finger = 0; // of the pointer and of the finger, in degrees from the top
    bool turning = false;

    double step() const { return spec.step > 0 ? spec.step : std::pow(10.0, -spec.digits); }
    double snap(double v) const
    {
        const double scale = std::pow(10.0, spec.digits);
        return std::clamp(std::round(std::round(v / step()) * step() * scale) / scale, spec.min, spec.max);
    }
    double value() const { return std::clamp(store->num(key), spec.min, spec.max); }
    double fraction() const { return spec.max > spec.min ? (value() - spec.min) / (spec.max - spec.min) : 0; }
    std::string shown(double v) const { return spec.text ? spec.text(v) : fixed(v, spec.digits) + spec.unit; }
    void set(double v)
    {
        v = snap(v);
        if (v != value())
            store->set(key, v);
    }
};

// Degrees from the top of the knob, clockwise, of a point of the widget.
bool angleAt(const Knob& k, double x, double y, double& degrees)
{
    const double dx = x - gtk_widget_get_width(k.area) / 2.0, dy = y - gtk_widget_get_height(k.area) / 2.0;
    // Next to the centre a small move is a large turn.
    if (std::hypot(dx, dy) < 12)
        return false;
    degrees = std::atan2(dx, -dy) * 180 / G_PI;
    return true;
}

void draw(GtkDrawingArea* area, cairo_t* cr, int width, int height, gpointer data)
{
    auto* k = static_cast<Knob*>(data);
    GdkRGBA accent, ink;
    gtk_widget_get_color(GTK_WIDGET(area), &accent); // see .jd-surface in style.css
    gtk_widget_get_color(gtk_widget_get_parent(GTK_WIDGET(area)), &ink);
    const double fade = gtk_widget_is_sensitive(GTK_WIDGET(area)) ? 1 : 0.4;
    const double radius = std::min(width, height) / 2.0 - 7, x = width / 2.0, y = height / 2.0;
    // Angles of cairo start at three o'clock and grow clockwise.
    const double from = (270 - kHalfSweep) * G_PI / 180, to = (270 + kHalfSweep) * G_PI / 180;
    const double at = from + k->fraction() * (to - from);

    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_width(cr, 7);
    cairo_set_source_rgba(cr, ink.red, ink.green, ink.blue, 0.14 * fade);
    cairo_arc(cr, x, y, radius, from, to);
    cairo_stroke(cr);
    cairo_set_source_rgba(cr, accent.red, accent.green, accent.blue, fade);
    cairo_arc(cr, x, y, radius, from, std::max(at, from + 0.001));
    cairo_stroke(cr);

    // The body of the knob and the mark that turns with it.
    cairo_set_source_rgba(cr, ink.red, ink.green, ink.blue, 0.07 * fade);
    cairo_arc(cr, x, y, radius - 11, 0, 2 * G_PI);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, accent.red, accent.green, accent.blue, fade);
    cairo_arc(cr, x + (radius - 21) * std::cos(at), y + (radius - 21) * std::sin(at), 4.5, 0, 2 * G_PI);
    cairo_fill(cr);
    if (gtk_widget_has_visible_focus(GTK_WIDGET(area))) {
        cairo_set_line_width(cr, 2);
        cairo_set_source_rgba(cr, accent.red, accent.green, accent.blue, 0.5);
        cairo_arc(cr, x, y, radius - 11, 0, 2 * G_PI);
        cairo_stroke(cr);
    }

    PangoLayout* layout = gtk_widget_create_pango_layout(GTK_WIDGET(area), k->shown(k->value()).c_str());
    PangoAttrList* bold = pango_attr_list_new();
    pango_attr_list_insert(bold, pango_attr_weight_new(PANGO_WEIGHT_BOLD));
    pango_layout_set_attributes(layout, bold);
    pango_attr_list_unref(bold);
    int w = 0, h = 0;
    pango_layout_get_pixel_size(layout, &w, &h);
    cairo_set_source_rgba(cr, ink.red, ink.green, ink.blue, fade);
    cairo_move_to(cr, x - w / 2.0, y - h / 2.0);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
}

void typeValue(Knob* k)
{
    Store* store = k->store;
    const std::string key = k->key;
    const KnobSpec spec = k->spec;
    const double min = spec.min, max = spec.max, step = k->step();
    PromptSpec p;
    p.hint = fixed(min, spec.digits) + spec.unit + " … " + fixed(max, spec.digits) + spec.unit;
    p.check = [min, max](const std::string& typed) {
        double v = 0;
        return typedNumber(typed, v) && v >= min && v <= max ? std::string() : std::string(t("slider_dialog_format_error"));
    };
    prompt(spec.title, number(store->num(key), 6), p, [store, key, min, max, step](const std::string& typed) {
        double v = 0;
        if (typedNumber(typed, v))
            store->set(key, std::clamp(std::round(v / step) * step, min, max));
    });
}

} // namespace

GtkWidget* knob(Store& store, const std::string& key, const KnobSpec& spec)
{
    auto* k = new Knob;
    k->store = &store;
    k->key = key;
    k->spec = spec;
    k->area = GTK_WIDGET(g_object_new(GTK_TYPE_DRAWING_AREA, "accessible-role", GTK_ACCESSIBLE_ROLE_SLIDER, nullptr));
    g_object_set_data_full(G_OBJECT(k->area), "jd-knob", k, [](gpointer data) { delete static_cast<Knob*>(data); });
    gtk_widget_set_size_request(k->area, 124, 124);
    gtk_widget_set_halign(k->area, GTK_ALIGN_CENTER);
    gtk_widget_set_focusable(k->area, TRUE);
    addStyle(k->area, "jd-surface");
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(k->area), draw, k, nullptr);
    gtk_accessible_update_property(GTK_ACCESSIBLE(k->area), GTK_ACCESSIBLE_PROPERTY_LABEL, spec.title.c_str(), GTK_ACCESSIBLE_PROPERTY_VALUE_MIN,
                                   spec.min, GTK_ACCESSIBLE_PROPERTY_VALUE_MAX, spec.max, -1);

    // The finger turns the knob by the angle it goes around the centre, from
    // wherever it lands: nothing jumps on touch, and a touch that does not
    // move is not a turn, so the page under it can still be scrolled past.
    GtkGesture* drag = gtk_gesture_drag_new();
    gtk_widget_add_controller(k->area, GTK_EVENT_CONTROLLER(drag));
    onPoint(drag, "drag-begin", [k](double x, double y) {
        k->startX = x;
        k->startY = y;
        k->turning = false;
    });
    onPoint(drag, "drag-update", [k, drag](double dx, double dy) {
        double now = 0;
        if (!k->turning) {
            if (std::hypot(dx, dy) < kGrip || !angleAt(*k, k->startX + dx, k->startY + dy, now))
                return;
            gtk_gesture_set_state(drag, GTK_EVENT_SEQUENCE_CLAIMED);
            gtk_widget_grab_focus(k->area);
            k->turning = true;
            k->angle = k->fraction() * 2 * kHalfSweep - kHalfSweep;
            k->finger = now;
            return;
        }
        if (!angleAt(*k, k->startX + dx, k->startY + dy, now))
            return;
        double turned = now - k->finger;
        if (turned > 180)
            turned -= 360;
        else if (turned < -180)
            turned += 360;
        k->finger = now;
        k->angle = std::clamp(k->angle + turned, -kHalfSweep, kHalfSweep);
        k->set(k->spec.min + (k->angle + kHalfSweep) / (2 * kHalfSweep) * (k->spec.max - k->spec.min));
    });
    onPoint(drag, "drag-end", [k, drag](double dx, double dy) {
        // A touch on the number, without moving: type the value.
        const double x = k->startX - gtk_widget_get_width(k->area) / 2.0, y = k->startY - gtk_widget_get_height(k->area) / 2.0;
        if (!k->turning && std::hypot(dx, dy) < 4 && std::hypot(x, y) < 30) {
            gtk_gesture_set_state(drag, GTK_EVENT_SEQUENCE_CLAIMED);
            typeValue(k);
        }
        k->turning = false;
    });
    onKey(k->area, [k](guint key, GdkModifierType) {
        // A hundredth of the range, at least one step.
        const double stride = std::max(k->step(), std::round((k->spec.max - k->spec.min) / 100 / k->step()) * k->step());
        switch (key) {
        case GDK_KEY_Left: case GDK_KEY_Down: case GDK_KEY_minus: k->set(k->value() - stride); return true;
        case GDK_KEY_Right: case GDK_KEY_Up: case GDK_KEY_plus: k->set(k->value() + stride); return true;
        case GDK_KEY_Page_Down: k->set(k->value() - stride * 10); return true;
        case GDK_KEY_Page_Up: k->set(k->value() + stride * 10); return true;
        case GDK_KEY_Home: k->set(k->spec.min); return true;
        case GDK_KEY_End: k->set(k->spec.max); return true;
        case GDK_KEY_Return: case GDK_KEY_KP_Enter: typeValue(k); return true;
        default: return false;
        }
    });
    on(k->area, "notify::has-focus", [k] { gtk_widget_queue_draw(k->area); });
    on(k->area, "notify::sensitive", [k] { gtk_widget_queue_draw(k->area); });

    GtkWidget* title = text(spec.title, "jd-hint");
    gtk_label_set_xalign(GTK_LABEL(title), 0.5f);
    gtk_label_set_justify(GTK_LABEL(title), GTK_JUSTIFY_CENTER);
    GtkWidget* held = box(GTK_ORIENTATION_VERTICAL, 2, {k->area, title});
    addStyle(held, "jd-knob");
    store.bind(held, {key}, [k] {
        gtk_widget_queue_draw(k->area);
        gtk_accessible_update_property(GTK_ACCESSIBLE(k->area), GTK_ACCESSIBLE_PROPERTY_VALUE_NOW, k->value(), GTK_ACCESSIBLE_PROPERTY_VALUE_TEXT,
                                       k->shown(k->value()).c_str(), -1);
    });
    return held;
}

} // namespace ui
