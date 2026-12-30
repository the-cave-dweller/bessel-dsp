#pragma once
#include <algorithm>
#include <cmath>
#include <pulse/channelmap.h>
#include <string>
#include <vector>

namespace audio
{
// Stereo stays untouched. Explicit Pulse positions avoid routing bass into a centre speaker.
class Speakers
{
    unsigned channels_ = 2;
    double bass_ = 0, smooth_ = 0, alpha_ = 0;
    std::vector<float> output_;

  public:
    unsigned bytes() const { return channels_ * sizeof(float); }
    unsigned configure(const std::string& layout, double cutoff, unsigned rate, unsigned block,
                       const pa_channel_map& sink, pa_channel_map& map)
    {
        auto has = [&](pa_channel_position_t pos) { return pa_channel_map_has_position(&sink, pos) != 0; };
        const bool sub =
            has(PA_CHANNEL_POSITION_LFE) && has(PA_CHANNEL_POSITION_FRONT_LEFT) && has(PA_CHANNEL_POSITION_FRONT_RIGHT);
        const bool rear = has(PA_CHANNEL_POSITION_REAR_LEFT) && has(PA_CHANNEL_POSITION_REAR_RIGHT);
        const bool side = has(PA_CHANNEL_POSITION_SIDE_LEFT) && has(PA_CHANNEL_POSITION_SIDE_RIGHT);
        channels_ = 2;
        pa_channel_map_init_stereo(&map);
        if (sub && layout == "2.1")
            channels_ = 3;
        if (sub && layout == "5.1" && has(PA_CHANNEL_POSITION_FRONT_CENTER) && (rear || side))
            channels_ = 6;
        if (channels_ > 2)
            map.map[2] = PA_CHANNEL_POSITION_LFE;
        if (channels_ == 6) {
            map.map[3] = PA_CHANNEL_POSITION_FRONT_CENTER;
            map.map[4] = rear ? PA_CHANNEL_POSITION_REAR_LEFT : PA_CHANNEL_POSITION_SIDE_LEFT;
            map.map[5] = rear ? PA_CHANNEL_POSITION_REAR_RIGHT : PA_CHANNEL_POSITION_SIDE_RIGHT;
        }
        map.channels = channels_;
        bass_ = smooth_ = 0;
        // Two cascaded poles, compensated for -3 dB at the selected cutoff.
        alpha_ = 1 - std::exp(-6.283185307179586 * std::clamp(cutoff, 40., 180.) * 1.553774 / std::max(1u, rate));
        output_.resize(channels_ == 2 ? 0 : channels_ * block);
        return channels_;
    }
    const float* route(const float* in, unsigned frames)
    {
        if (channels_ == 2)
            return in;
        for (unsigned i = 0; i < frames; i++) {
            const double l = in[2 * i], r = in[2 * i + 1], mid = (l + r) * .5;
            bass_ += alpha_ * (mid - bass_);
            smooth_ += alpha_ * (bass_ - smooth_);
            float* out = output_.data() + channels_ * i;
            out[0] = l;
            out[1] = r;
            out[2] = smooth_;
            if (channels_ == 6) {
                out[3] = mid * .70710678;
                out[4] = (l - r) * .25;
                out[5] = -out[4];
            }
        }
        if (std::abs(smooth_) + std::abs(bass_) < 1e-40)
            smooth_ = bass_ = 0;
        return output_.data();
    }
};
}
