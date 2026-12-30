#include "Ui.h"
#include "Studio.h"
#include "Settings.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace ui {

namespace {

using TextFn = std::function<void(const char*)>;
using PointFn = std::function<void(double, double)>;
using KeyFn = std::function<bool(guint, GdkModifierType)>;

void callFn(Fn* fn) { (*fn)(); }
void dropFn(gpointer data, GClosure*) { delete static_cast<Fn*>(data); }
void callText(GObject*, const char* text, gpointer data) { (*static_cast<TextFn*>(data))(text ? text : ""); }
void dropText(gpointer data, GClosure*) { delete static_cast<TextFn*>(data); }
void callPoint(GObject*, double x, double y, gpointer data) { (*static_cast<PointFn*>(data))(x, y); }
void dropPoint(gpointer data, GClosure*) { delete static_cast<PointFn*>(data); }
gboolean callKey(GObject*, guint key, guint, GdkModifierType state, gpointer data) { return (*static_cast<KeyFn*>(data))(key, state); }
void dropKey(gpointer data, GClosure*) { delete static_cast<KeyFn*>(data); }
gboolean callLater(gpointer data)
{
    (*static_cast<Fn*>(data))();
    return G_SOURCE_REMOVE;
}
void dropLater(gpointer data) { delete static_cast<Fn*>(data); }

gulong onText(gpointer object, const char* signal, TextFn fn)
{
    return g_signal_connect_data(object, signal, G_CALLBACK(callText), new TextFn(std::move(fn)), dropText, GConnectFlags(0));
}

std::string iconName(const char* name)
{
    std::string full = std::string("jd-") + name + "-symbolic";
    std::replace(full.begin(), full.end(), '_', '-');
    return full;
}

void label(GtkWidget* widget, const std::string& text)
{
    gtk_accessible_update_property(GTK_ACCESSIBLE(widget), GTK_ACCESSIBLE_PROPERTY_LABEL, text.c_str(), -1);
}

} // namespace

std::string number(double value, int digits) { return app::formatNumber(value, digits); }

std::string fixed(double value, int digits)
{
    char format[16], out[G_ASCII_DTOSTR_BUF_SIZE + 32];
    g_snprintf(format, sizeof format, "%%.%df", std::clamp(digits, 0, 9));
    return g_ascii_formatd(out, sizeof out, format, value);
}

bool typedNumber(const std::string& text, double& value)
{
    std::string s = text;
    std::replace(s.begin(), s.end(), ',', '.');
    return jdsp::parseNumber(s, value) && std::isfinite(value);
}

// ------------------------------------------------------------- signals
gulong on(gpointer object, const char* signal, Fn fn)
{
    return g_signal_connect_data(object, signal, G_CALLBACK(callFn), new Fn(std::move(fn)), dropFn, G_CONNECT_SWAPPED);
}

gulong onWhile(GtkWidget* owner, gpointer object, const char* signal, Fn fn)
{
    GClosure* closure = g_cclosure_new_swap(G_CALLBACK(callFn), new Fn(std::move(fn)), dropFn);
    g_object_watch_closure(G_OBJECT(owner), closure);
    return g_signal_connect_closure(object, signal, closure, FALSE);
}

gulong onPoint(gpointer object, const char* signal, PointFn fn)
{
    return g_signal_connect_data(object, signal, G_CALLBACK(callPoint), new PointFn(std::move(fn)), dropPoint, GConnectFlags(0));
}

void onTap(GtkWidget* widget, Fn fn)
{
    GtkGesture* click = gtk_gesture_click_new();
    gtk_widget_add_controller(widget, GTK_EVENT_CONTROLLER(click));
    on(click, "released", std::move(fn));
}

void onKey(GtkWidget* widget, KeyFn fn)
{
    GtkEventController* keys = gtk_event_controller_key_new();
    gtk_widget_add_controller(widget, keys);
    g_signal_connect_data(keys, "key-pressed", G_CALLBACK(callKey), new KeyFn(std::move(fn)), dropKey, GConnectFlags(0));
}

void later(Fn fn, unsigned milliseconds)
{
    if (milliseconds)
        g_timeout_add_full(G_PRIORITY_DEFAULT, milliseconds, callLater, new Fn(std::move(fn)), dropLater);
    else
        g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, callLater, new Fn(std::move(fn)), dropLater);
}

// --------------------------------------------------------------- pieces
GtkWidget* icon(const char* name, int size)
{
    GtkWidget* image = gtk_image_new_from_icon_name(iconName(name).c_str());
    gtk_image_set_pixel_size(GTK_IMAGE(image), size);
    return image;
}

void setIcon(GtkWidget* image, const char* name) { gtk_image_set_from_icon_name(GTK_IMAGE(image), iconName(name).c_str()); }

void addStyle(GtkWidget* widget, const char* style) { gtk_widget_add_css_class(widget, style); }

void setStyle(GtkWidget* widget, const char* style, bool on)
{
    if (on)
        gtk_widget_add_css_class(widget, style);
    else
        gtk_widget_remove_css_class(widget, style);
}

GtkWidget* iconButton(const char* name, const std::string& tooltip, Fn fn)
{
    GtkWidget* button = gtk_button_new();
    gtk_button_set_child(GTK_BUTTON(button), icon(name));
    addStyle(button, "flat");
    addStyle(button, "circular");
    addStyle(button, "jd-icon-button");
    gtk_widget_set_valign(button, GTK_ALIGN_CENTER);
    if (!tooltip.empty()) {
        gtk_widget_set_tooltip_text(button, tooltip.c_str());
        label(button, tooltip);
    }
    if (fn)
        on(button, "clicked", std::move(fn));
    return button;
}

GtkWidget* textButton(const std::string& text, Fn fn, const char* style)
{
    GtkWidget* button = gtk_button_new_with_label(text.c_str());
    if (style)
        addStyle(button, style);
    if (fn)
        on(button, "clicked", std::move(fn));
    return button;
}

GtkWidget* chip(const char* symbol, const std::string& text, Fn fn)
{
    GtkWidget* button = gtk_button_new();
    GtkWidget* inside = box(GTK_ORIENTATION_HORIZONTAL, 8);
    if (symbol)
        gtk_box_append(GTK_BOX(inside), icon(symbol, 18));
    gtk_box_append(GTK_BOX(inside), gtk_label_new(text.c_str()));
    gtk_button_set_child(GTK_BUTTON(button), inside);
    addStyle(button, "jd-chip");
    label(button, text);
    if (fn)
        on(button, "clicked", std::move(fn));
    return button;
}

GtkWidget* text(const std::string& s, const char* style)
{
    GtkWidget* l = gtk_label_new(s.c_str());
    gtk_label_set_wrap(GTK_LABEL(l), TRUE);
    gtk_label_set_wrap_mode(GTK_LABEL(l), PANGO_WRAP_WORD_CHAR);
    gtk_label_set_xalign(GTK_LABEL(l), 0);
    if (style)
        addStyle(l, style);
    return l;
}

GtkWidget* box(GtkOrientation orientation, int spacing, const std::vector<GtkWidget*>& children)
{
    GtkWidget* b = gtk_box_new(orientation, spacing);
    addAll(b, children);
    return b;
}

void addAll(GtkWidget* container, const std::vector<GtkWidget*>& children)
{
    for (GtkWidget* child : children) {
        if (!child)
            continue;
        if (GTK_IS_LIST_BOX(container))
            gtk_list_box_append(GTK_LIST_BOX(container), child);
        else
            gtk_box_append(GTK_BOX(container), child);
    }
}

void clear(GtkWidget* container)
{
    while (GtkWidget* child = gtk_widget_get_first_child(container)) {
        if (GTK_IS_LIST_BOX(container))
            gtk_list_box_remove(GTK_LIST_BOX(container), child);
        else
            gtk_box_remove(GTK_BOX(container), child);
    }
}

GtkWidget* note(const std::string& message, const char* symbol)
{
    GtkWidget* l = text(message);
    gtk_widget_set_hexpand(l, TRUE);
    GtkWidget* image = icon(symbol);
    gtk_widget_set_valign(image, GTK_ALIGN_START);
    GtkWidget* b = box(GTK_ORIENTATION_HORIZONTAL, 14, {image, l});
    addStyle(b, "jd-note");
    return b;
}

GtkWidget* empty(const std::string& message)
{
    GtkWidget* l = text(message, "jd-empty");
    gtk_label_set_xalign(GTK_LABEL(l), 0.5f);
    gtk_label_set_justify(GTK_LABEL(l), GTK_JUSTIFY_CENTER);
    return l;
}

void setEnabled(GtkWidget* widget, bool enabled, const std::string& why)
{
    gtk_widget_set_sensitive(widget, enabled);
    gtk_widget_set_tooltip_text(widget, enabled || why.empty() ? nullptr : why.c_str());
}

// ----------------------------------------------------------------- rows
GtkWidget* row(const RowSpec& spec)
{
    GtkWidget* r = adw_action_row_new();
    adw_preferences_row_set_use_markup(ADW_PREFERENCES_ROW(r), FALSE);
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(r), spec.title.c_str());
    adw_action_row_set_subtitle(ADW_ACTION_ROW(r), spec.summary.c_str());
    adw_action_row_set_subtitle_lines(ADW_ACTION_ROW(r), 0);
    adw_action_row_set_title_lines(ADW_ACTION_ROW(r), 0);
    if (spec.icon)
        adw_action_row_add_prefix(ADW_ACTION_ROW(r), icon(spec.icon));
    if (spec.end)
        adw_action_row_add_suffix(ADW_ACTION_ROW(r), spec.end);
    if (spec.arrow)
        adw_action_row_add_suffix(ADW_ACTION_ROW(r), icon("chevron_right", 20));
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(r), spec.onclick ? TRUE : FALSE);
    if (spec.onclick)
        on(r, "activated", spec.onclick);
    return r;
}

void setSummary(GtkWidget* r, const std::string& s) { adw_action_row_set_subtitle(ADW_ACTION_ROW(r), s.c_str()); }
void setTitle(GtkWidget* r, const std::string& s) { adw_preferences_row_set_title(ADW_PREFERENCES_ROW(r), s.c_str()); }

GtkWidget* switchRow(Store& store, const std::string& key, const std::string& title, const std::string& off, const std::string& on_)
{
    GtkWidget* r = adw_switch_row_new();
    adw_preferences_row_set_use_markup(ADW_PREFERENCES_ROW(r), FALSE);
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(r), title.c_str());
    adw_action_row_set_subtitle_lines(ADW_ACTION_ROW(r), 0);
    adw_action_row_set_title_lines(ADW_ACTION_ROW(r), 0);
    on(r, "notify::active", [r, &store, key] { store.set(key, (bool)adw_switch_row_get_active(ADW_SWITCH_ROW(r))); });
    return store.bind(r, {key}, [r, &store, key, off, on_] {
        const bool v = store.flag(key);
        adw_switch_row_set_active(ADW_SWITCH_ROW(r), v);
        adw_action_row_set_subtitle(ADW_ACTION_ROW(r), (v ? (on_.empty() ? off : on_) : off).c_str());
    });
}

namespace {

struct SliderState {
    GtkWidget* scale = nullptr;
    GtkAdjustment* adjustment = nullptr;
    std::function<void(double)> moved;
    bool setting = false, claimed = false;
    double startX = 0;
};

double valueAt(const SliderState* s, double x)
{
    // The knob does not reach the ends of the widget.
    const double pad = 12, width = gtk_widget_get_width(s->scale);
    double f = width > 2 * pad ? (x - pad) / (width - 2 * pad) : 0;
    f = std::clamp(f, 0.0, 1.0);
    if (gtk_widget_get_direction(s->scale) == GTK_TEXT_DIR_RTL)
        f = 1 - f;
    const double low = gtk_adjustment_get_lower(s->adjustment), high = gtk_adjustment_get_upper(s->adjustment);
    return low + f * (high - low);
}

} // namespace

// A GtkScale takes a touch the moment it lands, so a finger that starts on
// one while scrolling the page changes a setting. Here the scale only draws
// and takes the keyboard; the touch is ours, and it is a drag only once it
// moves sideways. A tap moves the knob there.
GtkWidget* slider(double min, double max, double value, std::function<void(double)> moved)
{
    auto* s = new SliderState;
    s->adjustment = gtk_adjustment_new(std::clamp(value, min, max), min, max, (max - min) / 100, (max - min) / 10, 0);
    s->scale = gtk_scale_new(GTK_ORIENTATION_HORIZONTAL, s->adjustment);
    s->moved = std::move(moved);
    gtk_scale_set_draw_value(GTK_SCALE(s->scale), FALSE);
    gtk_widget_set_hexpand(s->scale, TRUE);
    gtk_widget_set_can_target(s->scale, FALSE);

    GtkWidget* holder = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(holder, TRUE);
    gtk_box_append(GTK_BOX(holder), s->scale);
    addStyle(holder, "jd-slider");
    g_object_set_data_full(G_OBJECT(holder), "jd-slider", s, [](gpointer data) { delete static_cast<SliderState*>(data); });

    on(s->adjustment, "value-changed", [s] {
        if (!s->setting && s->moved)
            s->moved(gtk_adjustment_get_value(s->adjustment));
    });

    GtkGesture* drag = gtk_gesture_drag_new();
    gtk_widget_add_controller(holder, GTK_EVENT_CONTROLLER(drag));
    onPoint(drag, "drag-begin", [s](double x, double) {
        s->startX = x;
        s->claimed = false;
    });
    onPoint(drag, "drag-update", [s, drag](double dx, double dy) {
        if (!s->claimed) {
            if (std::abs(dy) > 10 && std::abs(dy) >= std::abs(dx)) {
                gtk_gesture_set_state(drag, GTK_EVENT_SEQUENCE_DENIED); // the page scrolls
                return;
            }
            if (std::abs(dx) < 8)
                return;
            s->claimed = true;
            gtk_gesture_set_state(drag, GTK_EVENT_SEQUENCE_CLAIMED);
            gtk_widget_grab_focus(s->scale);
        }
        gtk_adjustment_set_value(s->adjustment, valueAt(s, s->startX + dx));
    });
    onPoint(drag, "drag-end", [s](double dx, double dy) {
        if (!s->claimed && std::abs(dx) < 8 && std::abs(dy) < 8) {
            gtk_widget_grab_focus(s->scale);
            gtk_adjustment_set_value(s->adjustment, valueAt(s, s->startX));
        }
    });
    return holder;
}

void setSlider(GtkWidget* holder, double value)
{
    auto* s = static_cast<SliderState*>(g_object_get_data(G_OBJECT(holder), "jd-slider"));
    s->setting = true;
    gtk_adjustment_set_value(s->adjustment, value);
    s->setting = false;
}

GtkWidget* sliderRow(Store& store, const std::string& key, const SliderSpec& spec)
{
    const double step = spec.step > 0 ? spec.step : std::pow(10.0, -spec.digits), min = spec.min, max = spec.max;
    const double scale = std::pow(10.0, spec.digits);
    auto snap = [=](double v) { return std::clamp(std::round(std::round(v / step) * step * scale) / scale, min, max); };
    auto show = [spec](double v) { return spec.text ? spec.text(v) : fixed(v, spec.digits) + spec.unit; };
    auto plain = [spec](double v) { return fixed(v, spec.digits) + spec.unit; };

    GtkWidget* value = gtk_button_new();
    addStyle(value, "flat");
    addStyle(value, "jd-value");
    gtk_widget_set_valign(value, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(value, t("slider_dialog_title"));
    gtk_widget_set_direction(value, GTK_TEXT_DIR_LTR); // a number: the sign stays in front in right-to-left languages

    GtkWidget* s = slider(min, max, store.num(key), [&store, key, snap](double v) { store.set(key, snap(v)); });
    auto* state = static_cast<SliderState*>(g_object_get_data(G_OBJECT(s), "jd-slider"));
    // The keys move by a hundredth of the range, at least one step.
    const double stride = std::max(step, std::round((max - min) / 100 / step) * step);
    gtk_adjustment_set_step_increment(state->adjustment, stride);
    gtk_adjustment_set_page_increment(state->adjustment, stride * 10);
    label(state->scale, spec.title);

    GtkWidget* title = text(spec.title, "jd-slider-title");
    GtkWidget* line = box(GTK_ORIENTATION_HORIZONTAL, 4, {s, value});
    GtkWidget* content = box(GTK_ORIENTATION_VERTICAL, 0, {title, line});
    addStyle(content, "jd-slider-row");
    GtkWidget* r = gtk_list_box_row_new();
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(r), FALSE);
    gtk_widget_set_focusable(r, FALSE);
    gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(r), content);

    const std::string name = spec.title;
    on(value, "clicked", [&store, key, name, min, max, snap, plain] {
        PromptSpec p;
        p.hint = plain(min) + " … " + plain(max);
        p.check = [min, max](const std::string& typed) {
            double v = 0;
            return typedNumber(typed, v) && v >= min && v <= max ? std::string() : std::string(t("slider_dialog_format_error"));
        };
        prompt(name, number(store.num(key), 6), p, [&store, key, snap](const std::string& typed) {
            double v = 0;
            if (typedNumber(typed, v))
                store.set(key, snap(v));
        });
    });
    return store.bind(r, {key}, [&store, key, s, value, show, min, max] {
        const double v = std::clamp(store.num(key), min, max);
        setSlider(s, v);
        gtk_button_set_label(GTK_BUTTON(value), show(v).c_str());
    });
}

GtkWidget* listRow(Store& store, const std::string& key, const std::string& title, std::function<Options()> options)
{
    GtkWidget* r = row({title, " "});
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(r), TRUE);
    on(r, "activated", [&store, key, title, options] {
        choose(title, options(), store.get(key), [&store, key](const std::string& v) { store.set(key, v); });
    });
    return store.bind(r, {key}, [&store, key, r, options] {
        std::string shown = store.get(key);
        for (const auto& o : options())
            if (o.first == store.get(key))
                shown = o.second.substr(0, o.second.find('\n')); // an option may carry a second line of detail
        setSummary(r, shown);
    });
}

GtkWidget* rows(const std::vector<GtkWidget*>& children)
{
    GtkWidget* list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(list), GTK_SELECTION_NONE);
    addStyle(list, "jd-rows");
    for (GtkWidget* child : children) {
        if (!child)
            continue;
        gtk_list_box_append(GTK_LIST_BOX(list), child);
        if (!GTK_IS_LIST_BOX_ROW(child)) {
            GtkWidget* wrapper = gtk_widget_get_parent(child);
            gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(wrapper), FALSE);
            gtk_widget_set_focusable(wrapper, FALSE);
        }
    }
    return list;
}

GtkWidget* section(const std::string& title, const std::vector<GtkWidget*>& children)
{
    GtkWidget* list = rows(children);
    gtk_widget_remove_css_class(list, "jd-rows");
    addStyle(list, "boxed-list");
    GtkWidget* b = box(GTK_ORIENTATION_VERTICAL, 6);
    if (!title.empty())
        gtk_box_append(GTK_BOX(b), text(title, "jd-section"));
    gtk_box_append(GTK_BOX(b), list);
    return b;
}

GtkWidget* card(const CardSpec& spec)
{
    GtkWidget* c = box(GTK_ORIENTATION_VERTICAL, 0);
    addStyle(c, "card");
    addStyle(c, "jd-card");
    gtk_widget_set_overflow(c, GTK_OVERFLOW_HIDDEN);

    GtkWidget* title = text(spec.title, "jd-card-title");
    gtk_widget_set_hexpand(title, TRUE);
    GtkWidget* head = box(GTK_ORIENTATION_HORIZONTAL, 14);
    addStyle(head, "jd-head");
    if (spec.icon) {
        GtkWidget* symbol = icon(spec.icon);
        addStyle(symbol, "jd-card-icon");
        gtk_box_append(GTK_BOX(head), symbol);
        g_object_set_data(G_OBJECT(c), "jd-icon", symbol);
    }
    gtk_box_append(GTK_BOX(head), title);
    gtk_box_append(GTK_BOX(c), head);
    GtkWidget* body = rows(spec.body);
    g_object_set_data_full(G_OBJECT(c),"effect-title",g_utf8_casefold(spec.title.c_str(),-1),g_free);
    auto* mini=text("", "caption");
    gtk_label_set_ellipsize(GTK_LABEL(mini),PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_max_width_chars(GTK_LABEL(mini),14);
    gtk_box_append(GTK_BOX(head),mini);
    const std::string effect=spec.enable ? spec.enable : (spec.title==t("x_studio_speaker")?"layout":"");
    auto compact=[effect,mini,body] {
        const bool small=prefs().flag("studio_compact");
        gtk_widget_set_visible(body,!small);
        gtk_widget_set_visible(mini,small);
        if (small) gtk_label_set_text(GTK_LABEL(mini),studio::summary(effect).c_str());
    };
    prefs().bind(c,{"studio_compact"},compact);
    dsp().bind(c,{},compact);

    if (!spec.enable) {
        addStyle(head, "quiet");
        gtk_box_append(GTK_BOX(c), body);
        return c;
    }
    const std::string key = spec.enable;
    GtkWidget* toggle = gtk_switch_new();
    gtk_widget_set_valign(toggle, GTK_ALIGN_CENTER);
    gtk_widget_set_can_target(toggle, FALSE); // the whole header is the switch
    label(toggle, spec.title);
    gtk_box_append(GTK_BOX(head), toggle);
    GtkWidget* revealer = gtk_revealer_new();
    gtk_revealer_set_child(GTK_REVEALER(revealer), body);
    gtk_revealer_set_transition_duration(GTK_REVEALER(revealer), 180);
    gtk_box_append(GTK_BOX(c), revealer);

    onTap(head, [toggle] { gtk_switch_set_active(GTK_SWITCH(toggle), !gtk_switch_get_active(GTK_SWITCH(toggle))); });
    on(toggle, "notify::active", [toggle, key] { dsp().set(key, (bool)gtk_switch_get_active(GTK_SWITCH(toggle))); });
    return dsp().bind(c, {key}, [c, toggle, revealer, key] {
        const bool v = dsp().flag(key);
        gtk_switch_set_active(GTK_SWITCH(toggle), v);
        gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), v);
        setStyle(c, "on", v);
    });
}

// ---------------------------------------------------------------- pages
GtkWidget* column(const std::vector<GtkWidget*>& children)
{
    GtkWidget* b = box(GTK_ORIENTATION_VERTICAL, 14, children);
    addStyle(b, "jd-column");
    return b;
}

namespace {

struct PageState {
    Fn onclose;
    std::function<void(std::function<void(bool)>)> ask;
};

void popped(AdwNavigationView*, AdwNavigationPage* page, gpointer)
{
    auto* state = static_cast<PageState*>(g_object_get_data(G_OBJECT(page), "jd-page"));
    if (!state || !state->onclose)
        return;
    const Fn closed = std::move(state->onclose);
    state->onclose = nullptr;
    closed();
}

void leave(AdwNavigationPage* page)
{
    adw_navigation_page_set_can_pop(page, TRUE);
    if (navigation() && adw_navigation_view_get_visible_page(navigation()) == page)
        adw_navigation_view_pop(navigation());
}

} // namespace

AdwNavigationPage* openPage(const std::string& title, GtkWidget* content, PageSpec spec)
{
    if (!navigation())
        return nullptr;
    GtkWidget* view = adw_toolbar_view_new();
    GtkWidget* bar = headerBar();
    for (auto it = spec.actions.rbegin(); it != spec.actions.rend(); ++it)
        if (*it)
            adw_header_bar_pack_end(ADW_HEADER_BAR(bar), *it);
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(view), bar);

    if (spec.fill) {
        adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(view), content);
    } else {
        GtkWidget* clamp = adw_clamp_new();
        adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 640);
        adw_clamp_set_child(ADW_CLAMP(clamp), content);
        GtkWidget* scroll = gtk_scrolled_window_new();
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), clamp);
        adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(view), scroll);
    }

    AdwNavigationPage* page = adw_navigation_page_new(view, title.c_str());
    auto* state = new PageState{spec.onclose, spec.ask};
    g_object_set_data_full(G_OBJECT(page), "jd-page", state, [](gpointer data) { delete static_cast<PageState*>(data); });
    if (spec.ask) {
        // Leaving has to be asked first: the back button is ours.
        adw_navigation_page_set_can_pop(page, FALSE);
        GtkWidget* back = iconButton("arrow_back", t("x_back"), [page, state] {
            state->ask([page](bool go) {
                if (go)
                    leave(page);
            });
        });
        adw_header_bar_pack_start(ADW_HEADER_BAR(bar), back);
    }
    if (!g_object_get_data(G_OBJECT(navigation()), "jd-popped")) {
        g_object_set_data(G_OBJECT(navigation()), "jd-popped", GINT_TO_POINTER(1));
        g_signal_connect(navigation(), "popped", G_CALLBACK(popped), nullptr);
    }
    adw_navigation_view_push(navigation(), page);
    // A page that opens with the focus on a text field raises the keyboard
    // of the phone over it before anything was asked.
    GtkWidget* focus = window() ? gtk_window_get_focus(window()) : nullptr;
    if (focus && (GTK_IS_EDITABLE(focus) || GTK_IS_TEXT(focus) || GTK_IS_TEXT_VIEW(focus)))
        gtk_window_set_focus(window(), nullptr);
    return page;
}

void closePage(AdwNavigationPage* page)
{
    if (page)
        leave(page);
}

void setPageTitle(AdwNavigationPage* page, const std::string& title)
{
    if (page)
        adw_navigation_page_set_title(page, title.c_str());
}

// -------------------------------------------------------------- dialogs
void toast(const std::string& message)
{
    if (!toasts())
        return;
    AdwToast* toast = adw_toast_new(message.c_str());
    adw_toast_set_use_markup(toast, FALSE);
    adw_toast_set_timeout(toast, 3);
    adw_toast_overlay_add_toast(toasts(), toast);
}

void ask(const std::string& title, const std::string& body, const std::vector<Answer>& answers, std::function<void(const std::string&)> done)
{
    if (!window())
        return;
    AdwDialog* dialog = adw_alert_dialog_new(title.c_str(), body.empty() ? nullptr : body.c_str());
    auto* alert = ADW_ALERT_DIALOG(dialog);
    for (const Answer& a : answers) {
        adw_alert_dialog_add_response(alert, a.id.c_str(), a.label.c_str());
        if (a.look == 1) {
            adw_alert_dialog_set_response_appearance(alert, a.id.c_str(), ADW_RESPONSE_SUGGESTED);
            adw_alert_dialog_set_default_response(alert, a.id.c_str());
        } else if (a.look == 2) {
            adw_alert_dialog_set_response_appearance(alert, a.id.c_str(), ADW_RESPONSE_DESTRUCTIVE);
        }
    }
    adw_alert_dialog_set_close_response(alert, "");
    onText(dialog, "response", [done](const char* id) {
        if (done)
            done(id);
    });
    adw_dialog_present(dialog, GTK_WIDGET(window()));
}

void inform(const std::string& title, const std::string& body) { ask(title, body, {{"ok", t("x_ok"), 0}}, {}); }

void confirm(const std::string& title, const std::string& body, Fn yes, const std::string& action, bool destructive)
{
    ask(title, body, {{"cancel", t("x_cancel"), 0}, {"yes", action.empty() ? std::string(t("x_ok")) : action, destructive ? 2 : 1}},
        [yes](const std::string& id) {
            if (id == "yes")
                yes();
        });
}

void prompt(const std::string& title, const std::string& value, const PromptSpec& spec, std::function<void(const std::string&)> done)
{
    if (!window())
        return;
    AdwDialog* dialog = adw_alert_dialog_new(title.c_str(), nullptr);
    auto* alert = ADW_ALERT_DIALOG(dialog);
    adw_alert_dialog_add_response(alert, "cancel", t("x_cancel"));
    adw_alert_dialog_add_response(alert, "ok", t("x_ok"));
    adw_alert_dialog_set_response_appearance(alert, "ok", ADW_RESPONSE_SUGGESTED);
    adw_alert_dialog_set_default_response(alert, "ok");
    adw_alert_dialog_set_close_response(alert, "cancel");

    GtkWidget* complaint = text("", "jd-complaint");
    GtkWidget* input = nullptr;
    GtkTextBuffer* buffer = nullptr;
    GtkWidget* field = nullptr;
    if (spec.multiline) {
        input = gtk_text_view_new();
        buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(input));
        gtk_text_buffer_set_text(buffer, value.c_str(), -1);
        gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(input), GTK_WRAP_WORD_CHAR);
        gtk_text_view_set_monospace(GTK_TEXT_VIEW(input), TRUE);
        addStyle(input, "jd-text-area");
        field = gtk_scrolled_window_new();
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(field), input);
        gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(field), 160);
        gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(field), 280);
        gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(field), TRUE);
        addStyle(field, "card");
    } else {
        input = field = gtk_entry_new();
        gtk_editable_set_text(GTK_EDITABLE(input), value.c_str());
        gtk_entry_set_activates_default(GTK_ENTRY(input), TRUE);
        gtk_entry_set_placeholder_text(GTK_ENTRY(input), spec.hint.c_str());
    }
    GtkWidget* content = box(GTK_ORIENTATION_VERTICAL, 6, {field});
    if (!spec.hint.empty() && (spec.multiline || !value.empty()))
        gtk_box_append(GTK_BOX(content), text(spec.hint, "jd-hint"));
    gtk_box_append(GTK_BOX(content), complaint);
    adw_alert_dialog_set_extra_child(alert, content);

    auto read = [input, buffer]() -> std::string {
        if (!buffer)
            return gtk_editable_get_text(GTK_EDITABLE(input));
        GtkTextIter a, b;
        gtk_text_buffer_get_bounds(buffer, &a, &b);
        gchar* s = gtk_text_buffer_get_text(buffer, &a, &b, FALSE);
        std::string out = s;
        g_free(s);
        return out;
    };
    auto check = spec.check;
    auto validate = [alert, complaint, read, check] {
        const std::string problem = check ? check(read()) : std::string();
        adw_alert_dialog_set_response_enabled(alert, "ok", problem.empty());
        gtk_label_set_text(GTK_LABEL(complaint), problem.c_str());
        gtk_widget_set_visible(complaint, !problem.empty());
    };
    on(buffer ? (gpointer)buffer : (gpointer)input, "changed", validate);
    validate();
    onText(dialog, "response", [done, read](const char* id) {
        if (std::string(id) == "ok" && done)
            done(read());
    });
    adw_dialog_present(dialog, GTK_WIDGET(window()));
    gtk_widget_grab_focus(input);
    if (!buffer)
        gtk_editable_select_region(GTK_EDITABLE(input), 0, -1);
}

AdwDialog* sheet(const std::string& title, GtkWidget* content, const std::vector<GtkWidget*>& buttons, Fn closed)
{
    if (!window())
        return nullptr;
    AdwDialog* dialog = adw_dialog_new();
    adw_dialog_set_title(dialog, title.c_str());
    GtkWidget* view = adw_toolbar_view_new();
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(view), adw_header_bar_new());
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(view), content);
    if (!buttons.empty()) {
        GtkWidget* bar = box(GTK_ORIENTATION_HORIZONTAL, 8);
        addStyle(bar, "jd-buttons");
        gtk_widget_set_halign(bar, GTK_ALIGN_END);
        addAll(bar, buttons);
        adw_toolbar_view_add_bottom_bar(ADW_TOOLBAR_VIEW(view), bar);
    }
    adw_dialog_set_child(dialog, view);
    adw_dialog_set_content_width(dialog, 480);
    if (closed)
        on(dialog, "closed", std::move(closed));
    adw_dialog_present(dialog, GTK_WIDGET(window()));
    return dialog;
}

namespace {

GtkWidget* scrolledList(GtkWidget* list)
{
    GtkWidget* scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroll), TRUE);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroll), 460);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), list);
    return scroll;
}

} // namespace

void choose(const std::string& title, const Options& options, const std::string& current, std::function<void(const std::string&)> done)
{
    if (!window())
        return;
    GtkWidget* list = rows({});
    auto dialog = std::make_shared<AdwDialog*>(nullptr);
    for (const auto& o : options) {
        GtkWidget* mark = gtk_check_button_new();
        gtk_check_button_set_active(GTK_CHECK_BUTTON(mark), o.first == current);
        gtk_widget_set_can_target(mark, FALSE);
        gtk_widget_set_can_focus(mark, FALSE);
        addStyle(mark, "selection-mode");
        const size_t cut = o.second.find('\n');
        GtkWidget* r = row({o.second.substr(0, cut), cut == std::string::npos ? std::string() : o.second.substr(cut + 1)});
        adw_action_row_add_prefix(ADW_ACTION_ROW(r), mark);
        gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(r), TRUE);
        const std::string value = o.first;
        on(r, "activated", [dialog, done, value] {
            if (*dialog)
                adw_dialog_close(*dialog);
            if (done)
                done(value);
        });
        gtk_list_box_append(GTK_LIST_BOX(list), r);
    }
    *dialog = sheet(title, scrolledList(list), {});
}

void chooseMany(const std::string& title, const Options& options, const std::string& action,
                std::function<void(const std::vector<std::string>&)> done)
{
    if (!window())
        return;
    AdwDialog* dialog = adw_alert_dialog_new(title.c_str(), nullptr);
    auto* alert = ADW_ALERT_DIALOG(dialog);
    adw_alert_dialog_add_response(alert, "cancel", t("x_cancel"));
    adw_alert_dialog_add_response(alert, "ok", action.c_str());
    adw_alert_dialog_set_response_appearance(alert, "ok", ADW_RESPONSE_SUGGESTED);
    adw_alert_dialog_set_close_response(alert, "cancel");
    auto chosen = std::make_shared<std::vector<std::string>>();
    std::vector<GtkWidget*> items;
    for (const auto& o : options) {
        GtkWidget* r = adw_switch_row_new();
        adw_preferences_row_set_use_markup(ADW_PREFERENCES_ROW(r), FALSE);
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(r), o.second.c_str());
        const std::string value = o.first;
        on(r, "notify::active", [r, chosen, value] {
            chosen->erase(std::remove(chosen->begin(), chosen->end(), value), chosen->end());
            if (adw_switch_row_get_active(ADW_SWITCH_ROW(r)))
                chosen->push_back(value);
        });
        items.push_back(r);
    }
    GtkWidget* list = rows(items);
    gtk_widget_remove_css_class(list, "jd-rows");
    addStyle(list, "boxed-list");
    adw_alert_dialog_set_extra_child(alert, scrolledList(list));
    onText(dialog, "response", [done, chosen](const char* id) {
        if (std::string(id) == "ok" && done)
            done(*chosen);
    });
    adw_dialog_present(dialog, GTK_WIDGET(window()));
}

namespace {

void anchorGone(GtkWidget*, gpointer data)
{
    auto* popover = static_cast<GtkWidget*>(data);
    if (gtk_widget_get_parent(popover))
        gtk_widget_unparent(popover);
}

} // namespace

void menu(GtkWidget* anchor, const std::vector<MenuItem>& items)
{
    GtkWidget* popover = gtk_popover_new();
    GtkWidget* list = box(GTK_ORIENTATION_VERTICAL, 0);
    for (const MenuItem& item : items) {
        GtkWidget* inside = box(GTK_ORIENTATION_HORIZONTAL, 12);
        if (item.icon)
            gtk_box_append(GTK_BOX(inside), icon(item.icon, 20));
        gtk_box_append(GTK_BOX(inside), gtk_label_new(item.label.c_str()));
        GtkWidget* button = gtk_button_new();
        gtk_button_set_child(GTK_BUTTON(button), inside);
        addStyle(button, "flat");
        addStyle(button, "jd-menu-item");
        label(button, item.label);
        Fn run = item.run;
        on(button, "clicked", [popover, run] {
            gtk_popover_popdown(GTK_POPOVER(popover));
            if (run)
                later(run);
        });
        gtk_box_append(GTK_BOX(list), button);
    }
    gtk_popover_set_child(GTK_POPOVER(popover), list);
    addStyle(popover, "menu");
    gtk_widget_set_parent(popover, anchor);
    on(popover, "closed", [popover] { later([popover] { gtk_widget_unparent(popover); }); });
    // Removed with its anchor if that goes first.
    g_object_ref(popover);
    g_signal_connect_data(anchor, "destroy", G_CALLBACK(anchorGone), popover, [](gpointer data, GClosure*) { g_object_unref(data); },
                          GConnectFlags(0));
    gtk_popover_popup(GTK_POPOVER(popover));
}

// ---------------------------------------------------------------- files
namespace {

using PathsFn = std::function<void(const std::vector<std::string>&)>;

void filesChosen(GObject* source, GAsyncResult* result, gpointer data)
{
    std::unique_ptr<PathsFn> done(static_cast<PathsFn*>(data));
    GListModel* files = gtk_file_dialog_open_multiple_finish(GTK_FILE_DIALOG(source), result, nullptr);
    if (!files)
        return;
    std::vector<std::string> out;
    for (guint i = 0; i < g_list_model_get_n_items(files); i++) {
        GFile* file = G_FILE(g_list_model_get_item(files, i));
        if (gchar* path = g_file_get_path(file)) {
            out.push_back(path);
            g_free(path);
        }
        g_object_unref(file);
    }
    g_object_unref(files);
    if (!out.empty())
        (*done)(out);
}

void fileChosen(GObject* source, GAsyncResult* result, gpointer data)
{
    std::unique_ptr<PathsFn> done(static_cast<PathsFn*>(data));
    GFile* file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(source), result, nullptr);
    if (!file)
        return;
    if (gchar* path = g_file_get_path(file)) {
        (*done)({path});
        g_free(path);
    }
    g_object_unref(file);
}

struct Saving {
    std::string data;
    std::function<void(bool)> done;
};

void saveChosen(GObject* source, GAsyncResult* result, gpointer data)
{
    std::unique_ptr<Saving> saving(static_cast<Saving*>(data));
    GFile* file = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(source), result, nullptr);
    if (!file)
        return;
    GError* error = nullptr;
    const bool ok = g_file_replace_contents(file, saving->data.data(), saving->data.size(), nullptr, FALSE,
                                            G_FILE_CREATE_REPLACE_DESTINATION, nullptr, nullptr, &error);
    if (!ok && error)
        inform(t("x_failed"), error->message); // too long for a toast
    g_clear_error(&error);
    g_object_unref(file);
    if (saving->done)
        saving->done(ok);
}

} // namespace

void openFiles(const std::string& title, const std::vector<std::string>& extensions, bool several, PathsFn done)
{
    if (!window())
        return;
    GtkFileDialog* dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, title.c_str());
    gtk_file_dialog_set_modal(dialog, TRUE);
    if (!extensions.empty()) {
        GtkFileFilter* filter = gtk_file_filter_new();
        std::string name;
        for (const std::string& e : extensions) {
            gtk_file_filter_add_suffix(filter, e.c_str() + (e[0] == '.' ? 1 : 0));
            name += (name.empty() ? "*" : ", *") + e;
        }
        gtk_file_filter_set_name(filter, name.c_str());
        GListStore* filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
        g_list_store_append(filters, filter);
        gtk_file_dialog_set_filters(dialog, G_LIST_MODEL(filters));
        gtk_file_dialog_set_default_filter(dialog, filter);
        g_object_unref(filters);
        g_object_unref(filter);
    }
    if (several)
        gtk_file_dialog_open_multiple(dialog, window(), nullptr, filesChosen, new PathsFn(std::move(done)));
    else
        gtk_file_dialog_open(dialog, window(), nullptr, fileChosen, new PathsFn(std::move(done)));
    g_object_unref(dialog);
}

void saveFile(const std::string& name, const std::string& data, std::function<void(bool)> done)
{
    if (!window())
        return;
    GtkFileDialog* dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_initial_name(dialog, name.c_str());
    gtk_file_dialog_set_modal(dialog, TRUE);
    gtk_file_dialog_save(dialog, window(), nullptr, saveChosen, new Saving{data, std::move(done)});
    g_object_unref(dialog);
}

void openFolder(const std::string& path)
{
    GFile* file = g_file_new_for_path(path.c_str());
    GtkFileLauncher* launcher = gtk_file_launcher_new(file);
    gtk_file_launcher_launch(launcher, window(), nullptr, nullptr, nullptr);
    g_object_unref(launcher);
    g_object_unref(file);
}

void openLink(const std::string& address)
{
    GtkUriLauncher* launcher = gtk_uri_launcher_new(address.c_str());
    gtk_uri_launcher_launch(launcher, window(), nullptr, nullptr, nullptr);
    g_object_unref(launcher);
}

} // namespace ui
