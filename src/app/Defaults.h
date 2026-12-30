// Sound settings and their defaults. Keys and formats are those of the
// preferences of RootlessJamesDSP, so presets and backups can be exchanged
// with the phone app.
#pragma once
#include <map>
#include <string>

namespace app {

using Values = std::map<std::string, std::string>;

inline const Values& dspDefaults()
{
    static const Values defaults = {
        {"powered_on", "true"},
        {"limiter_threshold", "-0.1"}, {"limiter_release", "60"}, {"output_postgain", "0"},
        {"compander_enable", "false"}, {"compander_timeconstant", "0.22"}, {"compander_granularity", "0"},
        {"compander_tftransforms", "0"},
        {"compander_response", "95.0;200.0;400.0;800.0;1600.0;3400.0;7500.0;0;0;0;0;0;0;0"},
        {"bass_enable", "false"}, {"bass_max_gain", "5"},
        {"magma_enable", "false"}, {"magma_mode", "0"}, {"magma_freq", "60"}, {"magma_gain", "6"},
        {"clarity_enable", "false"}, {"clarity_mode", "0"}, {"clarity_gain", "3.5"},
        {"eq_enable", "false"}, {"eq_filter_type", "0"}, {"eq_interpolation", "0"},
        {"eq_bands", "25.0;40.0;63.0;100.0;160.0;250.0;400.0;630.0;1000.0;1600.0;2500.0;4000.0;6300.0;10000.0;16000.0;"
                     "0;0;0;0;0;0;0;0;0;0;0;0;0;0;0"},
        {"peq_engine", "auto"}, {"ear_enable", "false"}, {"ear_left", ""}, {"ear_right", ""},
        {"studio_trim", "0"}, {"speaker_layout", "stereo"}, {"sub_cutoff", "80"},
        {"peq_enable", "false"}, {"peq_bands", "PEQ: "}, {"peq_preamp", "0"},
        {"geq_enable", "false"}, {"geq_nodes", "GraphicEQ: "},
        {"ddc_enable", "false"}, {"ddc_file", ""},
        {"convolver_enable", "false"}, {"convolver_file", ""}, {"convolver_sample_rate_files", "{}"},
        {"convolver_mode", "0"}, {"convolver_adv_imp", "-80;-100;0;0;0;0"},
        {"liveprog_enable", "false"}, {"liveprog_file", ""},
        {"tube_enable", "false"}, {"tube_drive", "2"},
        {"horizon_enable", "false"}, {"horizon_width", "40"}, {"horizon_center", "0"}, {"horizon_depth", "30"},
        {"cove_enable", "false"}, {"cove_level", "2"},
        {"stereowide_enable", "false"}, {"stereowide_mode", "60"},
        {"bs2b_crossfeed_enable", "false"}, {"bs2b_crossfeed_mode", "5"},
        {"reverb_enable", "false"}, {"reverb_preset", "15"},
        // Only settings brought from JamesDSP for Linux fill these: each value of its reverb
        // (as the library takes them, the delay in ms) and the cut and feed of its crossfeed.
        // While one has something it replaces the room type or the mode.
        {"reverb_custom", ""}, {"crossfeed_custom", ""},
    };
    return defaults;
}

} // namespace app
