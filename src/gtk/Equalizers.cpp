// The screens of the graphic and parametric equalizers and the AutoEq search.
#include "Curves.h"
#include "Ui.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace ui {

namespace {

const int kTouch = 44; // px, the least a finger needs
const size_t kShortList = 5;
const int kListHeight = 310; // a bit more than the short list
const char* const kTypes[] = {"peq_filter_type_peaking", "peq_filter_type_low_shelf", "peq_filter_type_high_shelf"};

GtkWidget* tall(GtkWidget* widget)
{
    gtk_widget_set_size_request(widget, -1, kTouch);
    return widget;
}

// -------------------------------------------------------- number fields
using Step = std::function<double(double, int)>;

double byFrequency(double v, int d) { return std::round(v * (d > 0 ? 1.03 : 1 / 1.03) + (v < 40 ? d : 0)); }
Step bySteps(double step)
{
    return [step](double v, int d) { return v + d * step; };
}

struct FieldSpec {
    std::string label;
    const char* unit = "";
    double min = 0, max = 1;
    int digits = 2;
    std::string error; // what to say outside of the range
    Step step;
    std::function<void(double)> changed; // only with good values
};

// A number with - and + buttons. It lives as long as the closures of its widgets.
struct Field {
    FieldSpec spec;
    GtkWidget* widget = nullptr;
    GtkWidget* entry = nullptr;
    GtkWidget* complaint = nullptr;
    double last = 0;
    bool writing = false;

    bool read(double& v) const { return typedNumber(gtk_editable_get_text(GTK_EDITABLE(entry)), v) && v >= spec.min && v <= spec.max; }

    // Shows the complaint, or tells the value when it is good.
    bool check()
    {
        double v = 0;
        const bool good = read(v);
        setStyle(entry, "error", !good);
        gtk_widget_set_visible(complaint, !good);
        if (good) {
            last = v;
            spec.changed(v);
        }
        return good;
    }

    void write(double v)
    {
        // Replacing the text passes through an empty field: not a mistake of
        // the person.
        writing = true;
        gtk_editable_set_text(GTK_EDITABLE(entry), number(v, spec.digits).c_str());
        writing = false;
    }

    void move(int d)
    {
        double v = 0;
        if (!read(v))
            v = last;
        write(std::clamp(spec.step(v, d), spec.min, spec.max));
        check();
    }

    // The value changed somewhere else.
    void show(double v)
    {
        double shown = 0;
        last = v;
        // What is being typed may have more digits than the setting keeps.
        if (read(shown) && std::abs(shown - v) < 1e-5)
            return;
        write(v);
        setStyle(entry, "error", false);
        gtk_widget_set_visible(complaint, FALSE);
    }
};

std::shared_ptr<Field> numberField(FieldSpec spec, double value)
{
    auto f = std::make_shared<Field>();
    f->spec = std::move(spec);
    f->last = value;
    f->entry = tall(gtk_entry_new());
    gtk_entry_set_input_purpose(GTK_ENTRY(f->entry), GTK_INPUT_PURPOSE_NUMBER);
    gtk_editable_set_width_chars(GTK_EDITABLE(f->entry), 6);
    gtk_editable_set_alignment(GTK_EDITABLE(f->entry), 0.5f);
    gtk_widget_set_hexpand(f->entry, TRUE);
    gtk_accessible_update_property(GTK_ACCESSIBLE(f->entry), GTK_ACCESSIBLE_PROPERTY_LABEL, f->spec.label.c_str(), -1);
    f->complaint = text(f->spec.error, "jd-complaint");
    gtk_widget_set_visible(f->complaint, FALSE);
    f->write(value);

    // The entry owns these closures, so they may not own the entry's page.
    on(f->entry, "changed", [f] {
        if (!f->writing)
            f->check();
    });
    onKey(f->entry, [f](guint key, GdkModifierType) {
        if (key != GDK_KEY_Up && key != GDK_KEY_Down)
            return false;
        f->move(key == GDK_KEY_Up ? 1 : -1);
        return true;
    });
    GtkWidget* line = box(GTK_ORIENTATION_HORIZONTAL, 6,
                          {iconButton("remove", t("number_box_decrement"), [f] { f->move(-1); }), f->entry,
                           iconButton("add", t("number_box_increment"), [f] { f->move(1); })});
    const std::string unit = f->spec.unit;
    f->widget = box(GTK_ORIENTATION_VERTICAL, 2, {text(f->spec.label + (unit.empty() ? "" : " (" + unit + ")")), line, f->complaint});
    addStyle(f->widget, "jd-field");
    return f;
}

// -------------------------------------------------------------- editors
// Both editors work the same way: a list, an editor of one item, a preview.
struct Names {
    const char *title, *preview, *list, *editor, *empty, *remove, *cancel, *done, *leaveTitle, *leave;
};

template <class Item>
class Editor {
public:
    using Self = Editor<Item>;
    virtual ~Editor() = default;

protected:
    Editor(const Names& names, const char* key, Surface* surface) : names_(names), key_(key), surface_(surface) {}

    virtual std::vector<Item> parse(const std::string& s) const = 0;
    virtual std::string format(const std::vector<Item>& items) const = 0;
    virtual void draw() = 0;
    virtual GtkWidget* describe(const Item& item) const = 0;
    // The fields of the item being edited: they go in fields_ and in `into`.
    virtual void buildFields(GtkWidget* into) = 0;

    std::shared_ptr<Field> addField(GtkWidget* into, FieldSpec spec, double value)
    {
        auto f = numberField(std::move(spec), value);
        fields_.push_back(f);
        gtk_box_append(GTK_BOX(into), f->widget);
        return f;
    }

    // For answers that arrive later: dropped when the page is gone.
    Fn alive(Fn fn) const
    {
        std::weak_ptr<bool> open = open_;
        return [open, fn] {
            if (!open.expired())
                fn();
        };
    }
    template <class T>
    std::function<void(T)> aliveWith(std::function<void(T)> fn) const
    {
        std::weak_ptr<bool> open = open_;
        return [open, fn](T v) {
            if (!open.expired())
                fn(v);
        };
    }

    // Opens the page, which owns this object from now on.
    void open(const std::vector<GtkWidget*>& chips, GtkWidget* extra)
    {
        saved_ = dsp().get(key_);
        items_ = parse(saved_);

        for (GtkWidget* c : chips)
            tall(c);
        GtkWidget* actions = gtk_scrolled_window_new();
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(actions), GTK_POLICY_EXTERNAL, GTK_POLICY_NEVER);
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(actions), box(GTK_ORIENTATION_HORIZONTAL, 8, chips));

        card_ = newCard();
        GtkWidget* preview = newCard();
        addAll(preview, {head(names_.preview), surface_->widget()});

        GtkWidget* content = column({actions, preview, extra, card_});
        g_object_set_data_full(G_OBJECT(content), "jd-editor", this, [](gpointer data) { delete static_cast<Self*>(data); });
        on(content, "destroy", [this] { open_.reset(); });

        // Another profile may be loaded behind the page, when the output
        // changes: writing the old items over it would lose it.
        dsp().bind(content, {key_}, [this] {
            if (dsp().get(key_) == saved_)
                return;
            saved_ = dsp().get(key_);
            items_ = parse(saved_);
            editing_ = -1;
            showList();
            draw();
        });
        showList();
        draw();

        PageSpec page;
        page.ask = [this](std::function<void(bool)> reply) {
            if (editing_ < 0 || finish()) {
                reply(true);
                return;
            }
            confirm(t(names_.leaveTitle), t(names_.leave), alive([this, reply] {
                discard();
                reply(true);
            }), t(names_.cancel), true);
        };
        openPage(t(names_.title), content, page);
    }

    void replace(std::vector<Item> items)
    {
        items_ = std::move(items);
        editing_ = -1;
        store();
        showList();
        draw();
    }

    void add(const Item& item)
    {
        if (editing_ >= 0 && !finish())
            return;
        items_.push_back(item);
        const int at = sort((int)items_.size() - 1);
        edit(at);
        fresh_ = true;
        draw();
    }

    static GtkWidget* newCard()
    {
        GtkWidget* c = box(GTK_ORIENTATION_VERTICAL, 0);
        addStyle(c, "card");
        addStyle(c, "jd-card");
        gtk_widget_set_overflow(c, GTK_OVERFLOW_HIDDEN);
        return c;
    }

    Item& current() { return items_[(size_t)editing_]; }

    Names names_;
    std::string key_, saved_;
    Surface* surface_;
    std::vector<Item> items_;
    std::vector<std::shared_ptr<Field>> fields_;
    int editing_ = -1;

private:
    static GtkWidget* head(const char* title, const std::vector<GtkWidget*>& end = {})
    {
        GtkWidget* label = text(t(title), "jd-card-title");
        gtk_widget_set_hexpand(label, TRUE);
        GtkWidget* h = box(GTK_ORIENTATION_HORIZONTAL, 0, {label});
        addAll(h, end);
        addStyle(h, "jd-head");
        if (end.empty()) // it would fade the buttons too
            addStyle(h, "quiet");
        return h;
    }

    // Orders by frequency and tells where the item `at` went.
    int sort(int at = -1)
    {
        std::vector<std::pair<Item, int>> all;
        for (size_t i = 0; i < items_.size(); i++)
            all.push_back({items_[i], (int)i});
        std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first.freq < b.first.freq; });
        int now = -1;
        for (size_t i = 0; i < all.size(); i++) {
            items_[i] = all[i].first;
            if (all[i].second == at)
                now = (int)i;
        }
        return now;
    }

    void store()
    {
        sort();
        saved_ = format(items_);
        dsp().set(key_, saved_);
    }

    // Keeps what was edited. False when some value is not good.
    bool finish()
    {
        bool good = true;
        for (const auto& f : fields_)
            good = f->check() && good;
        if (!good)
            return false;
        last_ = sort(editing_);
        editing_ = -1;
        store();
        draw();
        return true;
    }

    // Leaves the item as it was, or without it when it was new.
    void discard()
    {
        if (editing_ < 0)
            return;
        if (fresh_)
            items_.erase(items_.begin() + editing_);
        else
            current() = copy_;
        editing_ = -1;
        store();
    }

    static void picked(GtkListBox*, GtkListBoxRow* row, gpointer data)
    {
        auto* self = static_cast<Self*>(data);
        const int at = gtk_list_box_row_get_index(row);
        // Not now: the list is still using the row, and the editor replaces it.
        later(self->alive([self, at] {
            if (self->editing_ < 0 && at >= 0 && at < (int)self->items_.size())
                self->edit(at);
        }));
    }

    void keepPlace()
    {
        if (scroll_)
            place_ = gtk_adjustment_get_value(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll_)));
    }

    void showList()
    {
        // The place in the list survives deleting or editing an item.
        keepPlace();
        const double place = place_;
        scroll_ = nullptr;
        fields_.clear();
        clear(card_);
        gtk_box_append(GTK_BOX(card_), head(names_.list));
        if (items_.empty()) {
            gtk_box_append(GTK_BOX(card_), empty(t(names_.empty)));
            return;
        }
        GtkWidget* list = rows({});
        for (size_t i = 0; i < items_.size(); i++) {
            GtkWidget* what = describe(items_[i]);
            gtk_widget_set_hexpand(what, TRUE);
            gtk_widget_set_valign(what, GTK_ALIGN_CENTER);
            GtkWidget* line = box(GTK_ORIENTATION_HORIZONTAL, 4, {what, iconButton("delete", t(names_.remove), [this, i] {
                items_.erase(items_.begin() + (long)i);
                store();
                showList();
                draw();
            })});
            addStyle(line, "jd-node");
            gtk_list_box_append(GTK_LIST_BOX(list), line);
        }
        g_signal_connect(list, "row-activated", G_CALLBACK(picked), this);

        // A long list scrolls by itself, so the preview stays near. Inside a
        // page that scrolls it needs a height of its own.
        if (items_.size() <= kShortList) {
            gtk_box_append(GTK_BOX(card_), list);
            return;
        }
        scroll_ = gtk_scrolled_window_new();
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll_), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
        gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll_), kListHeight);
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll_), list);
        gtk_box_append(GTK_BOX(card_), scroll_);
        if (place > 0) {
            GtkWidget* scroll = scroll_;
            later(alive([this, scroll, place] { // once it has a size
                if (scroll_ == scroll)
                    gtk_adjustment_set_value(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll)), place);
            }), 60);
        }
    }

    void edit(int at)
    {
        keepPlace();
        scroll_ = nullptr;
        fields_.clear();
        clear(card_);
        editing_ = at;
        copy_ = current();
        fresh_ = false;

        auto go = [this](int d) {
            if (finish())
                edit(std::clamp(last_ + d, 0, (int)items_.size() - 1));
        };
        gtk_box_append(GTK_BOX(card_), head(names_.editor, {iconButton("keyboard_arrow_up", t("geq_previous_node"), [go] { go(-1); }),
                                                            iconButton("keyboard_arrow_down", t("geq_next_node"), [go] { go(1); })}));
        GtkWidget* inside = box(GTK_ORIENTATION_VERTICAL, 0);
        gtk_widget_set_margin_start(inside, 18);
        gtk_widget_set_margin_end(inside, 18);
        buildFields(inside);
        gtk_box_append(GTK_BOX(card_), inside);

        GtkWidget* buttons = box(GTK_ORIENTATION_HORIZONTAL, 8,
                                 {tall(textButton(t(names_.cancel), [this] {
                                      discard();
                                      showList();
                                      draw();
                                  }, "flat")),
                                  tall(textButton(t(names_.done), [this] {
                                      if (finish())
                                          showList();
                                  }, "suggested-action"))});
        addStyle(buttons, "jd-buttons");
        gtk_widget_set_halign(buttons, GTK_ALIGN_END);
        gtk_box_append(GTK_BOX(card_), buttons);
    }

    std::shared_ptr<bool> open_ = std::make_shared<bool>(true);
    GtkWidget* card_ = nullptr;
    GtkWidget* scroll_ = nullptr; // of the list, while it is shown
    double place_ = 0;
    Item copy_;
    bool fresh_ = false; // the item being edited was just added
    int last_ = 0;       // where the item just finished is
};

void searchGraphic(std::function<void(const std::vector<eq::Node>&)> done);

// ------------------------------------------------------ graphic equalizer
class GraphicEditor : public Editor<eq::Node> {
public:
    GraphicEditor()
        : Editor({"title_activity_geq", "geq_preview", "geq_node_list", "geq_node_editor", "geq_no_nodes_defined", "geq_delete_node",
                  "geq_cancel", "geq_done", "geq_discard_changes_title", "geq_discard_changes"},
                 "geq_nodes", graphicSurface(190))
    {
    }

    void start()
    {
        std::vector<GtkWidget*> chips = {
            chip("add", t("gep_add_node"), [this] { add({1000, 0}); }),
            chip("history", t("geq_reset"), [this] {
                confirm(t("geq_reset_confirm_title"), t("geq_reset_confirm"), alive([this] { replace({}); }), t("geq_reset"), true);
            }),
        };
        if (online())
            chips.push_back(chip("search", t("geq_autoeq"), [this] {
                searchGraphic(aliveWith<const std::vector<eq::Node>&>([this](const std::vector<eq::Node>& nodes) { replace(nodes); }));
            }));
        chips.push_back(chip("edit", t("geq_edit_as_string"), [this] {
            PromptSpec p;
            p.hint = t("geq_edit_hint");
            p.multiline = true;
            prompt(t("geq_edit_as_string"), eq::formatGraphic(items_), p,
                   aliveWith<const std::string&>([this](const std::string& s) { replace(parse(s)); }));
        }));
        open(chips, nullptr);
    }

protected:
    std::vector<eq::Node> parse(const std::string& s) const override
    {
        std::vector<eq::Node> nodes = eq::parseGraphic(s);
        for (eq::Node& n : nodes)
            n.freq = std::max(n.freq, 1.0); // the axis is logarithmic
        return nodes;
    }
    std::string format(const std::vector<eq::Node>& nodes) const override { return eq::formatGraphic(nodes); }
    void draw() override { showGraphic(surface_, items_); }

    GtkWidget* describe(const eq::Node& n) const override
    {
        GtkWidget* gain = text(fixed(n.gain, 2) + "dB");
        return box(GTK_ORIENTATION_HORIZONTAL, 8, {text(number(n.freq, 2) + "Hz", "f"), gain});
    }

    void buildFields(GtkWidget* into) override
    {
        addField(into, {t("geq_frequency"), "Hz", 1, 24000, 2, t("geq_frequeny_range"), byFrequency, [this](double v) {
            current().freq = v;
            draw();
        }}, current().freq);
        addField(into, {t("geq_gain"), "dB", -32, 32, 3, t("geq_gain_range"), bySteps(0.5), [this](double v) {
            current().gain = v;
            draw();
        }}, current().gain);
    }
};

// --------------------------------------------------- parametric equalizer
class ParametricEditor : public Editor<eq::Band> {
public:
    ParametricEditor()
        : Editor({"title_activity_peq", "peq_preview", "peq_band_list", "peq_band_editor", "peq_no_bands_defined", "peq_delete_band",
                  "peq_cancel", "peq_done", "peq_discard_changes_title", "peq_discard_changes"},
                 "peq_bands", parametricSurface(190))
    {
    }

    void start()
    {
        const std::vector<GtkWidget*> chips = {
            chip("add", t("peq_add_band"), [this] { add({1000, 0, 1.41, 0}); }),
            chip("download", t("peq_import"), [this] {
                openFiles(t("peq_import"), {".txt"}, false,
                          aliveWith<const std::vector<std::string>&>([this](const std::vector<std::string>& paths) { import(paths.front()); }));
            }),
            chip("launch", t("peq_export"), [this] {
                saveFile("BesselDSP PEQ.txt", eq::toApo(items_, preamp()), [](bool ok) {
                    if (ok)
                        toast(t("peq_export_success"));
                });
            }),
            chip("edit", t("peq_edit_as_string"), [this] {
                PromptSpec p;
                p.hint = t("peq_edit_hint");
                p.multiline = true;
                p.check = [](const std::string& s) {
                    const bool blank = s.find_first_not_of(" \t\r\n") == std::string::npos;
                    return blank || !eq::fromApo(s).bands.empty() || mentionsPreamp(s) ? std::string() : std::string(t("peq_import_error"));
                };
                prompt(t("peq_edit_as_string"), eq::toApo(items_, preamp()), p,
                       aliveWith<const std::string&>([this](const std::string& s) { take(eq::fromApo(s)); }));
            }),
            chip("history", t("peq_reset"), [this] {
                confirm(t("peq_reset_confirm_title"), t("peq_reset_confirm"), alive([this] { take({}); }), t("peq_reset"), true);
            }),
        };

        preamp_ = numberField({t("peq_preamp"), "dB", -30, 0, 3, t("peq_preamp_range"), bySteps(0.5),
                               [](double v) { dsp().set("peq_preamp", v); }}, preamp());
        gtk_widget_set_margin_start(preamp_->widget, 18);
        gtk_widget_set_margin_end(preamp_->widget, 18);
        GtkWidget* extra = newCard();
        gtk_box_append(GTK_BOX(extra), preamp_->widget);
        open(chips, extra);
        dsp().bind(extra, {"peq_preamp"}, [this] {
            preamp_->show(preamp());
            draw();
        });
    }

protected:
    std::vector<eq::Band> parse(const std::string& s) const override { return eq::parseParametric(s); }
    std::string format(const std::vector<eq::Band>& bands) const override { return eq::formatParametric(bands); }
    void draw() override { showParametric(surface_, items_, preamp()); }

    // Three numbers fill a phone from side to side: the type goes under them.
    GtkWidget* describe(const eq::Band& b) const override
    {
        GtkWidget* numbers = box(GTK_ORIENTATION_HORIZONTAL, 4,
                                 {text(number(b.freq, 2) + "Hz", "f"), text(fixed(b.gain, 2) + "dB", "f"), text("Q " + number(b.q, 3))});
        return box(GTK_ORIENTATION_VERTICAL, 0, {numbers, text(t(kTypes[std::clamp(b.type, 0, 2)]), "jd-hint")});
    }

    void buildFields(GtkWidget* into) override
    {
        addField(into, {t("peq_frequency"), "Hz", 20, 20000, 2, t("peq_frequency_range"), byFrequency, [this](double v) {
            current().freq = v;
            draw();
        }}, current().freq);
        addField(into, {t("peq_gain"), "dB", -30, 30, 3, t("peq_gain_range"), bySteps(0.5), [this](double v) {
            current().gain = v;
            draw();
        }}, current().gain);
        addField(into, {t("peq_q_factor"), "", 0.1, 30, 4, t("peq_q_range"), bySteps(0.1), [this](double v) {
            current().q = v;
            draw();
        }}, current().q);

        // The names are long in some languages: they take another line then.
        GtkWidget* kinds = gtk_flow_box_new();
        gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(kinds), GTK_SELECTION_NONE);
        gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(kinds), 3);
        gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(kinds), 6);
        gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(kinds), 6);
        GtkWidget* first = nullptr;
        for (int i = 0; i < 3; i++) {
            GtkWidget* c = tall(gtk_toggle_button_new_with_label(t(kTypes[i])));
            addStyle(c, "jd-chip");
            addStyle(c, "round");
            if (first)
                gtk_toggle_button_set_group(GTK_TOGGLE_BUTTON(c), GTK_TOGGLE_BUTTON(first));
            else
                first = c;
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(c), current().type == i);
            setStyle(c, "on", current().type == i);
            on(c, "toggled", [this, c, i] {
                const bool chosen = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(c));
                setStyle(c, "on", chosen);
                if (chosen && editing_ >= 0) {
                    current().type = i;
                    draw();
                }
            });
            gtk_flow_box_append(GTK_FLOW_BOX(kinds), c);
            gtk_widget_set_focusable(gtk_widget_get_parent(c), FALSE);
        }
        GtkWidget* field = box(GTK_ORIENTATION_VERTICAL, 4, {text(t("peq_filter_type")), kinds});
        addStyle(field, "jd-field");
        gtk_box_append(GTK_BOX(into), field);
    }

private:
    static double preamp() { return dsp().num("peq_preamp"); }

    static bool mentionsPreamp(const std::string& s)
    {
        gchar* lower = g_ascii_strdown(s.c_str(), -1);
        const bool found = std::string(lower).find("preamp") != std::string::npos;
        g_free(lower);
        return found;
    }

    void take(const eq::Apo& r)
    {
        replace(r.bands);
        dsp().set("peq_preamp", r.preamp);
        preamp_->show(r.preamp); // also when only what was typed was wrong
    }

    void import(const std::string& path)
    {
        gchar* data = nullptr;
        gsize size = 0;
        GError* error = nullptr;
        if (!g_file_get_contents(path.c_str(), &data, &size, &error)) {
            inform(t("peq_import"), error ? error->message : t("x_failed"));
            g_clear_error(&error);
            return;
        }
        std::string s(data, size);
        g_free(data);
        if (s.rfind("\xEF\xBB\xBF", 0) == 0) // the mark Windows editors put first
            s.erase(0, 3);
        const eq::Apo r = eq::fromApo(s);
        if (r.bands.empty() && !r.hasPreamp) {
            inform(t("peq_import"), t("peq_import_error"));
            return;
        }
        const auto report=tf("x_studio_apo",{std::to_string(r.bands.size()),std::to_string(r.converted),
            std::to_string(r.disabled),std::to_string(r.skipped),std::to_string(r.commands),app::formatNumber(r.preamp,2)});
        confirm(t("peq_import"),report,alive([this,r]{take(r);}),t("peq_import"));
    }

    std::shared_ptr<Field> preamp_;
};

// --------------------------------------------------------------- AutoEq
// The nodes of the graphic equalizer that AutoEq publishes for a headphone.
void searchGraphic(std::function<void(const std::vector<eq::Node>&)> done)
{
    searchHeadphones([done](const Headphone& headphone, std::function<void(bool, const std::string&)> finished) {
        download(autoeq::fileAddress(headphone, " GraphicEQ.txt"), [done, finished](const std::string& body, const std::string& error) {
            const std::vector<eq::Node> nodes = eq::parseGraphic(body);
            if (nodes.empty()) {
                finished(false, error);
                return;
            }
            done(nodes);
            finished(true, {});
        });
    });
}

} // namespace

// The page owns its editor (see Editor::open).
void openGraphic()
{
    if (navigation())
        (new GraphicEditor)->start();
}

void openParametric()
{
    if (navigation())
        (new ParametricEditor)->start();
}

} // namespace ui
