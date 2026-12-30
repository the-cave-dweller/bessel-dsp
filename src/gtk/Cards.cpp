// The cards of the main screen, in the order of the mobile app.
#include "Curves.h"
#include "Files.h"
#include "Json.h"
#include "Script.h"
#include "Settings.h"
#include "Ui.h"
#include "Studio.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <set>

namespace ui {

namespace {

Options named(const std::vector<const char*>& names, const std::vector<int>& values = {})
{
    Options out;
    for (size_t i = 0; i < names.size(); i++)
        out.push_back({std::to_string(values.empty() ? (int)i : values[i]), t(names[i])});
    return out;
}

struct Bands {
    std::vector<double> freqs, gains;
};

Bands readBands(const std::string& key, size_t count)
{
    Bands b;
    if (!eq::parseBands(dsp().get(key), count, b.freqs, b.gains))
        eq::parseBands(dsp().fallback(key), count, b.freqs, b.gains);
    return b;
}

struct BandSpec {
    std::string key;
    size_t count;
    std::string title;
    Surface::Spec limits;
    std::function<std::vector<double>(const Bands&, const std::vector<double>&)> exact;
    std::vector<std::string> watch;
    bool presets = false;
};

GtkWidget* surfaceButton(Surface* surface, const std::string& title, Fn open)
{
    GtkWidget* button = gtk_button_new();
    gtk_button_set_child(GTK_BUTTON(button), surface->widget());
    addStyle(button, "flat");
    addStyle(button, "jd-surface-button");
    gtk_widget_set_tooltip_text(button, title.c_str());
    gtk_accessible_update_property(GTK_ACCESSIBLE(button), GTK_ACCESSIBLE_PROPERTY_LABEL, title.c_str(), -1);
    on(button, "clicked", std::move(open));
    return button;
}

void editBands(const BandSpec& spec)
{
    auto before = std::make_shared<std::string>(dsp().get(spec.key));
    auto bands = std::make_shared<Bands>(readBands(spec.key, spec.count));
    auto kept = std::make_shared<bool>(false);

    Surface::Spec limits = spec.limits;
    limits.knobs = true;
    limits.height = 320;
    Surface* big = Surface::create(limits);
    gtk_widget_set_vexpand(big->widget(), TRUE);
    auto exact = spec.exact;
    auto show = [big, bands, exact] { showBands(big, bands->freqs, bands->gains, [big, bands, exact] { return exact(*bands, big->at()); }); };

    auto all = std::make_shared<std::vector<GtkWidget*>>();
    auto marks = [all, bands] {
        for (size_t i = 0; i < all->size(); i++) {
            const std::vector<double>& values = eq::presets()[i].second;
            bool same = values.size() == bands->gains.size();
            for (size_t j = 0; same && j < values.size(); j++)
                same = std::abs(values[j] - bands->gains[j]) < 0.051;
            setStyle((*all)[i], "on", same);
        }
    };
    const std::string key = spec.key;
    auto save = [key, bands, show, marks] { // heard while it moves
        show();
        dsp().set(key, eq::formatBands(bands->freqs, bands->gains));
        marks();
    };
    big->onchange = [bands, save](int i, double v) {
        bands->gains[(size_t)i] = v;
        save();
    };

    GtkWidget* content = box(GTK_ORIENTATION_VERTICAL, 8, {big->widget()});
    addStyle(content, "jd-sheet");
    if (spec.presets) {
        GtkWidget* line = box(GTK_ORIENTATION_HORIZONTAL, 8);
        for (const auto& preset : eq::presets()) {
            const std::vector<double> values = preset.second;
            GtkWidget* c = chip(nullptr, t(preset.first), [bands, values, save] {
                for (size_t i = 0; i < values.size() && i < bands->gains.size(); i++)
                    bands->gains[i] = values[i];
                save();
            });
            addStyle(c, "round");
            all->push_back(c);
            gtk_box_append(GTK_BOX(line), c);
        }
        GtkWidget* scroll = gtk_scrolled_window_new();
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_EXTERNAL, GTK_POLICY_NEVER);
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), line);
        gtk_box_append(GTK_BOX(content), scroll);
    }
    show();
    marks();

    auto dialog = std::make_shared<AdwDialog*>(nullptr);
    std::vector<GtkWidget*> buttons;
    if (!spec.presets)
        buttons.push_back(textButton(t("geq_reset"), [bands, save] {
            std::fill(bands->gains.begin(), bands->gains.end(), 0.0);
            save();
        }, "flat"));
    buttons.push_back(textButton(t("x_cancel"), [dialog] { adw_dialog_close(*dialog); }, "flat"));
    buttons.push_back(textButton(t("x_ok"), [dialog, kept] {
        *kept = true;
        adw_dialog_close(*dialog);
    }, "suggested-action"));
    *dialog = sheet(spec.title, content, buttons, [kept, before, key] {
        if (!*kept)
            dsp().set(key, *before);
    });
    if (*dialog)
        adw_dialog_set_content_height(*dialog, spec.presets ? 520 : 470);
}

GtkWidget* bandPreference(const BandSpec& spec)
{
    Surface* small = Surface::create(spec.limits);
    GtkWidget* button = surfaceButton(small, spec.title, [spec] { editBands(spec); });
    std::vector<std::string> keys = spec.watch;
    keys.push_back(spec.key);
    const std::string key = spec.key;
    const size_t count = spec.count;
    auto exact = spec.exact;
    return dsp().bind(button, keys, [small, key, count, exact] {
        auto bands = std::make_shared<Bands>(readBands(key, count));
        showBands(small, bands->freqs, bands->gains, [small, bands, exact] { return exact(*bands, small->at()); });
    });
}

const int kIirOrders[] = {4, 6, 8, 10, 12};

std::vector<double> eqExact(const Bands& b, const std::vector<double>& at)
{
    const int type = std::clamp((int)dsp().num("eq_filter_type"), 0, 5);
    return engineCurve(type ? "iir" : "fir", type ? kIirOrders[type - 1] : (int)dsp().num("eq_interpolation"), b.freqs, b.gains, at);
}

std::string khz(int rate) { return number(rate / 1000.0, 2); }

std::vector<GtkWidget*> convolverRows()
{
    auto mapped = [] { return jdsp::parseRateMap(dsp().get("convolver_sample_rate_files")); };
    auto write = [](const std::map<int, std::string>& m) {
        Json json = Json::object();
        for (const auto& entry : m)
            json.set(std::to_string(entry.first), entry.second);
        dsp().set("convolver_sample_rate_files", json.dump());
    };

    GtkWidget* rates = row({t("convolver_sample_rate_files"), " "});
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(rates), TRUE);
    on(rates, "activated", [mapped, write] {
        const int now = (int)core().status().rate;
        std::set<int> known = {44100, 48000, 88200, 96000, 176400, 192000};
        for (const auto& entry : mapped())
            known.insert(entry.first);
        if (now > 0)
            known.insert(now);
        Options options;
        const auto m = mapped();
        for (int rate : known) {
            if (rate <= 0 || rate > 192000)
                continue;
            auto it = m.find(rate);
            options.push_back({std::to_string(rate), tf("convolver_sample_rate_label", {khz(rate), it != m.end() ? files::stem(it->second)
                                                                                                    : std::string(t("convolver_sample_rate_unassigned"))})});
        }
        choose(t("convolver_sample_rate_files"), options, std::to_string(now), [mapped, write](const std::string& picked) {
            const int rate = atoi(picked.c_str());
            const auto m = mapped();
            auto it = m.find(rate);
            LibrarySpec spec;
            spec.current = it != m.end() ? it->second : std::string();
            spec.none = true;
            spec.title = tf("convolver_sample_rate_select_file", {khz(rate)});
            openLibrary("Convolver", spec, [mapped, write, rate](const std::string& file) {
                auto changed = mapped();
                if (file.empty())
                    changed.erase(rate);
                else
                    changed[rate] = file;
                write(changed);
            });
        });
    });
    dsp().bind(rates, {"convolver_sample_rate_files"}, [rates, mapped] {
        const size_t n = mapped().size();
        setSummary(rates, n ? tf("convolver_sample_rate_files_count", {std::to_string(n)}) : std::string(t("convolver_sample_rate_files_summary")));
    });

    GtkWidget* now = row({t("convolver_processing_rate"), " "});
    auto status = [now, mapped] {
        const audio::Status s = core().status();
        const auto m = mapped();
        auto it = m.find((int)s.rate);
        const std::string file = it != m.end() ? it->second : dsp().get("convolver_file");
        setSummary(now, s.state == audio::State::Running && s.rate
                            ? tf("convolver_processing_rate_status", {khz((int)s.rate), file.empty() ? std::string(t("convolver_sample_rate_no_file")) : files::stem(file)})
                            : std::string(t("convolver_sample_rate_processing_inactive")));
    };
    dsp().bind(now, {"convolver_sample_rate_files", "convolver_file", "convolver_enable"}, status);
    core().listen(now, app::Topic::Status, status);

    GtkWidget* advanced = row({t("convolver_advanced_editing"), " "});
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(advanced), TRUE);
    on(advanced, "activated", [] {
        PromptSpec p;
        p.hint = "-80;-100;0;0;0;0";
        p.check = [](const std::string& s) {
            const std::vector<double> v = jdsp::parseNumberList(s);
            bool good = v.size() == 6 && std::count(s.begin(), s.end(), ';') == 5;
            for (double x : v)
                good = good && x == std::floor(x);
            return good ? std::string() : std::string(t("message_convolver_advimp_invalid"));
        };
        prompt(t("convolver_advanced_editing"), dsp().get("convolver_adv_imp"), p, [](const std::string& v) { dsp().set("convolver_adv_imp", v); });
    });
    dsp().bind(advanced, {"convolver_adv_imp"}, [advanced] { setSummary(advanced, dsp().get("convolver_adv_imp")); });

    return {fileRow("Convolver", "convolver_file", t("convolver_impulse")), rates, now,
            listRow(dsp(), "convolver_mode", t("convolver_convolution_mode"), [] {
                return named({"convolver_convolution_mode_original", "convolver_convolution_mode_shrink", "convolver_convolution_mode_minimum_phase_shrink"});
            }),
            advanced};
}

std::vector<GtkWidget*> liveprogRows()
{
    GtkWidget* params = row({t("liveprog_additional_params"), " "});
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(params), TRUE);
    on(params, "activated", [] { openParams(); });
    GtkWidget* edit = row({t("liveprog_edit_header"), t("liveprog_edit")});
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(edit), TRUE);
    on(edit, "activated", [] {
        const std::string file = dsp().get("liveprog_file");
        openEditor(file.substr(file.find_last_of('/') + 1));
    });
    auto update = [params, edit] {
        const std::string file = dsp().get("liveprog_file"), name = file.substr(file.find_last_of('/') + 1);
        std::string code;
        const bool found = !name.empty() && files::read("Liveprog", name, code);
        const size_t count = found ? script::parse(code).params.size() : 0;
        setEnabled(params, count > 0);
        setEnabled(edit, found);
        setSummary(params, name.empty() ? t("liveprog_no_script_selected")
                               : !found ? t("liveprog_not_found")
                               : count ? tf(count == 1 ? "x_one_parameter" : "x_parameters", {std::to_string(count)})
                               : std::string(t("liveprog_additional_params_not_supported")));
    };
    dsp().bind(params, {"liveprog_file"}, update);
    core().listen(params, app::Topic::Files, [update] {
        if (core().folder() == "Liveprog")
            update();
    });
    return {fileRow("Liveprog", "liveprog_file", t("liveprog_file")), params, edit};
}

// The interpolator only acts on the FIR filter.
GtkWidget* interpolator()
{
    GtkWidget* r = listRow(dsp(), "eq_interpolation", t("eq_interpolator"), [] { return named({"eq_interpolator_chip", "eq_interpolator_mha"}); });
    return dsp().bind(r, {"eq_filter_type"}, [r] { setEnabled(r, dsp().get("eq_filter_type") == "0", t("x_only_fir")); });
}

GtkWidget* granularity()
{
    SliderSpec s{t("compander_granularity"), 0, 4, "", 0};
    s.text = [](double v) {
        static const char* names[] = {"compander_granularity_very_low", "compander_granularity_low", "compander_granularity_medium",
                                      "compander_granularity_high", "compander_granularity_extreme"};
        return std::string(t(names[std::clamp((int)std::lround(v), 0, 4)]));
    };
    return sliderRow(dsp(), "compander_granularity", s);
}

// Settings brought from JamesDSP for Linux carry values that have no control
// here. While they are there this row says so and lets them go, and the row
// they replace is off.
GtkWidget* brought(const char* key, const std::string& title, const std::string& summary, GtkWidget* replaced)
{
    GtkWidget* drop = textButton(t("x_brought_drop"), [key] { dsp().set(key, ""); });
    gtk_widget_set_valign(drop, GTK_ALIGN_CENTER);
    GtkWidget* r = row({title, summary, nullptr, {}, drop});
    return dsp().bind(r, {key}, [r, key, replaced, title] {
        const bool there = !dsp().get(key).empty();
        gtk_widget_set_visible(r, there);
        setEnabled(replaced, !there, title);
    });
}

GtkWidget* wideness()
{
    SliderSpec s{t("stereowide_level"), 30, 75, "", 0};
    s.text = [](double v) {
        return std::string(t(v >= 49 && v <= 51 ? "stereowide_level_none" : v >= 60 ? "stereowide_level_very_wide" : v > 51 ? "stereowide_level_wide"
                             : v <= 40 ? "stereowide_level_very_narrow" : "stereowide_level_narrow"));
    };
    return sliderRow(dsp(), "stereowide_mode", s);
}

} // namespace

GtkWidget* fileRow(const std::string& folder, const std::string& key, const std::string& title)
{
    GtkWidget* r = row({title, " "});
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(r), TRUE);
    on(r, "activated", [folder, key] {
        LibrarySpec spec;
        spec.current = dsp().get(key);
        spec.none = true;
        openLibrary(folder, spec, [key](const std::string& file) { dsp().set(key, file); });
    });
    return dsp().bind(r, {key}, [r, key] {
        setSummary(r, dsp().get(key).empty() ? std::string(t("filelibrary_no_file_selected")) : files::stem(dsp().get(key)));
    });
}

// The modes of an effect as a row of chips, and a line that says what the
// chosen one does.
struct Mode {
    const char *name, *about;
};

GtkWidget* modes(const std::string& key, const std::vector<Mode>& all)
{
    GtkWidget* line = box(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(line), TRUE);
    GtkWidget* about = text("", "jd-hint");
    std::vector<GtkWidget*> chips;
    for (size_t i = 0; i < all.size(); i++) {
        GtkWidget* c = chip(nullptr, t(all[i].name), [key, i] { dsp().set(key, static_cast<double>(i)); });
        addStyle(c, "round");
        addStyle(c, "jd-mode");
        gtk_widget_set_halign(gtk_button_get_child(GTK_BUTTON(c)), GTK_ALIGN_CENTER);
        gtk_box_append(GTK_BOX(line), c);
        chips.push_back(c);
    }
    GtkWidget* held = box(GTK_ORIENTATION_VERTICAL, 8, {line, about});
    addStyle(held, "jd-modes");
    return dsp().bind(held, {key}, [key, chips, all, about] {
        const size_t chosen = static_cast<size_t>(std::clamp(dsp().num(key), 0.0, static_cast<double>(all.size() - 1)));
        for (size_t i = 0; i < chips.size(); i++)
            setStyle(chips[i], "on", i == chosen);
        gtk_label_set_text(GTK_LABEL(about), t(all[chosen].about));
    });
}

GtkWidget* bassFrequency()
{
    GtkWidget* r = sliderRow(dsp(), "magma_freq", {t("x_magma_freq"), 15, 150, "Hz", 0});
    // Abyss has its own fixed frequencies.
    return dsp().bind(r, {"magma_mode"}, [r] { gtk_widget_set_sensitive(r, dsp().num("magma_mode") != 2); });
}

GtkWidget* cards()
{
    Surface::Spec compander;
    compander.min = -1.2;
    compander.max = 1.2;
    compander.grid = 0.2;
    compander.step = 0.01;
    compander.digits = 2;
    compander.low = 40;
    Surface::Spec equalizer;

    Surface* peq = parametricSurface(200);
    GtkWidget* peqButton = surfaceButton(peq, t("peq_bands"), [] { openParametric(); });
    dsp().bind(peqButton, {"peq_bands", "peq_preamp"}, [peq] { showParametric(peq, eq::parseParametric(dsp().get("peq_bands")), dsp().num("peq_preamp")); });
    Surface* geq = graphicSurface(200);
    GtkWidget* geqButton = surfaceButton(geq, t("geq_nodes"), [] { openGraphic(); });
    dsp().bind(geqButton, {"geq_nodes"}, [geq] { showGraphic(geq, eq::parseGraphic(dsp().get("geq_nodes"))); });

    GtkWidget* crossfeedMode = listRow(dsp(), "bs2b_crossfeed_mode", t("crossfeed_preset"), [] {
        return named({"crossfeed_preset_bs2b_weak", "crossfeed_preset_bs2b_strong", "crossfeed_preset_out_of_head",
                      "crossfeed_preset_surround1", "crossfeed_preset_surround2", "crossfeed_preset_realistic_surround"});
    });
    GtkWidget* roomType = listRow(dsp(), "reverb_preset", t("reverb_room_type"), [] {
        return named({"reverb_preset_default", "reverb_preset_small_hall1", "reverb_preset_small_hall2", "reverb_preset_medium_hall2",
                      "reverb_preset_large_hall1", "reverb_preset_small_room1", "reverb_preset_small_room2", "reverb_preset_medium_room1",
                      "reverb_preset_large_room1", "reverb_preset_plate_high", "reverb_preset_plate_low", "reverb_preset_long_reverb1",
                      "reverb_preset_long_reverb2"},
                     {0, 1, 2, 4, 5, 7, 8, 9, 11, 15, 16, 17, 18});
    });

    auto ear=[](std::string key,const char* title) {
        auto* item=row({t(title),"",nullptr,[key,title] {
            prompt(t(title),dsp().get(key),{t("x_studio_earhint"),true,[](const std::string& value) {
                std::string result;
                return studio::parseEar(value,result)?std::string():std::string(t("x_studio_invalid"));
            }},[key](const std::string& value){
                std::string result;
                if (studio::parseEar(value,result)) dsp().set(key,result);
            });
        },nullptr,true});
        return dsp().bind(item,{key},[item,key]{jdsp::Bands b;jdsp::earBands(dsp().get(key),b);setSummary(item,std::to_string(b.size()));});
    };
    const std::vector<GtkWidget*> all = {
        card({t("output_control_header"), "volume_up", nullptr,
              {sliderRow(dsp(),"studio_trim",{t("x_studio_trim"),-60,0,"dB",1,0.1}),
              sliderRow(dsp(), "limiter_threshold", {t("output_limiter_threshold"), -60, -0.1, "dB"}),
               sliderRow(dsp(), "limiter_release", {t("output_limiter_release"), 1.5, 500, "ms"}),
               sliderRow(dsp(), "output_postgain", {t("output_control_postgain"), -15, 15, "dB"})}}),
        card({t("compander_enable"), "arrow_collapse", "compander_enable",
              {sliderRow(dsp(), "compander_timeconstant", {t("compander_timeconstant"), 0.06, 0.3, "s"}), granularity(),
               listRow(dsp(), "compander_tftransforms", t("compander_tftransforms"), [] {
                   return named({"compander_tftransforms_stft", "compander_tftransforms_continuous_wavelet",
                                 "compander_tftransforms_undersampling", "compander_tftransforms_time_domain"});
               }),
               bandPreference({"compander_response", 7, t("compander_enable"), compander,
                               [](const Bands& b, const std::vector<double>& at) { return engineCurve("comp", 0, b.freqs, b.gains, at); }, {}, false})}}),
        card({t("bass_enable"), "speaker", "bass_enable", {sliderRow(dsp(), "bass_max_gain", {t("bass_max_gain"), 3, 15, "dB"})}}),
        card({t("x_magma"), "woofer", "magma_enable",
              {modes("magma_mode", {{"x_magma_velvet", "x_magma_velvet_text"}, {"x_magma_granite", "x_magma_granite_text"}, {"x_magma_abyss", "x_magma_abyss_text"}}),
               knob(dsp(), "magma_gain", {t("x_gain"), 3.5, 20.5, " dB", 1, 0.5}), bassFrequency()}}),
        card({t("x_clarity"), "spark", "clarity_enable",
              {modes("clarity_mode",
                     {{"x_clarity_edge", "x_clarity_edge_text"}, {"x_clarity_breeze", "x_clarity_breeze_text"}, {"x_clarity_prism", "x_clarity_prism_text"}}),
               knob(dsp(), "clarity_gain", {t("x_gain"), 0, 14.5, " dB", 1, 0.5})}}),
        card({t("eq_enable"), "equalizer", "eq_enable",
              {listRow(dsp(), "eq_filter_type", t("eq_filter_type"), [] {
                   return named({"eq_filter_type_fir_minimum", "eq_filter_type_iir_4_order", "eq_filter_type_iir_6_order",
                                 "eq_filter_type_iir_8_order", "eq_filter_type_iir_10_order", "eq_filter_type_iir_12_order"});
               }),
               interpolator(),
               bandPreference({"eq_bands", 15, t("eq_enable"), equalizer, eqExact, {"eq_filter_type", "eq_interpolation"}, true})}}),
        card({t("peq_enable"), "equalizer", "peq_enable", {peqButton,
              listRow(dsp(),"peq_engine",t("x_studio_engine"),[]{return Options{{"legacy","FIR 0.1.1"},{"classic",t("x_studio_classic")},{"auto",t("x_studio_auto")},{"direct",t("x_studio_direct")}};})}}),
        card({t("x_studio_ear"), "headphones", "ear_enable", {
            ear("ear_left","x_studio_left"),ear("ear_right","x_studio_right"),row({t("x_studio_earhint")})}}),
        card({t("geq_enable"), "chart_timeline_variant", "geq_enable", {geqButton}}),
        card({t("ddc_enable"), "sine_wave", "ddc_enable",
              {fileRow("DDC", "ddc_file", t("ddc_file")),
               row({"AutoEQ", t("x_autoeq_text"), "headphones", [] { openAutoEq(); }, nullptr, true})}}),
        card({t("convolver_enable"), "waveform", "convolver_enable", convolverRows()}),
        card({t("liveprog_enable"), "code_tags", "liveprog_enable", liveprogRows()}),
        card({t("tube_enable"), "led_outline", "tube_enable", {sliderRow(dsp(), "tube_drive", {t("tube_drive"), -3, 12, "dB"})}}),
        card({t("x_horizon_enable"), "cone", "horizon_enable",
              {sliderRow(dsp(), "horizon_width", {t("x_horizon_width"), 0, 100, "%", 0}),
               sliderRow(dsp(), "horizon_center", {t("x_horizon_center"), -6, 6, "dB", 1}),
               sliderRow(dsp(), "horizon_depth", {t("x_horizon_depth"), 0, 100, "%", 0})}}),
        card({t("x_cove_enable"), "headphones", "cove_enable",
              {listRow(dsp(), "cove_level", t("x_cove_level"), [] {
                  return named({"x_cove_mild", "x_cove_medium", "x_cove_strong"}, {1, 2, 3});
              })}}),
        card({t("stereowide_enable"), "cone", "stereowide_enable", {wideness()}}),
        card({t("crossfeed_enable"), "image_filter_tilt_shift", "bs2b_crossfeed_enable",
              {brought("crossfeed_custom", t("x_brought_crossfeed"), t("x_brought_crossfeed_text"), crossfeedMode), crossfeedMode}}),
        card({t("reverb_enable"), "cube_outline", "reverb_enable",
              {brought("reverb_custom", t("x_brought_reverb"), t("x_brought_reverb_text"), roomType), roomType}}),
        card({t("x_studio_speaker"),"speaker",nullptr,{
            listRow(dsp(),"speaker_layout",t("x_studio_layout"),[]{return Options{{"stereo","2.0"},{"2.1","2.1"},{"5.1","5.1"}};}),
            sliderRow(dsp(),"sub_cutoff",{t("x_studio_sub"),40,180,"Hz",0,1}),
            row({t("x_studio_fallback")})}}),
    };
    GtkWidget* holder = box(GTK_ORIENTATION_VERTICAL, 14, all);
    auto* search=gtk_search_entry_new();
    gtk_widget_set_hexpand(search,true);
    g_object_set(search,"placeholder-text",t("x_studio_search"),nullptr);
    auto* compact=gtk_toggle_button_new_with_label(t("x_studio_compact"));
    prefs().bind(compact,{"studio_compact"},[compact,holder]{
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(compact),prefs().flag("studio_compact"));
        gtk_box_set_spacing(GTK_BOX(holder),prefs().flag("studio_compact")?5:14);
    });
    on(compact,"toggled",[compact]{prefs().set("studio_compact",bool(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(compact))));});
    on(search,"search-changed",[search,all]{
        auto* query=g_utf8_casefold(gtk_editable_get_text(GTK_EDITABLE(search)),-1);
        for (auto* c:all) {
            auto* title=static_cast<const char*>(g_object_get_data(G_OBJECT(c),"effect-title"));
            gtk_widget_set_visible(c,!title || g_strstr_len(title,-1,query)!=nullptr);
        }
        g_free(query);
    });
    gtk_box_prepend(GTK_BOX(holder),box(GTK_ORIENTATION_HORIZONTAL,6,{search,compact}));
    return prefs().bind(holder, {"show_icons"}, [all] {
        for (GtkWidget* c : all)
            if (auto* symbol = static_cast<GtkWidget*>(g_object_get_data(G_OBJECT(c), "jd-icon")))
                gtk_widget_set_visible(symbol, prefs().flag("show_icons"));
    });
}

} // namespace ui
