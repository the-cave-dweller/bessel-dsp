// The cards of the main screen, in the order of the mobile app.
import QtQuick
import QtQuick.Controls.Material

Column {
    id: root

    width: parent ? parent.width : implicitWidth
    spacing: prefs.studio_compact ? 5 : 14
    readonly property string effectSearch: search.text.trim().toLocaleLowerCase()
    Row {
        width: parent.width
        spacing: 8
        TextField {
            id: search
            width: parent.width - compact.width - parent.spacing
            placeholderText: T.x_studio_search
            selectByMouse: true
        }
        Button {
            id: compact
            checkable: true
            checked: prefs.studio_compact
            text: T.x_studio_compact
            onClicked: prefs.studio_compact=checked
        }
    }

    Card {
        title: T.output_control_header
        name: "volume_up"
        Rows {
            SliderRow { key: "studio_trim"; title: T.x_studio_trim; from: -60; to: 0; unit: "dB"; digits: 1 }
            SliderRow { key: "limiter_threshold"; title: T.output_limiter_threshold; from: -60; to: -0.1; unit: "dB" }
            SliderRow { key: "limiter_release"; title: T.output_limiter_release; from: 1.5; to: 500; unit: "ms" }
            SliderRow { key: "output_postgain"; title: T.output_control_postgain; from: -15; to: 15; unit: "dB" }
        }
    }
    Card {
        title: T.compander_enable
        name: "arrow_collapse"
        key: "compander_enable"
        Rows {
            SliderRow { key: "compander_timeconstant"; title: T.compander_timeconstant; from: 0.06; to: 0.3; unit: "s" }
            SliderRow {
                readonly property var names: [T.compander_granularity_very_low, T.compander_granularity_low, T.compander_granularity_medium,
                                              T.compander_granularity_high, T.compander_granularity_extreme]
                key: "compander_granularity"
                title: T.compander_granularity
                to: 4
                digits: 0
                textFor: v => names[Math.round(v)]
            }
            ListRow {
                key: "compander_tftransforms"
                title: T.compander_tftransforms
                names: [T.compander_tftransforms_stft, T.compander_tftransforms_continuous_wavelet, T.compander_tftransforms_undersampling,
                        T.compander_tftransforms_time_domain]
            }
            EqualizerPreview { title: T.compander_enable; key: "compander_response"; route: "bands:compander_response" }
        }
    }
    Card {
        title: T.bass_enable
        name: "speaker"
        key: "bass_enable"
        Rows {
            SliderRow { key: "bass_max_gain"; title: T.bass_max_gain; from: 3; to: 15; unit: "dB" }
        }
    }
    Card {
        title: T.x_magma
        name: "woofer"
        key: "magma_enable"
        Rows {
            Modes {
                key: "magma_mode"
                modes: [{ text: T.x_magma_velvet, about: T.x_magma_velvet_text }, { text: T.x_magma_granite, about: T.x_magma_granite_text },
                        { text: T.x_magma_abyss, about: T.x_magma_abyss_text }]
            }
            Knob { key: "magma_gain"; title: T.x_gain; from: 3.5; to: 20.5; unit: " dB"; step: 0.5 }
            SliderRow {
                key: "magma_freq"
                title: T.x_magma_freq
                from: 15
                to: 150
                unit: "Hz"
                digits: 0
                enabled: dsp.magma_mode !== 2 // Abyss has its own fixed frequencies
            }
        }
    }
    Card {
        title: T.x_clarity
        name: "spark"
        key: "clarity_enable"
        Rows {
            Modes {
                key: "clarity_mode"
                modes: [{ text: T.x_clarity_edge, about: T.x_clarity_edge_text }, { text: T.x_clarity_breeze, about: T.x_clarity_breeze_text },
                        { text: T.x_clarity_prism, about: T.x_clarity_prism_text }]
            }
            Knob { key: "clarity_gain"; title: T.x_gain; from: 0; to: 14.5; unit: " dB"; step: 0.5 }
        }
    }
    Card {
        title: T.eq_enable
        name: "equalizer"
        key: "eq_enable"
        Rows {
            ListRow {
                key: "eq_filter_type"
                title: T.eq_filter_type
                names: [T.eq_filter_type_fir_minimum, T.eq_filter_type_iir_4_order, T.eq_filter_type_iir_6_order, T.eq_filter_type_iir_8_order,
                        T.eq_filter_type_iir_10_order, T.eq_filter_type_iir_12_order]
            }
            ListRow {
                key: "eq_interpolation"
                title: T.eq_interpolator
                names: [T.eq_interpolator_chip, T.eq_interpolator_mha]
                enabled: dsp.eq_filter_type === 0 // the interpolator only acts on the FIR filter
                why: T.x_only_fir
            }
            EqualizerPreview { title: T.eq_enable; key: "eq_bands"; route: "bands:eq_bands" }
        }
    }
    Card {
        title: T.peq_enable
        name: "equalizer"
        key: "peq_enable"
        Rows {
            ListRow { key: "peq_engine"; title: T.x_studio_engine; values: ["legacy","classic","auto","direct"]
                names: ["FIR 0.1.1",T.x_studio_classic,T.x_studio_auto,T.x_studio_direct] }
            EqualizerPreview { title: T.peq_bands; key: "peq_bands"; route: "parametric" }
        }
    }
    Card {
        title: T.x_studio_ear
        name: "headphones"
        key: "ear_enable"
        Rows {
            ActionRow { title: T.x_studio_left; arrow: true; onActivated: app.earEditor("ear_left",title) }
            ActionRow { title: T.x_studio_right; arrow: true; onActivated: app.earEditor("ear_right",title) }
            ActionRow { title: T.x_studio_earhint }
        }
    }
    Card {
        title: T.geq_enable
        name: "chart_timeline_variant"
        key: "geq_enable"
        Rows {
            EqualizerPreview { title: T.geq_nodes; key: "geq_nodes"; route: "graphic" }
        }
    }
    Card {
        title: T.ddc_enable
        name: "sine_wave"
        key: "ddc_enable"
        Rows {
            FileRow { folder: "DDC"; key: "ddc_file"; title: T.ddc_file }
            ActionRow { title: "AutoEQ"; subtitle: T.x_autoeq_text; name: "headphones"; arrow: true; onActivated: nav.open("autoeq") }
        }
    }
    Card {
        title: T.convolver_enable
        name: "waveform"
        key: "convolver_enable"
        ConvolverRows {}
    }
    Card {
        title: T.liveprog_enable
        name: "code_tags"
        key: "liveprog_enable"
        Rows {
            FileRow { folder: "Liveprog"; key: "liveprog_file"; title: T.liveprog_file }
            ActionRow {
                readonly property int count: cards.script.parameters
                title: T.liveprog_additional_params
                subtitle: !cards.script.name ? T.liveprog_no_script_selected
                        : !cards.script.found ? T.liveprog_not_found
                        : count ? app.tf(count === 1 ? T.x_one_parameter : T.x_parameters, [count])
                        : T.liveprog_additional_params_not_supported
                enabled: count > 0
                onActivated: nav.open("params")
            }
            ActionRow {
                title: T.liveprog_edit_header
                subtitle: T.liveprog_edit
                enabled: cards.script.found
                onActivated: nav.open("editor:" + cards.script.name)
            }
        }
    }
    Card {
        title: T.tube_enable
        name: "led_outline"
        key: "tube_enable"
        Rows {
            SliderRow { key: "tube_drive"; title: T.tube_drive; from: -3; to: 12; unit: "dB" }
        }
    }
    Card {
        title: T.x_horizon_enable
        name: "cone"
        key: "horizon_enable"
        Rows {
            SliderRow { key: "horizon_width"; title: T.x_horizon_width; from: 0; to: 100; unit: "%"; digits: 0 }
            SliderRow { key: "horizon_center"; title: T.x_horizon_center; from: -6; to: 6; unit: "dB"; digits: 1 }
            SliderRow { key: "horizon_depth"; title: T.x_horizon_depth; from: 0; to: 100; unit: "%"; digits: 0 }
        }
    }
    Card {
        title: T.x_cove_enable
        name: "headphones"
        key: "cove_enable"
        Rows {
            ListRow {
                key: "cove_level"
                title: T.x_cove_level
                values: [1, 2, 3]
                names: [T.x_cove_mild, T.x_cove_medium, T.x_cove_strong]
            }
        }
    }
    Card {
        title: T.stereowide_enable
        name: "cone"
        key: "stereowide_enable"
        Rows {
            SliderRow {
                key: "stereowide_mode"
                title: T.stereowide_level
                from: 30
                to: 75
                digits: 0
                textFor: v => v >= 49 && v <= 51 ? T.stereowide_level_none : v >= 60 ? T.stereowide_level_very_wide
                            : v > 51 ? T.stereowide_level_wide : v <= 40 ? T.stereowide_level_very_narrow : T.stereowide_level_narrow
            }
        }
    }
    Card {
        title: T.crossfeed_enable
        name: "image_filter_tilt_shift"
        key: "bs2b_crossfeed_enable"
        Rows {
            // Settings brought from JamesDSP for Linux carry a cut and a feed
            // that have no control here: this row lets them go.
            ActionRow {
                visible: String(dsp.crossfeed_custom).length > 0
                activatable: false
                title: T.x_brought_crossfeed
                subtitle: T.x_brought_crossfeed_text
                TextButton { text: T.x_brought_drop; onClicked: dsp.crossfeed_custom = "" }
            }
            ListRow {
                key: "bs2b_crossfeed_mode"
                enabled: String(dsp.crossfeed_custom).length === 0
                why: T.x_brought_crossfeed
                title: T.crossfeed_preset
                names: [T.crossfeed_preset_bs2b_weak, T.crossfeed_preset_bs2b_strong, T.crossfeed_preset_out_of_head, T.crossfeed_preset_surround1,
                        T.crossfeed_preset_surround2, T.crossfeed_preset_realistic_surround]
            }
        }
    }
    Card {
        title: T.reverb_enable
        name: "cube_outline"
        key: "reverb_enable"
        Rows {
            // The same for each value of its reverb.
            ActionRow {
                visible: String(dsp.reverb_custom).length > 0
                activatable: false
                title: T.x_brought_reverb
                subtitle: T.x_brought_reverb_text
                TextButton { text: T.x_brought_drop; onClicked: dsp.reverb_custom = "" }
            }
            ListRow {
                key: "reverb_preset"
                enabled: String(dsp.reverb_custom).length === 0
                why: T.x_brought_reverb
                title: T.reverb_room_type
                names: [T.reverb_preset_default, T.reverb_preset_small_hall1, T.reverb_preset_small_hall2, T.reverb_preset_medium_hall2,
                        T.reverb_preset_large_hall1, T.reverb_preset_small_room1, T.reverb_preset_small_room2, T.reverb_preset_medium_room1,
                        T.reverb_preset_large_room1, T.reverb_preset_plate_high, T.reverb_preset_plate_low, T.reverb_preset_long_reverb1,
                        T.reverb_preset_long_reverb2]
                values: [0, 1, 2, 4, 5, 7, 8, 9, 11, 15, 16, 17, 18]
            }
        }
    }
    Card {
        title: T.x_studio_speaker
        name: "speaker"
        Rows {
            ListRow { key: "speaker_layout"; title: T.x_studio_layout; values: ["stereo","2.1","5.1"]; names: ["2.0","2.1","5.1"] }
            SliderRow { key: "sub_cutoff"; title: T.x_studio_sub; from: 40; to: 180; digits: 0; unit: "Hz" }
            ActionRow { title: T.x_studio_fallback }
        }
    }
}
