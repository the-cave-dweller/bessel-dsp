// Liveprog scripts: sliders for the parameters a script declares, and the
// editor with its console.
#include "Files.h"
#include "Script.h"
#include "Ui.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <unordered_set>

namespace ui {

namespace {

const char* const kFolder = "Liveprog";
const char* const kDocs = "https://github.com/james34602/EEL_VM#readme";

std::string baseName(const std::string& file) { return file.substr(file.find_last_of('/') + 1); }

void name(GtkWidget* widget, const std::string& text)
{
    gtk_accessible_update_property(GTK_ACCESSIBLE(widget), GTK_ACCESSIBLE_PROPERTY_LABEL, text.c_str(), -1);
}

// ----------------------------------------------------------- parameters
struct Params {
    std::string file, code;
    GtkWidget* body = nullptr;
    bool waiting = false, dirty = false;

    // The engine compiles the script again on every write.
    bool write()
    {
        if (!dirty)
            return false;
        dirty = false;
        std::string error;
        if (files::write(kFolder, file, code, true, &error))
            return true;
        toast(error);
        return false;
    }
};

using ParamsPtr = std::shared_ptr<Params>;

void put(const ParamsPtr& state, const script::Param& param, double value)
{
    state->code = script::setValue(state->code, param, value);
    state->dirty = true;
    if (state->waiting)
        return;
    state->waiting = true;
    later([state] {
        state->waiting = false;
        if (state->write())
            core().filesChanged(kFolder);
    }, 80);
}

GtkWidget* optionRow(const ParamsPtr& state, const script::Param& param)
{
    auto p = std::make_shared<script::Param>(param);
    auto shown = [p] {
        const int i = (int)std::lround(p->value);
        return i >= 0 && i < (int)p->options.size() ? p->options[(size_t)i] : number(p->value, p->digits);
    };
    GtkWidget* r = row({p->text, shown()});
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(r), TRUE);
    on(r, "activated", [state, p, r, shown] {
        Options options;
        for (size_t i = 0; i < p->options.size(); i++)
            options.push_back({std::to_string(i), p->options[i]});
        choose(p->text, options, std::to_string(std::lround(p->value)), [state, p, r, shown](const std::string& picked) {
            p->value = atoi(picked.c_str());
            put(state, *p, p->value);
            setSummary(r, shown());
        });
    });
    return r;
}

GtkWidget* numberRow(const ParamsPtr& state, const script::Param& param)
{
    auto p = std::make_shared<script::Param>(param);
    GtkWidget* value = gtk_button_new();
    addStyle(value, "flat");
    addStyle(value, "jd-value");
    gtk_widget_set_valign(value, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(value, t("slider_dialog_title"));

    auto holder = std::make_shared<GtkWidget*>(nullptr);
    auto show = [p, holder, value] {
        setSlider(*holder, p->value);
        gtk_button_set_label(GTK_BUTTON(value), fixed(p->value, p->digits).c_str());
    };
    auto move = [state, p, show](double v) {
        const double scale = std::pow(10.0, p->digits);
        const double snapped = std::round(std::clamp(std::round(v / p->step) * p->step, p->min, p->max) * scale) / scale;
        if (snapped != p->value) {
            p->value = snapped;
            put(state, *p, snapped);
        }
        show();
    };
    *holder = slider(p->min, p->max, p->value, move);
    GtkWidget* scale = gtk_widget_get_first_child(*holder);
    GtkAdjustment* adjustment = gtk_range_get_adjustment(GTK_RANGE(scale));
    gtk_adjustment_set_step_increment(adjustment, p->step);
    gtk_adjustment_set_page_increment(adjustment, std::max(p->step, (p->max - p->min) / 10));
    name(scale, p->text);
    show();
    gtk_widget_set_direction(gtk_button_get_child(GTK_BUTTON(value)), GTK_TEXT_DIR_LTR); // or the minus goes after the number

    on(value, "clicked", [p, move] {
        PromptSpec spec;
        spec.hint = fixed(p->min, p->digits) + " … " + fixed(p->max, p->digits);
        const double min = p->min, max = p->max;
        spec.check = [min, max](const std::string& typed) {
            double v = 0;
            return typedNumber(typed, v) && v >= min && v <= max ? std::string() : std::string(t("slider_dialog_format_error"));
        };
        prompt(p->text, number(p->value, p->digits), spec, [move](const std::string& typed) {
            double v = 0;
            if (typedNumber(typed, v))
                move(v);
        });
    });

    GtkWidget* content = box(GTK_ORIENTATION_VERTICAL, 0,
                             {text(p->text, "jd-slider-title"), box(GTK_ORIENTATION_HORIZONTAL, 4, {*holder, value})});
    addStyle(content, "jd-slider-row");
    return content;
}

void drawParams(const ParamsPtr& state)
{
    clear(state->body);
    std::vector<GtkWidget*> all;
    for (const script::Param& p : script::parse(state->code).params)
        all.push_back(p.options.empty() ? numberRow(state, p) : optionRow(state, p));
    gtk_box_append(GTK_BOX(state->body), all.empty() ? empty(t("liveprog_additional_params_not_supported")) : rows(all));
}

// --------------------------------------------------------------- colours
const std::unordered_set<std::string>& keywords()
{
    static const std::unordered_set<std::string> all = {
        "function", "local", "static", "instance", "globals", "global", "this", "loop", "while", "if", "else", "switch", "case",
        "for", "in", "do", "break", "continue", "true", "false", "not", "and", "or", "xor",
    };
    return all;
}

const std::unordered_set<std::string>& functions()
{
    static const std::unordered_set<std::string> all = {
        "sin", "cos", "tan", "sqrt", "asin", "acos", "atan", "atan2", "sinh", "cosh", "tanh", "asinh", "acosh", "atanh", "sinf",
        "cosf", "tanf", "asinf", "acosf", "atanf", "asinhf", "acoshf", "coshf", "sinhf", "sqrtf", "tanhf", "atanhf", "logf",
        "log10f", "expf", "roundf", "floorf", "ceilf", "log", "log10", "hypot", "pow", "exp", "abs", "sqr", "min", "max", "sign",
        "rand", "round", "floor", "ceil", "expint", "expintFast", "invsqrt", "invsqrtFast", "circshift", "convolve_c", "maxVec",
        "minVec", "meanVec", "medianVec", "fft", "ifft", "fft_real", "ifft_real", "fft_permute", "fft_ipermute", "memcpy",
        "memset", "sleep", "time", "time_precise", "strlen", "base64_encode", "base64_encodeF2F", "base64_decode",
        "base64_decodeF2F", "strcmp", "match", "matchi", "stricmp", "strncmp", "strnicmp", "printf", "sprintf",
        "resetStringContainers", "importFLTFromStr", "arburgCheckMemoryRequirement", "arburgTrainModel", "arburgPredictBackward",
        "arburgPredictForward", "stftCheckMemoryRequirement", "stftInit", "stftGetWindowPower", "stftForward", "stftBackward",
        "InitPinkNoise", "GeneratePinkNoise", "InitPolyphaseFilterbank", "PolyphaseFilterbankChangeWarpingFactor",
        "PolyphaseFilterbankGetPhaseCorrector", "PolyphaseFilterbankGetDecimationFactor", "PolyphaseFilterbankAnalysisMono",
        "PolyphaseFilterbankSynthesisMono", "PolyphaseFilterbankAnalysisStereo", "PolyphaseFilterbankSynthesisStereo", "FIRInit",
        "FIRProcess", "IIRInit", "IIRProcess", "fractionalDelayLineInit", "fractionalDelayLineClear",
        "fractionalDelayLineSetDelay", "fractionalDelayLineProcess", "linspace", "rank", "det", "transpose", "cholesky",
        "inv_chol", "inv", "pinv_svd", "pinv_fast", "mldivide", "mrdivide", "quadprog", "lsqlin", "firls", "eqnerror", "unwrap",
        "zp2sos", "tf2sos", "roots", "cplxpair", "IIRBandSplitterInit", "IIRBandSplitterClearState", "IIRBandSplitterProcess",
        "Conv1DInit", "Conv1DProcess", "Conv1DFree", "decodeFLACFromFile", "decodeFLACFromMemory", "decodeWavFromFile",
        "decodeWavFromMemory", "writeWavToFile", "writeWavToBase64String", "peakFinder", "listSystemVariable",
        "vectorizeAssignScalar", "vectorizeAdd", "vectorizeMinus", "vectorizeMultiply", "vectorizeDivide", "lerpAt",
    };
    return all;
}

const std::unordered_set<std::string>& variables()
{
    static const std::unordered_set<std::string> all = {"srate", "spl0", "spl1"};
    return all;
}

enum Look { Plain = -1, Keyword, Function, Number, Comment, String, Variable, Good, Bad, Looks };

struct LookSpec {
    const char *tag, *light, *dark;
};
const LookSpec kLooks[Looks] = {
    {"keyword", "#c2185b", "#ff6188"}, {"function", "#00697a", "#78dce8"}, {"number", "#6a3fb5", "#ab9df2"},
    {"comment", "#6b686e", "#959298"}, {"string", "#855c00", "#ffd866"},   {"variable", "#38761d", "#9ccc6b"},
    {"good", "#38761d", "#9ccc6b"},    {"bad", "#b3261e", "#ff8aa5"},
};

void setLooks(GtkTextBuffer* buffer)
{
    GtkTextTagTable* table = gtk_text_buffer_get_tag_table(buffer);
    for (const LookSpec& look : kLooks) {
        GtkTextTag* tag = gtk_text_tag_table_lookup(table, look.tag);
        if (!tag)
            tag = gtk_text_buffer_create_tag(buffer, look.tag, nullptr);
        g_object_set(tag, "foreground", dark() ? look.dark : look.light, nullptr);
    }
}

bool wordByte(char c) { return g_ascii_isalnum(c) || c == '_'; }

// One token from `at`: where it ends and how it looks.
size_t token(const std::string& s, size_t at, Look& look)
{
    const size_t n = s.size();
    auto digits = [&s, n](size_t i) {
        while (i < n && g_ascii_isdigit(s[i]))
            i++;
        return i;
    };
    auto word = [&s, n](size_t i) {
        while (i < n && wordByte(s[i]))
            i++;
        return i;
    };
    const char c = s[at], next = at + 1 < n ? s[at + 1] : '\0';
    look = Plain;
    if (c == '/' && next == '/') {
        look = Comment;
        return std::min(n, s.find('\n', at));
    }
    if (c == '/' && next == '*') {
        look = Comment;
        const size_t end = s.find("*/", at + 2);
        return end == std::string::npos ? n : end + 2;
    }
    if (c == '"') {
        look = String;
        size_t i = at + 1;
        while (i < n && s[i] != '"' && s[i] != '\n')
            i += s[i] == '\\' && i + 1 < n ? 2 : 1;
        return i < n && s[i] == '"' ? i + 1 : i;
    }
    if (c == '@' && (at == 0 || s[at - 1] == '\n') && wordByte(next)) {
        look = Keyword;
        return word(at + 1);
    }
    if (c == '$' && wordByte(next)) {
        look = Number;
        return word(at + 1);
    }
    if (g_ascii_isdigit(c) || (c == '.' && g_ascii_isdigit(next))) {
        look = Number;
        if (c == '0' && (next == 'x' || next == 'X') && at + 2 < n && g_ascii_isxdigit(s[at + 2])) {
            size_t i = at + 2;
            while (i < n && g_ascii_isxdigit(s[i]))
                i++;
            return i;
        }
        size_t i = digits(at);
        if (i < n && s[i] == '.')
            i = digits(i + 1);
        if (i < n && (s[i] == 'e' || s[i] == 'E')) {
            const size_t power = i + 1 < n && (s[i + 1] == '+' || s[i + 1] == '-') ? i + 2 : i + 1;
            if (power < n && g_ascii_isdigit(s[power]))
                i = digits(power);
        }
        return i;
    }
    if (g_ascii_isalpha(c) || c == '_') {
        size_t i = at;
        while (i < n && (wordByte(s[i]) || s[i] == '.'))
            i++;
        const std::string w = s.substr(at, i - at);
        look = keywords().count(w) ? Keyword : functions().count(w) ? Function : variables().count(w) ? Variable : Plain;
        return i;
    }
    return at + 1;
}

std::string bufferText(GtkTextBuffer* buffer)
{
    GtkTextIter a, b;
    gtk_text_buffer_get_bounds(buffer, &a, &b);
    gchar* s = gtk_text_buffer_get_text(buffer, &a, &b, TRUE);
    std::string out = s;
    g_free(s);
    return out;
}

void colour(GtkTextBuffer* buffer)
{
    const std::string code = bufferText(buffer);
    GtkTextIter from, to;
    gtk_text_buffer_get_bounds(buffer, &from, &to);
    gtk_text_buffer_remove_all_tags(buffer, &from, &to);
    GtkTextTagTable* table = gtk_text_buffer_get_tag_table(buffer);
    GtkTextTag* tags[Looks];
    for (int i = 0; i < Looks; i++)
        tags[i] = gtk_text_tag_table_lookup(table, kLooks[i].tag);

    int line = 0;
    size_t start = 0; // of the line
    auto place = [&](GtkTextIter* iter, size_t at) { gtk_text_buffer_get_iter_at_line_index(buffer, iter, line, (int)(at - start)); };
    for (size_t at = 0; at < code.size();) {
        Look look;
        const size_t end = token(code, at, look);
        if (look != Plain)
            place(&from, at);
        for (size_t i = at; i < end; i++)
            if (code[i] == '\n') {
                line++;
                start = i + 1;
            }
        if (look != Plain) {
            place(&to, end);
            gtk_text_buffer_apply_tag(buffer, tags[look], &from, &to);
        }
        at = end;
    }
}

// ---------------------------------------------------------------- editor
std::string convert(const std::string& s, const char* to, const char* from, bool& good)
{
    gsize length = 0;
    gchar* out = g_convert(s.data(), (gssize)s.size(), to, from, nullptr, &length, nullptr);
    good = out != nullptr;
    std::string result = out ? std::string(out, length) : std::string();
    g_free(out);
    return result;
}

struct Editor : std::enable_shared_from_this<Editor> {
    std::string file, saved;
    bool latin = false;    // how the file is encoded
    bool alive = true;     // false once the page is gone
    bool colouring = false, leaving = false, asking = false, wide = false, follow = true, settling = false;
    gint64 touched = 0; // when a person last moved the console
    AdwNavigationPage* page = nullptr;
    GtkWidget *view = nullptr, *numbers = nullptr, *console = nullptr, *place = nullptr, *corner = nullptr, *bar = nullptr, *what = nullptr, *by = nullptr;
    GtkTextBuffer *buffer = nullptr, *output = nullptr;

    bool changed() const { return bufferText(buffer) != saved; }
    void showTitle() { setPageTitle(page, files::stem(file) + (changed() ? " •" : "")); }

    void showPlace()
    {
        GtkTextIter i;
        gtk_text_buffer_get_iter_at_mark(buffer, &i, gtk_text_buffer_get_insert(buffer));
        const std::string shown = tf("editor_source_position", {std::to_string(gtk_text_iter_get_line(&i) + 1),
                                                                std::to_string(gtk_text_iter_get_line_offset(&i) + 1)});
        gtk_label_set_text(GTK_LABEL(place), shown.c_str());
        gtk_label_set_text(GTK_LABEL(corner), shown.c_str());
    }

    void colourSoon()
    {
        if (colouring)
            return;
        colouring = true;
        auto self = shared_from_this();
        later([self] {
            self->colouring = false;
            if (self->alive)
                colour(self->buffer);
        }, 120);
    }

    // The width of a digit, for the line numbers and the tab stops.
    PangoLayout* measure(int* width)
    {
        PangoLayout* layout = gtk_widget_create_pango_layout(view, "0");
        PangoFontDescription* font = pango_font_description_from_string("monospace");
        pango_font_description_set_absolute_size(font, std::max(6.0, prefs().num("editor_size")) * PANGO_SCALE);
        pango_layout_set_font_description(layout, font);
        pango_font_description_free(font);
        pango_layout_get_pixel_size(layout, width, nullptr);
        return layout;
    }

    void fitNumbers()
    {
        int digit = 0;
        g_object_unref(measure(&digit));
        const int count = (int)std::to_string(gtk_text_buffer_get_line_count(buffer)).size();
        gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(numbers), digit * std::max(2, count) + 12);
        gtk_widget_queue_draw(numbers);
    }

    void setSize()
    {
        // The size cannot be set on one widget alone; only an editor has this class.
        static GtkCssProvider* provider = nullptr;
        if (!provider) {
            provider = gtk_css_provider_new();
            gtk_style_context_add_provider_for_display(gtk_widget_get_display(view), GTK_STYLE_PROVIDER(provider),
                                                       GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 3);
        }
        const std::string size = number(std::max(6.0, prefs().num("editor_size")), 1);
        gtk_css_provider_load_from_string(provider, (".jd-editor textview { font-size: " + size + "px; }").c_str());
        int digit = 0;
        g_object_unref(measure(&digit));
        PangoTabArray* tabs = pango_tab_array_new_with_positions(1, TRUE, PANGO_TAB_LEFT, digit * 4);
        gtk_text_view_set_tabs(GTK_TEXT_VIEW(view), tabs);
        pango_tab_array_free(tabs);
        fitNumbers();
    }

    void drawNumbers(cairo_t* cr, int width, int height)
    {
        auto* v = GTK_TEXT_VIEW(view);
        int digit = 0;
        PangoLayout* layout = measure(&digit);
        pango_layout_set_alignment(layout, PANGO_ALIGN_RIGHT);
        pango_layout_set_width(layout, (width - 10) * PANGO_SCALE);
        GdkRGBA colour;
        gtk_widget_get_color(numbers, &colour);
        colour.alpha *= 0.5f;
        gdk_cairo_set_source_rgba(cr, &colour);
        int top = 0;
        gtk_text_view_window_to_buffer_coords(v, GTK_TEXT_WINDOW_LEFT, 0, 0, nullptr, &top);
        GtkTextIter i;
        gtk_text_view_get_line_at_y(v, &i, top, nullptr);
        do {
            int y = 0, high = 0, at = 0;
            gtk_text_view_get_line_yrange(v, &i, &y, &high);
            gtk_text_view_buffer_to_window_coords(v, GTK_TEXT_WINDOW_LEFT, 0, y, nullptr, &at);
            if (at > height)
                break;
            pango_layout_set_text(layout, std::to_string(gtk_text_iter_get_line(&i) + 1).c_str(), -1);
            cairo_move_to(cr, 0, at);
            pango_cairo_show_layout(cr, layout);
        } while (gtk_text_iter_forward_line(&i));
        g_object_unref(layout);
    }

    bool save()
    {
        const std::string text = bufferText(buffer);
        std::string bytes = text;
        if (latin) {
            // A character that does not exist in Latin-1 turns the file into UTF-8.
            bool good = false;
            bytes = convert(text, "ISO-8859-1", "UTF-8", good);
            if (!good) {
                bytes = text;
                latin = false;
            }
        }
        std::string error;
        if (!files::write(kFolder, file, bytes, true, &error)) {
            toast(error);
            return false;
        }
        saved = text;
        showTitle();
        core().filesChanged(kFolder);
        return true;
    }

    void say(std::string line, Look look = Plain)
    {
        gchar* valid = g_utf8_make_valid(line.data(), (gssize)line.size());
        line = valid;
        g_free(valid);
        GtkTextIter end;
        gtk_text_buffer_get_end_iter(output, &end);
        if (gtk_text_buffer_get_char_count(output))
            line.insert(0, "\n");
        if (look == Plain)
            gtk_text_buffer_insert(output, &end, line.c_str(), -1);
        else
            gtk_text_buffer_insert_with_tags_by_name(output, &end, line.c_str(), -1, kLooks[look].tag, nullptr);
        const int extra = gtk_text_buffer_get_line_count(output) - 500;
        if (extra > 0) {
            GtkTextIter from, to;
            gtk_text_buffer_get_start_iter(output, &from);
            gtk_text_buffer_get_iter_at_line(output, &to, extra);
            gtk_text_buffer_delete(output, &from, &to);
        }
        toEnd();
    }

    // Once the text is laid out: while many lines arrive and old ones are
    // dropped, the text view holds on to the line it shows at the top.
    void toEnd()
    {
        if (!follow || settling)
            return;
        settling = true;
        auto self = shared_from_this();
        later([self] {
            self->settling = false;
            if (!self->alive || !self->follow)
                return;
            GtkAdjustment* down = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(self->console));
            gtk_adjustment_set_value(down, gtk_adjustment_get_upper(down) - gtk_adjustment_get_page_size(down));
        }, 30);
    }

    void run()
    {
        if (!save())
            return;
        gtk_text_buffer_set_text(output, "", 0);
        follow = true;
        const audio::State state = core().status().state;
        const bool off = !dsp().flag("powered_on");
        if (!off && (state == audio::State::Idle || state == audio::State::Running)) {
            launch();
            return;
        }
        std::vector<Answer> answers = {{"close", t("close")}};
        if (off)
            answers.push_back({"on", t("x_turn_on"), 1});
        auto self = shared_from_this();
        ask(t("editor_engine_down_title"), t("editor_engine_down"), answers, [self](const std::string& answer) {
            if (answer != "on" || !self->alive)
                return;
            dsp().set("powered_on", true);
            self->launch();
        });
    }

    void launch()
    {
        if (!dsp().flag("liveprog_enable")) {
            dsp().set("liveprog_enable", true);
            toast(t("editor_liveprog_enabled"));
        }
        dsp().set("liveprog_file", std::string(kFolder) + "/" + file);
        core().rerunScript();
        say(t("editor_script_launched"));
    }

    void heard()
    {
        const jdsp::Event e = core().event();
        if (e.kind == jdsp::EventKind::LiveprogOutput) {
            say(!e.text.empty() && e.text.back() == '\n' ? e.text.substr(0, e.text.size() - 1) : e.text);
        } else if (e.kind == jdsp::EventKind::LiveprogResult && baseName(e.file) == file) {
            const bool good = e.code > 0;
            say(!e.text.empty() ? e.text : std::string(t(good ? "success" : "message_liveprog_compile_fail")), good ? Good : Bad);
        }
    }

    void undo(bool again)
    {
        if (again ? gtk_text_buffer_get_can_redo(buffer) : gtk_text_buffer_get_can_undo(buffer)) {
            again ? gtk_text_buffer_redo(buffer) : gtk_text_buffer_undo(buffer);
            showCursor();
        } else {
            toast(t(again ? "editor_cannot_redo" : "editor_cannot_undo"));
        }
    }

    void showCursor() { gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(view), gtk_text_buffer_get_insert(buffer), 0.2, FALSE, 0, 0); }

    // ------------------------------------------------- find and replace
    void find()
    {
        const bool open = !gtk_widget_get_visible(bar);
        gtk_widget_set_visible(bar, open);
        if (!open) {
            gtk_widget_grab_focus(view);
            return;
        }
        GtkTextIter a, b;
        if (gtk_text_buffer_get_selection_bounds(buffer, &a, &b) && gtk_text_iter_get_line(&a) == gtk_text_iter_get_line(&b)) {
            gchar* s = gtk_text_buffer_get_text(buffer, &a, &b, TRUE);
            gtk_editable_set_text(GTK_EDITABLE(what), s);
            g_free(s);
        }
        gtk_widget_grab_focus(what);
        gtk_editable_select_region(GTK_EDITABLE(what), 0, -1);
    }

    static bool search(bool forward, const GtkTextIter& at, const char* word, GtkTextIter* a, GtkTextIter* b)
    {
        const auto flags = GtkTextSearchFlags(GTK_TEXT_SEARCH_CASE_INSENSITIVE | GTK_TEXT_SEARCH_TEXT_ONLY);
        return forward ? gtk_text_iter_forward_search(&at, word, flags, a, b, nullptr)
                       : gtk_text_iter_backward_search(&at, word, flags, a, b, nullptr);
    }

    void jump(bool forward)
    {
        const std::string word = gtk_editable_get_text(GTK_EDITABLE(what));
        if (word.empty())
            return;
        GtkTextIter from, to, a, b;
        gtk_text_buffer_get_selection_bounds(buffer, &from, &to);
        if (!search(forward, forward ? to : from, word.c_str(), &a, &b)) {
            // Round the end of the text.
            GtkTextIter first, last;
            gtk_text_buffer_get_bounds(buffer, &first, &last);
            if (!search(forward, forward ? first : last, word.c_str(), &a, &b)) {
                toast(t("autoeq_no_results"));
                return;
            }
        }
        gtk_text_buffer_select_range(buffer, &a, &b);
        showCursor();
    }

    void replace()
    {
        const std::string word = gtk_editable_get_text(GTK_EDITABLE(what));
        GtkTextIter from, to, a, b;
        if (word.empty())
            return;
        // Only a selection that is a match is replaced; the first press just finds one.
        if (gtk_text_buffer_get_selection_bounds(buffer, &from, &to) && search(true, from, word.c_str(), &a, &b)
            && gtk_text_iter_equal(&a, &from) && gtk_text_iter_equal(&b, &to)) {
            gtk_text_buffer_begin_user_action(buffer);
            gtk_text_buffer_delete(buffer, &from, &to);
            gtk_text_buffer_insert(buffer, &from, gtk_editable_get_text(GTK_EDITABLE(by)), -1);
            gtk_text_buffer_place_cursor(buffer, &from);
            gtk_text_buffer_end_user_action(buffer);
        }
        jump(true);
    }

    void replaceAll()
    {
        const std::string word = gtk_editable_get_text(GTK_EDITABLE(what)), with = gtk_editable_get_text(GTK_EDITABLE(by));
        if (word.empty())
            return;
        GtkTextIter at, a, b;
        gtk_text_buffer_get_start_iter(buffer, &at);
        if (!search(true, at, word.c_str(), &a, &b)) {
            toast(t("autoeq_no_results"));
            return;
        }
        gtk_text_buffer_begin_user_action(buffer);
        do {
            gtk_text_buffer_delete(buffer, &a, &b);
            gtk_text_buffer_insert(buffer, &a, with.c_str(), -1);
            at = a;
        } while (search(true, at, word.c_str(), &a, &b));
        gtk_text_buffer_end_user_action(buffer);
        gtk_text_buffer_get_start_iter(buffer, &at);
        gtk_text_buffer_place_cursor(buffer, &at);
        showCursor();
    }

    // -------------------------------------------------------------- leave
    void askLeave(std::function<void(bool)> done)
    {
        if (!changed()) {
            done(true);
            return;
        }
        if (asking)
            return;
        asking = true;
        auto self = shared_from_this();
        ask(t("editor_save_prompt_title"), t("editor_save_prompt"),
            {{"stay", t("x_cancel")}, {"discard", t("geq_cancel"), 2}, {"save", t("editor_save"), 1}}, [self, done](const std::string& answer) {
                self->asking = false;
                if (self->alive)
                    done(answer == "discard" || (answer == "save" && self->save()));
            });
    }

    void menuOf(GtkWidget* anchor)
    {
        auto self = shared_from_this();
        auto safe = [self](void (*fn)(Editor*)) { return [self, fn] { if (self->alive) fn(self.get()); }; };
        std::vector<MenuItem> items;
        if (!wide) {
            items.push_back({t("undo"), "undo", safe([](Editor* e) { e->undo(false); })});
            items.push_back({t("redo"), "redo", safe([](Editor* e) { e->undo(true); })});
        }
        items.push_back({t("editor_find_and_replace"), "find_replace", safe([](Editor* e) { e->find(); })});
        items.push_back({t("editor_text_size"), "format_size", [] {
            Options sizes;
            for (const char* s : {"11", "12", "13", "14", "16", "18", "20"})
                sizes.push_back({s, s});
            choose(t("editor_text_size"), sizes, prefs().get("editor_size"), [](const std::string& s) { prefs().set("editor_size", s); });
        }});
        items.push_back({t("editor_docs"), "help", [] { openLink(kDocs); }});
        menu(anchor, items);
    }
};

using EditorPtr = std::shared_ptr<Editor>;

// Before the widget with the focus sees the key: a text view uses some of these.
void shortcut(GtkWidget* widget, const char* keys, Fn fn)
{
    GtkEventController* controller = gtk_shortcut_controller_new();
    gtk_event_controller_set_propagation_phase(controller, GTK_PHASE_CAPTURE);
    GtkShortcutAction* action = gtk_callback_action_new([](GtkWidget*, GVariant*, gpointer data) -> gboolean {
        (*static_cast<Fn*>(data))();
        return TRUE;
    }, new Fn(std::move(fn)), [](gpointer data) { delete static_cast<Fn*>(data); });
    gtk_shortcut_controller_add_shortcut(GTK_SHORTCUT_CONTROLLER(controller), gtk_shortcut_new(gtk_shortcut_trigger_parse_string(keys), action));
    gtk_widget_add_controller(widget, controller);
}

// Closing the whole window loses the changes just as leaving the page does.
gboolean windowClosing(GtkWindow*, gpointer data)
{
    EditorPtr e = *static_cast<EditorPtr*>(data);
    if (e->leaving || !e->changed())
        return FALSE;
    e->askLeave([e](bool go) {
        if (!go)
            return;
        e->leaving = true;
        later([] { // once the dialog is gone
            if (window())
                gtk_window_close(window());
        });
    });
    return TRUE;
}

GtkWidget* findBar(const EditorPtr& e)
{
    auto field = [e](const char* hint) {
        GtkWidget* entry = gtk_entry_new();
        gtk_entry_set_placeholder_text(GTK_ENTRY(entry), t(hint));
        gtk_entry_set_input_hints(GTK_ENTRY(entry), GtkInputHints(GTK_INPUT_HINT_NO_SPELLCHECK | GTK_INPUT_HINT_NO_EMOJI));
        gtk_widget_set_hexpand(entry, TRUE);
        gtk_editable_set_width_chars(GTK_EDITABLE(entry), 6);
        name(entry, t(hint));
        onKey(entry, [e](guint key, GdkModifierType) {
            if (key != GDK_KEY_Escape)
                return false;
            e->find();
            return true;
        });
        return entry;
    };
    e->what = field("editor_search_keyword");
    e->by = field("editor_replacement");
    on(e->what, "activate", [e] { e->jump(true); });
    on(e->by, "activate", [e] { e->replace(); });
    std::vector<GtkWidget*> buttons = {
        iconButton("keyboard_arrow_up", t("editor_find_previous_match"), [e] { e->jump(false); }),
        iconButton("keyboard_arrow_down", t("editor_find_next_match"), [e] { e->jump(true); }),
        iconButton("close", t("close"), [e] { e->find(); }),
        textButton(t("x_replace"), [e] { e->replace(); }, "flat"),
        textButton(t("editor_replace_all"), [e] { e->replaceAll(); }, "flat"),
    };
    // Pressing them again and again must not close the keyboard of the phone.
    for (GtkWidget* b : buttons)
        gtk_widget_set_focus_on_click(b, FALSE);
    // Some languages have long words for these two: a thinner letter, and
    // "replace all" still has to differ from "replace" when it is cut.
    PangoAttrList* thin = pango_attr_list_new();
    pango_attr_list_insert(thin, pango_attr_weight_new(PANGO_WEIGHT_NORMAL));
    for (size_t i : {3, 4}) {
        auto* label = GTK_LABEL(gtk_button_get_child(GTK_BUTTON(buttons[i])));
        gtk_label_set_attributes(label, thin);
        gtk_label_set_ellipsize(label, PANGO_ELLIPSIZE_MIDDLE);
    }
    pango_attr_list_unref(thin);
    gtk_widget_set_hexpand(buttons[3], TRUE);
    gtk_widget_set_halign(buttons[3], GTK_ALIGN_END);
    GtkWidget* fields = box(GTK_ORIENTATION_HORIZONTAL, 6, {e->what, e->by, buttons[2]});
    gtk_widget_set_valign(e->what, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(e->by, GTK_ALIGN_CENTER);
    GtkWidget* bar = box(GTK_ORIENTATION_VERTICAL, 0, {fields, box(GTK_ORIENTATION_HORIZONTAL, 0, {buttons[0], buttons[1], buttons[3], buttons[4]})});
    addStyle(bar, "jd-findbar");
    gtk_widget_set_visible(bar, FALSE);
    return bar;
}

GtkWidget* codeView(const EditorPtr& e)
{
    e->view = gtk_text_view_new();
    auto* v = GTK_TEXT_VIEW(e->view);
    e->buffer = gtk_text_view_get_buffer(v);
    gtk_text_view_set_monospace(v, TRUE);
    gtk_text_view_set_wrap_mode(v, GTK_WRAP_NONE);
    gtk_text_view_set_input_hints(v, GtkInputHints(GTK_INPUT_HINT_NO_SPELLCHECK | GTK_INPUT_HINT_NO_EMOJI));
    gtk_widget_set_direction(e->view, GTK_TEXT_DIR_LTR); // code, in any language
    name(e->view, e->file);

    e->numbers = gtk_drawing_area_new();
    gtk_accessible_update_state(GTK_ACCESSIBLE(e->numbers), GTK_ACCESSIBLE_STATE_HIDDEN, TRUE, -1);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(e->numbers), [](GtkDrawingArea*, cairo_t* cr, int width, int height, gpointer data) {
        (*static_cast<EditorPtr*>(data))->drawNumbers(cr, width, height);
    }, new EditorPtr(e), [](gpointer data) { delete static_cast<EditorPtr*>(data); });
    gtk_text_view_set_gutter(v, GTK_TEXT_WINDOW_LEFT, e->numbers);

    setLooks(e->buffer);
    gtk_text_buffer_set_text(e->buffer, e->saved.data(), (int)e->saved.size());
    e->saved = bufferText(e->buffer);
    GtkTextIter first;
    gtk_text_buffer_get_start_iter(e->buffer, &first);
    gtk_text_buffer_place_cursor(e->buffer, &first);
    colour(e->buffer);

    GtkWidget* scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), e->view);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll), 120);
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_widget_set_direction(scroll, GTK_TEXT_DIR_LTR);
    addStyle(scroll, "jd-editor");
    GtkAdjustment* down = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll));
    GtkWidget* numbers = e->numbers;
    for (const char* signal : {"value-changed", "changed"})
        onWhile(numbers, down, signal, [numbers] { gtk_widget_queue_draw(numbers); });
    return scroll;
}

gboolean consoleTouched(GtkEventController*, GdkEvent* event, gpointer data)
{
    const GdkEventType type = gdk_event_get_event_type(event);
    if (type == GDK_BUTTON_PRESS || type == GDK_SCROLL || type == GDK_KEY_PRESS || type == GDK_TOUCH_BEGIN || type == GDK_TOUCH_UPDATE
        || (type == GDK_MOTION_NOTIFY && (gdk_event_get_modifier_state(event) & GDK_BUTTON1_MASK)))
        (*static_cast<EditorPtr*>(data))->touched = g_get_monotonic_time();
    return FALSE;
}

GtkWidget* consoleView(const EditorPtr& e)
{
    e->console = gtk_text_view_new();
    auto* v = GTK_TEXT_VIEW(e->console);
    e->output = gtk_text_view_get_buffer(v);
    gtk_text_buffer_set_enable_undo(e->output, FALSE);
    gtk_text_view_set_monospace(v, TRUE);
    gtk_text_view_set_editable(v, FALSE);
    gtk_text_view_set_cursor_visible(v, FALSE);
    gtk_text_view_set_wrap_mode(v, GTK_WRAP_WORD_CHAR);
    gtk_widget_set_size_request(e->console, -1, 120);
    setLooks(e->output);

    // 120 px, less when the keyboard of the phone leaves no room.
    GtkWidget* scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), e->console);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll), 40);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroll), 120);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroll), TRUE);
    addStyle(scroll, "jd-console");
    // Lines that arrive, and the old ones that go, move the console as well;
    // only a person decides whether it stays at the end.
    GtkEventController* input = gtk_event_controller_legacy_new();
    gtk_event_controller_set_propagation_phase(input, GTK_PHASE_CAPTURE);
    gtk_widget_add_controller(scroll, input);
    g_signal_connect_data(input, "event", G_CALLBACK(consoleTouched), new EditorPtr(e),
                          [](gpointer data, GClosure*) { delete static_cast<EditorPtr*>(data); }, GConnectFlags(0));
    GtkAdjustment* down = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroll));
    onWhile(e->console, down, "value-changed", [e, down] {
        if (g_get_monotonic_time() - e->touched < 1500 * 1000) // a flick keeps rolling
            e->follow = gtk_adjustment_get_value(down) + gtk_adjustment_get_page_size(down) > gtk_adjustment_get_upper(down) - 12;
        e->toEnd();
    });
    onWhile(e->console, down, "changed", [e] { e->toEnd(); });
    return scroll;
}

} // namespace

void openParams()
{
    auto state = std::make_shared<Params>();
    state->file = baseName(dsp().get("liveprog_file"));
    if (state->file.empty() || !files::read(kFolder, state->file, state->code)) {
        toast(t("liveprog_not_found"));
        return;
    }
    const script::Info info = script::parse(state->code);
    state->body = box(GTK_ORIENTATION_VERTICAL, 0);
    addStyle(state->body, "card");
    addStyle(state->body, "jd-card");
    gtk_widget_set_overflow(state->body, GTK_OVERFLOW_HIDDEN);
    drawParams(state);

    PageSpec spec;
    if (std::any_of(info.params.begin(), info.params.end(), [](const script::Param& p) { return p.hasDefault; }))
        spec.actions.push_back(iconButton("settings_backup_restore", t("action_restore_defaults"), [state] {
            for (const script::Param& p : script::parse(state->code).params)
                if (p.hasDefault)
                    put(state, p, p.def);
            drawParams(state);
        }));
    GtkWidget* description = nullptr;
    if (!info.description.empty()) {
        description = text(info.description, "jd-hint");
        gtk_widget_set_margin_start(description, 6);
        gtk_widget_set_margin_end(description, 6);
    }
    AdwNavigationPage* page = openPage(files::stem(state->file), column({description, state->body}), spec);
    if (page)
        on(page, "destroy", [state] {
            // The last position may still be waiting. The rest of the window can
            // be going away too, so the others hear of it afterwards.
            if (state->write())
                later([] { core().filesChanged(kFolder); });
        });
}

void openEditor(const std::string& file)
{
    if (!navigation())
        return;
    auto e = std::make_shared<Editor>();
    e->file = file;
    std::string bytes;
    if (!files::read(kFolder, file, bytes) || bytes.find('\0') != std::string::npos) {
        toast(t("editor_open_fail"));
        return;
    }
    if (!g_utf8_validate(bytes.data(), (gssize)bytes.size(), nullptr)) {
        e->latin = true;
        bool good = false;
        bytes = convert(bytes, "UTF-8", "ISO-8859-1", good);
        if (!good) {
            toast(t("editor_open_fail"));
            return;
        }
    }
    for (size_t at = 0; (at = bytes.find("\r\n", at)) != std::string::npos;)
        bytes.erase(at, 1);
    e->saved = bytes;

    GtkWidget* code = codeView(e);
    e->bar = findBar(e);
    e->corner = gtk_label_new("");
    addStyle(e->corner, "jd-tag");
    gtk_widget_set_halign(e->corner, GTK_ALIGN_END);
    gtk_widget_set_valign(e->corner, GTK_ALIGN_END);
    gtk_widget_set_margin_end(e->corner, 12);
    gtk_widget_set_margin_bottom(e->corner, 12);
    gtk_widget_set_can_target(e->corner, FALSE);
    GtkWidget* over = gtk_overlay_new();
    gtk_overlay_set_child(GTK_OVERLAY(over), code);
    gtk_overlay_add_overlay(GTK_OVERLAY(over), e->corner);
    GtkWidget* content = box(GTK_ORIENTATION_VERTICAL, 0, {e->bar, over, consoleView(e)});
    e->place = gtk_label_new("");
    addStyle(e->place, "jd-hint");
    gtk_widget_set_margin_end(e->place, 6);

    GtkWidget* undo = iconButton("undo", t("undo"), [e] { e->undo(false); });
    GtkWidget* redo = iconButton("redo", t("redo"), [e] { e->undo(true); });
    GtkWidget* more = iconButton("more_vert", t("x_more"), {});
    on(more, "clicked", [e, more] { e->menuOf(more); });

    // Where the header has no room, undo and redo go to the menu and the
    // position to a corner of the code.
    GtkWidget* fit = adw_breakpoint_bin_new();
    gtk_widget_set_size_request(fit, 300, 200);
    adw_breakpoint_bin_set_child(ADW_BREAKPOINT_BIN(fit), content);
    AdwBreakpoint* roomy = adw_breakpoint_new(adw_breakpoint_condition_parse("min-width: 560px"));
    auto setWide = [e, undo, redo](bool wide) {
        e->wide = wide;
        gtk_widget_set_visible(undo, wide);
        gtk_widget_set_visible(redo, wide);
        gtk_widget_set_visible(e->place, wide);
        gtk_widget_set_visible(e->corner, !wide);
    };
    setWide(false);
    on(roomy, "apply", [setWide] { setWide(true); });
    on(roomy, "unapply", [setWide] { setWide(false); });
    adw_breakpoint_bin_add_breakpoint(ADW_BREAKPOINT_BIN(fit), roomy);

    PageSpec spec;
    spec.fill = true;
    spec.actions = {e->place, undo, redo, iconButton("play_arrow", std::string(t("editor_run")) + " (Ctrl+Enter)", [e] { e->run(); }),
                    iconButton("save", std::string(t("editor_save")) + " (Ctrl+S)", [e] { e->save(); }), more};
    spec.ask = [e](std::function<void(bool)> done) { e->askLeave(std::move(done)); };
    e->page = openPage(files::stem(file), fit, spec);
    GtkWidget* page = GTK_WIDGET(e->page);

    g_object_set_data(G_OBJECT(window()), "jd-editor", page);
    on(page, "destroy", [e, page] {
        e->alive = false;
        if (window() && g_object_get_data(G_OBJECT(window()), "jd-editor") == page)
            g_object_set_data(G_OBJECT(window()), "jd-editor", nullptr);
    });
    GClosure* closing = g_cclosure_new(G_CALLBACK(windowClosing), new EditorPtr(e),
                                       [](gpointer data, GClosure*) { delete static_cast<EditorPtr*>(data); });
    g_object_watch_closure(G_OBJECT(page), closing);
    g_signal_connect_closure(window(), "close-request", closing, FALSE);

    on(e->buffer, "changed", [e] {
        e->showTitle();
        e->fitNumbers();
        e->colourSoon();
    });
    on(e->buffer, "notify::cursor-position", [e] { e->showPlace(); });
    e->showPlace();
    prefs().bind(e->view, {"editor_size"}, [e] { e->setSize(); });
    onWhile(e->view, adw_style_manager_get_default(), "notify::dark", [e] {
        setLooks(e->buffer);
        setLooks(e->output);
        gtk_widget_queue_draw(e->numbers);
    });
    core().listen(e->console, app::Topic::Engine, [e] { e->heard(); });

    shortcut(page, "<Control>s", [e] { e->save(); });
    shortcut(page, "<Control>f", [e] { e->find(); });
    shortcut(page, "<Control>h", [e] { e->find(); });
    shortcut(page, "<Control>Return|<Control>KP_Enter", [e] { e->run(); });
}

} // namespace ui
