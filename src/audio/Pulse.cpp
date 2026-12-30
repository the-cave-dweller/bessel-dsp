#include "Pulse.h"
#include "ArtonStream.h"
#include "Realtime.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <glib.h>

namespace audio {

namespace {

enum : unsigned { kStatus = 1, kApps = 2, kOutputs = 4 };

// Frames of a block, length of a recorded fragment and of the buffer of the
// server. Longer blocks mean fewer wake-ups a second and more delay.
const struct {
    unsigned block, fragmentMs, lengthMs;
} kLatency[] = {{256, 5, 20}, {512, 10, 40}, {2048, 40, 120}};

const unsigned kFrame = 2 * sizeof(float);

double seconds()
{
    return (double)g_get_monotonic_time() * 1e-6;
}

std::string prop(const pa_proplist* list, const char* key)
{
    const char* v = list ? pa_proplist_gets(list, key) : nullptr;
    return v ? v : "";
}

bool has(const std::string& text, const char* part)
{
    return text.find(part) != std::string::npos;
}

std::string lower(std::string s)
{
    for (char& c : s)
        c = (char)g_ascii_tolower(c);
    return s;
}

// What the sound comes out of, for the icon and the profile of the output.
std::string kindOf(const pa_sink_info* i)
{
    const std::string name = lower(i->name ? i->name : ""), bus = lower(prop(i->proplist, PA_PROP_DEVICE_BUS)),
                      api = lower(prop(i->proplist, PA_PROP_DEVICE_API)), form = lower(prop(i->proplist, PA_PROP_DEVICE_FORM_FACTOR)),
                      port = lower(i->active_port && i->active_port->name ? i->active_port->name : "");
    if (bus == "bluetooth" || has(api, "bluez") || has(name, "bluez"))
        return "bluetooth";
#if PA_CHECK_VERSION(14, 0, 0)
    if (i->active_port)
        switch (i->active_port->type) {
        case PA_DEVICE_PORT_TYPE_HEADPHONES:
        case PA_DEVICE_PORT_TYPE_HEADSET:
        case PA_DEVICE_PORT_TYPE_LINE:
        case PA_DEVICE_PORT_TYPE_ANALOG:
            return "headphones";
        case PA_DEVICE_PORT_TYPE_SPEAKER:
        case PA_DEVICE_PORT_TYPE_EARPIECE:
        case PA_DEVICE_PORT_TYPE_HANDSET:
            return "speaker";
        case PA_DEVICE_PORT_TYPE_HDMI:
        case PA_DEVICE_PORT_TYPE_TV:
            return "hdmi";
        case PA_DEVICE_PORT_TYPE_USB:
            return "usb";
        case PA_DEVICE_PORT_TYPE_BLUETOOTH:
            return "bluetooth";
        default:
            break;
        }
#endif
    // Names of ALSA UCM and of the Android audio layer (output-wired_headphone).
    if (has(port, "headphone") || has(port, "headset") || has(port, "lineout") || has(port, "line-out"))
        return "headphones";
    if (has(port, "hdmi") || has(port, "displayport"))
        return "hdmi";
    if (has(port, "speaker") || has(port, "earpiece") || has(port, "handset"))
        return "speaker";
    if (bus == "usb" || has(port, "usb"))
        return "usb";
    if (form == "headphone" || form == "headset")
        return "headphones";
    if (form == "speaker" || form == "internal" || form == "handset")
        return "speaker";
    return "other";
}

float peakOf(const float* samples, unsigned count)
{
    float peak = 0;
    for (unsigned i = 0; i < count; i++) {
        const float m = std::fabs(samples[i]);
        peak = m > peak ? m : peak;
    }
    return peak;
}

void done(pa_operation* op)
{
    if (op)
        pa_operation_unref(op);
}

} // namespace

struct Service::Lock {
    explicit Lock(Service& s) : loop(s.loop_ && !pa_threaded_mainloop_in_thread(s.loop_) ? s.loop_ : nullptr)
    {
        if (loop)
            pa_threaded_mainloop_lock(loop);
    }
    ~Lock()
    {
        if (loop)
            pa_threaded_mainloop_unlock(loop);
    }
    pa_threaded_mainloop* loop;
};

Service::Service(jdsp::Engine& engine, Callbacks callbacks)
    : engine_(engine), callbacks_(std::move(callbacks)), alive_(std::make_shared<Service*>(this))
{
}

Service::~Service()
{
    stop();
    *alive_ = nullptr;
}

// ------------------------------------------------------------ main thread

void Service::start(const Options& options)
{
    if (loop_) {
        setOptions(options);
        return;
    }
    opt_ = options;
    stopping_ = false;
    loop_ = pa_threaded_mainloop_new();
    pa_threaded_mainloop_set_name(loop_, "bessel-audio");
    pa_threaded_mainloop_start(loop_);
    Lock lock(*this);
    pa_mainloop_api* api = pa_threaded_mainloop_get_api(loop_);
    api->defer_new(api, firstTurn, this);
    connect();
}

void Service::stop()
{
    if (!loop_)
        return;
    {
        Lock lock(*this);
        stopping_ = true;
        evaluate();
    }
    // The streams have to be given back and the sink removed before the
    // connection goes: wait for the server to answer, but not for long.
    for (int i = 0; i < 150; i++) {
        {
            Lock lock(*this);
            if (!context_ || !ready_ || (module_ == PA_INVALID_INDEX && !unloading_ && !checking_ && !loading_))
                break;
        }
        g_usleep(10000);
    }
    {
        Lock lock(*this);
        pa_mainloop_api* api = pa_threaded_mainloop_get_api(loop_);
        if (idle_)
            api->time_free(idle_);
        if (retry_)
            api->time_free(retry_);
        idle_ = retry_ = nullptr;
        destroyStreams();
        disconnect();
    }
    pa_threaded_mainloop_stop(loop_);
    pa_threaded_mainloop_free(loop_);
    loop_ = nullptr;
    status_ = Status();
    status_.state = State::Off;
}

void Service::setOptions(const Options& options)
{
    Lock lock(*this);
    const bool rules = options.excluded != opt_.excluded || options.onlyListed != opt_.onlyListed || options.events != opt_.events
                    || options.route != opt_.route;
    const bool latency = options.latency != opt_.latency || options.layout != opt_.layout
        || (options.layout!="stereo" && options.subCutoff!=opt_.subCutoff);
    const bool power = options.powered != opt_.powered;
    const bool codecs = opt_.codecs.saved != options.codecs.saved;
    const bool idle = options.idleSeconds != opt_.idleSeconds;
    opt_ = options;
    if (codecs || power) {
        lastCard_ = PA_INVALID_INDEX;
        if (!status_.codecs.choices.empty()) applyCodec();
    }
    if (idle)
        armIdle(false); // counted again with the new time
    if (latency)
        destroyStreams();
    if (rules)
        for (auto& entry : inputs_)
            entry.second.fresh = true;
    if (power)
        broken_ = false; // turning it on again is the way to retry
    if (loop_)
        evaluate();
}

Status Service::status()
{
    Lock lock(*this);
    Status s = status_;
    s.server = server_;
    if (s.state == State::Running && rate_) {
        const pa_buffer_attr* attr = playback_ && playbackReady_ ? pa_stream_get_buffer_attr(playback_) : nullptr;
        s.delayMs = buffer_.delaySeconds() * 1000 + (attr ? (double)attr->tlength / speakers_.bytes() / rate_ * 1000 : 0);
    }
    return s;
}

std::vector<App> Service::apps()
{
    Lock lock(*this);
    const Sink* own = findSink(opt_.sinkName);
    std::map<std::string, App> found;
    for (const auto& entry : inputs_) {
        const Input& in = entry.second;
        if (in.ours || in.client == PA_INVALID_INDEX || in.id.empty() || in.role == "phone")
            continue;
        App& app = found[in.id];
        app.id = in.id;
        if (app.name.empty())
            app.name = in.name;
        if (app.icon.empty())
            app.icon = in.icon;
        app.processed = app.processed || (own && in.sink == own->index);
        if (!app.streams || (!in.corked && !app.playing)) {
            app.rate = in.rate;
            app.channels = in.channels;
            app.format = in.format;
        }
        app.streams++;
        app.playing = app.playing || !in.corked;
    }
    std::vector<App> list;
    for (auto& entry : found)
        list.push_back(std::move(entry.second));
    return list;
}

std::vector<Output> Service::outputs()
{
    Lock lock(*this);
    std::vector<Output> list;
    for (const auto& entry : sinks_) {
        const Sink& k = entry.second;
        if (k.name == opt_.sinkName)
            continue;
        Output o;
        o.index = k.index;
        o.name = k.name;
        o.description = k.description;
        o.port = k.port;
        o.portDescription = k.portDescription;
        o.kind = k.kind;
        o.rate = k.rate;
        o.isDefault = k.name == defaultSink_;
        list.push_back(std::move(o));
    }
    return list;
}

Meter Service::meter()
{
    Meter m;
    m.peak = peak_.exchange(0.0f);
    m.load = load_.load();
    // A jump ahead after a stall is heard as much as running out of sound.
    m.dropouts = dropouts_.load() + buffer_.underruns() + buffer_.overruns();
    return m;
}

int Service::dispatch(void* data)
{
    auto* alive = static_cast<std::shared_ptr<Service*>*>(data);
    if (Service* s = **alive) {
        const unsigned what = s->pending_.exchange(0);
        if ((what & kOutputs) && s->callbacks_.outputs)
            s->callbacks_.outputs();
        if ((what & kStatus) && s->callbacks_.status)
            s->callbacks_.status();
        if ((what & kApps) && s->callbacks_.apps)
            s->callbacks_.apps();
    }
    delete alive;
    return G_SOURCE_REMOVE;
}

// ------------------------------------------------------------ sound server

void Service::notify(unsigned what)
{
    if (pending_.fetch_or(what) == 0)
        g_idle_add_full(G_PRIORITY_DEFAULT, dispatch, new std::shared_ptr<Service*>(alive_), nullptr);
}

void Service::setState(State state, const std::string& detail)
{
    if (status_.state == state && status_.detail == detail)
        return;
    status_.state = state;
    status_.detail = detail;
    notify(kStatus);
}

void Service::firstTurn(pa_mainloop_api* api, pa_defer_event* event, void*)
{
    api->defer_free(event);
    makeThreadRealtime();
}

void Service::connect()
{
    pa_proplist* props = pa_proplist_new();
    pa_proplist_sets(props, PA_PROP_APPLICATION_NAME, "BesselDSP");
    pa_proplist_sets(props, PA_PROP_APPLICATION_ID, "io.github.the_cave_dweller.BesselDSP");
    pa_proplist_sets(props, PA_PROP_APPLICATION_ICON_NAME, "io.github.the_cave_dweller.BesselDSP");
    context_ = pa_context_new_with_proplist(pa_threaded_mainloop_get_api(loop_), "BesselDSP", props);
    pa_proplist_free(props);
    pa_context_set_state_callback(context_, contextState, this);
    setState(State::Connecting);
    // NOFAIL: started with the session, the server may not be up yet.
    if (pa_context_connect(context_, nullptr, PA_CONTEXT_NOFAIL, nullptr) < 0)
        onLost(pa_strerror(pa_context_errno(context_)));
}

void Service::disconnect()
{
    ready_ = haveServer_ = haveSinks_ = false;
    resetCodecs();
    lastCard_ = PA_INVALID_INDEX;
    sinks_.clear();
    inputs_.clear();
    module_ = PA_INVALID_INDEX;
    loading_ = unloading_ = checking_ = foreign_ = false;
    if (context_) {
        pa_context_set_state_callback(context_, nullptr, nullptr);
        pa_context_set_subscribe_callback(context_, nullptr, nullptr);
        pa_context_disconnect(context_);
        pa_context_unref(context_);
        context_ = nullptr;
    }
}

void Service::contextState(pa_context* context, void* data)
{
    auto* s = static_cast<Service*>(data);
    switch (pa_context_get_state(context)) {
    case PA_CONTEXT_READY:
        s->onReady();
        break;
    case PA_CONTEXT_FAILED:
    case PA_CONTEXT_TERMINATED:
        s->onLost(pa_strerror(pa_context_errno(context)));
        break;
    default:
        break;
    }
}

void Service::onReady()
{
    ready_ = true;
    pa_context_set_subscribe_callback(context_, subscribed, this);
    done(pa_context_subscribe(context_, (pa_subscription_mask_t)(PA_SUBSCRIPTION_MASK_CARD | PA_SUBSCRIPTION_MASK_SINK | PA_SUBSCRIPTION_MASK_SINK_INPUT | PA_SUBSCRIPTION_MASK_SERVER),
                              nullptr, nullptr));
    done(pa_context_get_server_info(context_, serverInfo, this));
    done(pa_context_get_sink_info_list(context_, sinkListed, this));
    done(pa_context_get_sink_input_info_list(context_, inputInfo, this));
}

void Service::onLost(const char* why)
{
    if (!context_)
        return;
    g_message("[audio] connection lost: %s", why ? why : "?");
    destroyStreams();
    // The module went with the server, or is out of reach: either way it is
    // not ours to remove any more.
    guardian_.clear();
    disconnect();
    notify(kApps | kOutputs);
    if (stopping_)
        return;
    setState(State::Connecting, why ? why : "");
    pa_mainloop_api* api = pa_threaded_mainloop_get_api(loop_);
    struct timeval at;
    pa_timeval_add(pa_gettimeofday(&at), 2 * PA_USEC_PER_SEC);
    if (retry_)
        api->time_restart(retry_, &at);
    else
        retry_ = api->time_new(api, &at, retryTimer, this);
}

void Service::retryTimer(pa_mainloop_api*, pa_time_event*, const struct timeval*, void* data)
{
    auto* s = static_cast<Service*>(data);
    if (s->stopping_)
        return;
    if (!s->context_)
        s->connect();
    else
        s->evaluate();
}

void Service::subscribed(pa_context* context, pa_subscription_event_type_t type, uint32_t index, void* data)
{
    auto* s = static_cast<Service*>(data);
    const unsigned what = type & PA_SUBSCRIPTION_EVENT_FACILITY_MASK, event = type & PA_SUBSCRIPTION_EVENT_TYPE_MASK;
    if (what == PA_SUBSCRIPTION_EVENT_CARD) {
        if (event == PA_SUBSCRIPTION_EVENT_REMOVE && index == s->lastCard_)
            s->lastCard_ = PA_INVALID_INDEX;
        if (index == s->codecCard_) {
            s->resetCodecs();
            s->notify(kStatus);
            if (event != PA_SUBSCRIPTION_EVENT_REMOVE) s->evaluate();
        }
    } else if (what == PA_SUBSCRIPTION_EVENT_SINK_INPUT) {
        if (event == PA_SUBSCRIPTION_EVENT_REMOVE) {
            s->inputs_.erase(index);
            s->evaluate();
            s->notify(kApps);
        } else {
            done(pa_context_get_sink_input_info(context, index, inputInfo, s));
        }
    } else if (what == PA_SUBSCRIPTION_EVENT_SINK) {
        if (event == PA_SUBSCRIPTION_EVENT_REMOVE) {
            auto it = s->sinks_.find(index);
            if (it != s->sinks_.end() && it->second.name == s->opt_.sinkName) {
                // Removed by us, or under us: the recording went with it.
                s->module_ = PA_INVALID_INDEX;
                s->foreign_ = false;
                s->guardian_.clear();
                s->destroyStreams();
            }
            if (it != s->sinks_.end())
                s->sinks_.erase(it);
            s->evaluate();
            s->notify(kOutputs);
        } else {
            done(pa_context_get_sink_info_by_index(context, index, sinkInfo, s));
        }
    } else if (what == PA_SUBSCRIPTION_EVENT_SERVER) {
        done(pa_context_get_server_info(context, serverInfo, s));
    }
}

void Service::serverInfo(pa_context*, const pa_server_info* info, void* data)
{
    auto* s = static_cast<Service*>(data);
    if (!info)
        return;
    s->defaultSink_ = info->default_sink_name ? info->default_sink_name : "";
    s->server_ = info->server_name ? info->server_name : "";
    s->haveServer_ = true;
    s->evaluate();
    s->notify(kOutputs);
}

void Service::sinkListed(pa_context* context, const pa_sink_info* info, int eol, void* data)
{
    auto* s = static_cast<Service*>(data);
    if (eol > 0)
        s->haveSinks_ = true;
    sinkInfo(context, info, eol, data);
}

void Service::sinkInfo(pa_context*, const pa_sink_info* i, int eol, void* data)
{
    auto* s = static_cast<Service*>(data);
    if (eol || !i) {
        s->evaluate();
        s->notify(kOutputs);
        return;
    }
    Sink& k = s->sinks_[i->index];
    k.index = i->index;
    k.card = i->card;
    k.codec = prop(i->proplist, "bluetooth.codec");
    k.module = i->owner_module;
    k.name = i->name ? i->name : "";
    k.description = i->description ? i->description : k.name;
    k.monitor = i->monitor_source_name ? i->monitor_source_name : "";
    k.rate = i->sample_spec.rate;
    k.channels = i->sample_spec.channels;
    k.map = i->channel_map;
    k.hardware = (i->flags & PA_SINK_HARDWARE) != 0;
    k.loud = !i->mute && pa_cvolume_is_norm(&i->volume);
    k.port = i->active_port && i->active_port->name ? i->active_port->name : "";
    k.portDescription = i->active_port && i->active_port->description ? i->active_port->description : "";
    k.kind = kindOf(i);
}

void Service::inputInfo(pa_context*, const pa_sink_input_info* i, int eol, void* data)
{
    auto* s = static_cast<Service*>(data);
    if (eol || !i) {
        s->evaluate();
        s->notify(kApps);
        return;
    }
    Input& in = s->inputs_[i->index];
    in.index = i->index;
    in.client = i->client;
    in.sink = i->sink;
    in.corked = i->corked != 0;
    in.id = prop(i->proplist, PA_PROP_APPLICATION_PROCESS_BINARY);
    if (in.id == "pacat" || in.id == "paplay")
        in.id = streamKey(in.id, prop(i->proplist, PA_PROP_APPLICATION_ID));
    in.name = prop(i->proplist, PA_PROP_APPLICATION_NAME);
    if (in.id.empty())
        in.id = in.name;
    if (in.name.empty())
        in.name = in.id.empty() ? (i->name ? i->name : "") : in.id;
    in.icon = prop(i->proplist, PA_PROP_APPLICATION_ICON_NAME);
    in.role = prop(i->proplist, PA_PROP_MEDIA_ROLE);
    in.rate = i->sample_spec.rate;
    in.channels = i->sample_spec.channels;
    if (const char* format = pa_sample_format_to_string(i->sample_spec.format))
        in.format = format;
    in.ours = !prop(i->proplist, "bessel.stream").empty()
           || (s->playback_ && s->playbackReady_ && pa_stream_get_index(s->playback_) == i->index);
}

const Service::Sink* Service::findSink(const std::string& name) const
{
    if (name.empty())
        return nullptr;
    for (const auto& entry : sinks_)
        if (entry.second.name == name)
            return &entry.second;
    return nullptr;
}

// The one the user chose while it exists, else the default of the system.
// Never our own sink: its sound would come back to us.
const Service::Sink* Service::pickOutput() const
{
    for (const std::string* name : {&opt_.output, &defaultSink_})
        if (const Sink* k = findSink(*name))
            if (k->name != opt_.sinkName)
                return k;
    const Sink* best = nullptr;
    for (const auto& entry : sinks_) {
        const Sink& k = entry.second;
        if (k.name != opt_.sinkName && (!best || (k.hardware && !best->hardware)))
            best = &k;
    }
    return best;
}

// Brings what exists to what is wanted. Called after every piece of news
// from the server, so it only ever takes the next step.
void Service::resetCodecs()
{
    if (codecQuery_) {
        pa_operation_cancel(codecQuery_);
        pa_operation_unref(codecQuery_);
        codecQuery_ = nullptr;
    }
    codecCard_ = codecSink_ = PA_INVALID_INDEX;
    status_.codecs = {};
}

void Service::discoverCodecs(const Sink* out)
{
    const bool wireless = out && out->kind == "bluetooth" && out->card != PA_INVALID_INDEX;
    if (!wireless && codecCard_ == PA_INVALID_INDEX)
        return;
    if (wireless && codecSink_ == out->index && codecCard_ == out->card && codecHint_ == out->codec)
        return;
    resetCodecs();
    notify(kStatus);
    if (!wireless || stopping_)
        return;
    codecCard_ = out->card;
    codecSink_ = out->index;
    codecHint_ = out->codec;
    codecQuery_ = pa_context_get_card_info_by_index(context_, codecCard_, [](pa_context*, const pa_card_info* card, int end, void* data) {
        auto& self = *static_cast<Service*>(data);
        if (end || !card || !card->name || !card->active_profile2 || !card->active_profile2->name)
            return;
        auto& list = self.status_.codecs;
        const std::string profile = card->active_profile2->name;
        const bool pw = profile.find("a2dp-sink") == 0;
        if (!pw && profile != "a2dp_sink")
            return; // Never force a call into a music profile.
        list.device = Codecs::key(card->name, pw);
        if (list.device.empty())
            return;
        list.active = pw ? profile : self.codecHint_;
        if (pw) {
            for (unsigned i = 0; card->profiles2 && i < card->n_profiles; ++i) {
                const auto* p = card->profiles2[i];
                if (p && p->available && p->name && std::string(p->name).find("a2dp-sink") == 0)
                    list.choices.emplace_back(p->name, p->description ? p->description : p->name);
            }
            self.applyCodec();
        } else {
            self.codecPath_ = "/card/" + std::string(card->name) + "/bluez";
            done(self.codecQuery_);
            self.codecQuery_ = pa_context_send_message_to_object(self.context_, self.codecPath_.c_str(), "list-codecs", nullptr,
                [](pa_context*, int ok, char* response, void* user) {
                    auto& service = *static_cast<Service*>(user);
                    if (ok) service.status_.codecs.readList(response);
                    service.applyCodec();
                }, &self);
            if (!self.codecQuery_) self.applyCodec();
        }
    }, this);
}

void Service::applyCodec()
{
    auto& list = status_.codecs;
    if (list.device.empty() || stopping_) return;
    list.preferred = opt_.codecs.get(list.device);
    list.failed = !list.preferred.empty() && !list.offers(list.preferred);
    notify(kStatus);
    // A switch recreates the sink. Don't switch again on that event or
    // override another application's choice during the same connection.
    if (list.preferred.empty() || list.failed || !opt_.powered ||
        (lastCard_ == codecCard_ && lastChoice_ == list.preferred))
        return;
    lastCard_ = codecCard_;
    lastChoice_ = list.preferred;
    if (list.active == list.preferred) return;
    auto complete = [](pa_context*, int ok, void* data) {
        auto& self = *static_cast<Service*>(data);
        if (!ok) {
            self.status_.codecs.failed = true;
            self.notify(kStatus);
        }
    };
    if (codecQuery_) {
        pa_operation_unref(codecQuery_);
        codecQuery_ = nullptr;
    }
    if (list.device.find("pw.") == 0)
        codecQuery_ = pa_context_set_card_profile_by_index(context_, codecCard_, list.preferred.c_str(), complete, this);
    else
        codecQuery_ = pa_context_send_message_to_object(context_, codecPath_.c_str(), "switch-codec",
            Json(list.preferred).dump().c_str(), [](pa_context*, int ok, char*, void* data) {
                auto& self = *static_cast<Service*>(data);
                if (!ok) {
                    self.status_.codecs.failed = true;
                    self.notify(kStatus);
                }
            }, this);
    if (!codecQuery_) list.failed = true;
}

void Service::evaluate()
{
    if (!ready_ || !haveServer_ || !haveSinks_)
        return;
    const Sink* out = pickOutput();
    const Sink* own = findSink(opt_.sinkName);

    discoverCodecs(out);
    // Known even while off: the profile of the output follows it.
    Output shown;
    if (out) {
        shown.index = out->index;
        shown.name = out->name;
        shown.description = out->description;
        shown.port = out->port;
        shown.portDescription = out->portDescription;
        shown.kind = out->kind;
        shown.rate = out->rate;
        shown.isDefault = out->name == defaultSink_;
    }
    if (shown.id() != status_.output.id() || shown.description != status_.output.description || shown.kind != status_.output.kind
        || shown.portDescription != status_.output.portDescription) {
        status_.output = shown;
        notify(kStatus);
    }

    if (!opt_.powered || stopping_) {
        release(out);
        destroyStreams();
        if (own && !unloading_ && !foreign_) {
            if (module_ != PA_INVALID_INDEX)
                unloadSink();
            else if (!checking_)
                checkModule(own->module); // left by a run that was killed
        }
        setState(State::Off);
        return;
    }
    if (broken_) {
        setState(State::Failed, "module");
        return;
    }
    if (!own) {
        foreign_ = false;
        if (!out) {
            setState(State::NoOutput);
            return;
        }
        // With the module loaded the sink is about to be announced: asking
        // again here would make a second one.
        if (!loading_ && !unloading_ && module_ == PA_INVALID_INDEX)
            loadSink(out->rate, !plain_);
        setState(State::Connecting);
        return;
    }
    if (module_ == PA_INVALID_INDEX) {
        if (foreign_)
            setState(State::Failed, "sink"); // another copy of the program owns that name
        else if (!checking_)
            checkModule(own->module);
        return;
    }
    if (!out) {
        destroyStreams();
        setState(State::NoOutput);
        return;
    }
    if (own->channels != 2 || own->monitor.empty()) {
        if (!unloading_)
            unloadSink();
        return;
    }
    if (!record_ || !playback_) {
        const double now = seconds();
        if (now - lastCreate_ < 1.0) {
            // Something keeps taking the streams down: do not spin on it.
            pa_mainloop_api* api = pa_threaded_mainloop_get_api(loop_);
            struct timeval at;
            pa_timeval_add(pa_gettimeofday(&at), PA_USEC_PER_SEC);
            if (retry_)
                api->time_restart(retry_, &at);
            else
                retry_ = api->time_new(api, &at, retryTimer, this);
            return;
        }
        lastCreate_ = now;
        createStreams(*own, *out);
        return;
    }
    if (!recordReady_ || !playbackReady_)
        return;
    if (playbackSink_ != out->index && !moving_)
        movePlayback(*out);
    if (opt_.keepVolume && !own->loud) {
        // The volume keys act on the real output; a quiet virtual sink would
        // only lose resolution before the effects.
        pa_cvolume full;
        pa_cvolume_set(&full, 2, PA_VOLUME_NORM);
        done(pa_context_set_sink_volume_by_index(context_, own->index, &full, nullptr, nullptr));
        done(pa_context_set_sink_mute_by_index(context_, own->index, 0, nullptr, nullptr));
    }
    route(false);
    updateActivity();
}

// ------------------------------------------------------------ virtual sink

void Service::loadSink(unsigned rate, bool norewinds)
{
    if (rate < 44100 || rate > 192000)
        rate = 48000; // a telephony output: process at a rate fit for music
    std::string args = "sink_name=" + opt_.sinkName + " sink_properties=device.description=BesselDSP rate=" + std::to_string(rate)
                     + " channels=2 channel_map=front-left,front-right format=float32le";
    // Rewinds reach the monitor as repeated sound. Older servers and
    // PipeWire do not know the option, so it is tried without it too.
    if (norewinds)
        args += " norewinds=1";
    loading_ = true;
    pa_operation* op = pa_context_load_module(context_, "module-null-sink", args.c_str(), moduleLoaded, this);
    if (!op) {
        loading_ = false;
        broken_ = true;
    }
    done(op);
}

void Service::moduleLoaded(pa_context* context, uint32_t index, void* data)
{
    auto* s = static_cast<Service*>(data);
    s->loading_ = false;
    if (index == PA_INVALID_INDEX) {
        if (!s->plain_) {
            s->plain_ = true;
        } else {
            g_warning("[audio] module-null-sink: %s", pa_strerror(pa_context_errno(context)));
            s->broken_ = true;
        }
        s->evaluate();
        return;
    }
    s->module_ = index;
    s->guardian_.set(index, s->opt_.sinkName);
    for (auto& entry : s->inputs_)
        entry.second.fresh = true;
    s->evaluate(); // goes on when the sink is announced
}

void Service::unloadSink()
{
    unloading_ = true;
    pa_operation* op = pa_context_unload_module(context_, module_, moduleUnloaded, this);
    if (!op) {
        unloading_ = false;
        foreign_ = true;
    }
    done(op);
}

void Service::moduleUnloaded(pa_context*, int success, void* data)
{
    auto* s = static_cast<Service*>(data);
    s->unloading_ = false;
    s->module_ = PA_INVALID_INDEX;
    s->guardian_.clear();
    if (!success)
        s->foreign_ = true; // not ours after all: leave it alone
    s->evaluate();
}

void Service::checkModule(uint32_t module)
{
    if (module == PA_INVALID_INDEX) {
        foreign_ = true;
        evaluate();
        return;
    }
    checking_ = true;
    pa_operation* op = pa_context_get_module_info(context_, module, moduleInfo, this);
    if (!op) {
        checking_ = false;
        foreign_ = true;
    }
    done(op);
}

void Service::moduleInfo(pa_context*, const pa_module_info* info, int eol, void* data)
{
    auto* s = static_cast<Service*>(data);
    if (info && !eol) {
        if (info->name && !std::strcmp(info->name, "module-null-sink")) {
            s->module_ = info->index;
            s->guardian_.set(info->index, s->opt_.sinkName);
        }
        return;
    }
    s->checking_ = false;
    if (s->module_ == PA_INVALID_INDEX)
        s->foreign_ = true;
    s->evaluate();
}

// ----------------------------------------------------------------- streams

void Service::createStreams(const Sink& own, const Sink& out)
{
    destroyStreams();
    const auto& latency = kLatency[std::clamp(opt_.latency, 0, 2)];
    rate_ = own.rate;
    block_ = latency.block;
    fragment_ = rate_ * latency.fragmentMs / 1000;
    if (!engine_.configure(rate_, block_)) {
        broken_ = true;
        setState(State::Failed, "engine");
        return;
    }
    // A fragment may just have been missed and a block is taken at once; the
    // rest covers how late either callback may come. The buffer grows by
    // itself where the output asks for more at a time.
    buffer_.prepare(rate_, rate_, (double)(fragment_ + block_) / rate_ + 0.004);
    work_.assign((size_t)block_ * 2, 0.0f);
    zeros_.assign(1024 * 2, 0.0f);
    silent_ = 0;
    tail_ = 1;

    pa_sample_spec spec;
    spec.format = PA_SAMPLE_FLOAT32LE;
    spec.rate = rate_;
    spec.channels = 2;
    pa_channel_map map;
    pa_channel_map_init_stereo(&map);
    pa_buffer_attr attr;

    pa_proplist* props = pa_proplist_new();
    pa_proplist_sets(props, "bessel.stream", "input");
    record_ = pa_stream_new_with_proplist(context_, "BesselDSP input", &spec, &map, props);
    pa_proplist_free(props);
    props = pa_proplist_new();
    pa_proplist_sets(props, "bessel.stream", "output");
    pa_proplist_sets(props, PA_PROP_MEDIA_ROLE, "music");
    spec.channels = speakers_.configure(opt_.layout,opt_.subCutoff,rate_,block_,out.map,map);
    zeros_.resize(1024*spec.channels,0.f);
    playback_ = pa_stream_new_with_proplist(context_, "BesselDSP", &spec, &map, props);
    pa_proplist_free(props);
    if (!record_ || !playback_) {
        destroyStreams();
        return;
    }

    pa_stream_set_state_callback(record_, streamState, this);
    pa_stream_set_read_callback(record_, streamRead, this);
    std::memset(&attr, 0xff, sizeof attr);
    attr.fragsize = fragment_ * kFrame;
    int failed = pa_stream_connect_record(record_, own.monitor.c_str(), &attr,
                                          (pa_stream_flags_t)(PA_STREAM_ADJUST_LATENCY | PA_STREAM_DONT_MOVE | PA_STREAM_START_CORKED));

    pa_stream_set_state_callback(playback_, streamState, this);
    pa_stream_set_write_callback(playback_, streamWrite, this);
    pa_stream_set_moved_callback(playback_, streamMoved, this);
    pa_stream_set_underflow_callback(playback_, streamUnderflow, this);
    std::memset(&attr, 0xff, sizeof attr);
    attr.tlength = rate_ * latency.lengthMs / 1000 * speakers_.bytes();
    attr.minreq = block_ * speakers_.bytes();
    attr.prebuf = 0; // starts at once and plays silence, rather than stopping, when it runs dry
    failed = failed || pa_stream_connect_playback(playback_, out.name.c_str(), &attr,
                                                  (pa_stream_flags_t)(PA_STREAM_ADJUST_LATENCY | PA_STREAM_START_CORKED), nullptr, nullptr);
    if (failed) {
        g_warning("[audio] streams: %s", pa_strerror(pa_context_errno(context_)));
        destroyStreams();
        return;
    }
    status_.rate = rate_;
    notify(kStatus);
}

void Service::destroyStreams()
{
    pa_stream* streams[2] = {record_, playback_};
    record_ = playback_ = nullptr;
    recordReady_ = playbackReady_ = moving_ = false;
    corked_ = true;
    playbackSink_ = PA_INVALID_INDEX;
    armIdle(false);
    for (pa_stream* stream : streams) {
        if (!stream)
            continue;
        pa_stream_set_state_callback(stream, nullptr, nullptr);
        pa_stream_set_read_callback(stream, nullptr, nullptr);
        pa_stream_set_write_callback(stream, nullptr, nullptr);
        pa_stream_set_moved_callback(stream, nullptr, nullptr);
        pa_stream_set_underflow_callback(stream, nullptr, nullptr);
        if (PA_STREAM_IS_GOOD(pa_stream_get_state(stream)))
            pa_stream_disconnect(stream);
        pa_stream_unref(stream);
    }
    if (status_.rate) {
        status_.rate = 0;
        notify(kStatus);
    }
}

void Service::streamState(pa_stream* stream, void* data)
{
    auto* s = static_cast<Service*>(data);
    switch (pa_stream_get_state(stream)) {
    case PA_STREAM_READY:
        if (stream == s->record_) {
            s->recordReady_ = true;
            s->restartClock();
        }
        if (stream == s->playback_) {
            s->playbackReady_ = true;
            s->playbackSink_ = pa_stream_get_device_index(stream);
            auto own = s->inputs_.find(pa_stream_get_index(stream));
            if (own != s->inputs_.end())
                own->second.ours = true;
        }
        if (s->recordReady_ && s->playbackReady_)
            for (auto& entry : s->inputs_)
                entry.second.fresh = true;
        s->evaluate();
        break;
    case PA_STREAM_FAILED:
    case PA_STREAM_TERMINATED:
        if (stream == s->record_ || stream == s->playback_) {
            s->destroyStreams();
            s->evaluate();
        }
        break;
    default:
        break;
    }
}

// The null sink of PulseAudio renders ahead of time by its whole block, two
// seconds when nobody has asked for less, as it is right after its creation.
// What is played into it then waits for that time to pass: music would stop
// for up to two seconds on turning the effects on. Our capture stream has just
// asked for a short block; suspending and resuming the sink makes it start
// over with that one. PipeWire has no such clock to restart.
void Service::restartClock()
{
    const Sink* own = findSink(opt_.sinkName);
    if (!own || server_.find("PipeWire") != std::string::npos)
        return;
    done(pa_context_suspend_sink_by_index(context_, own->index, 1, nullptr, nullptr));
    done(pa_context_suspend_sink_by_index(context_, own->index, 0, nullptr, nullptr));
}

void Service::streamMoved(pa_stream* stream, void* data)
{
    auto* s = static_cast<Service*>(data);
    if (stream != s->playback_)
        return;
    s->playbackSink_ = pa_stream_get_device_index(stream);
    s->evaluate(); // moved onto our own sink it would feed itself
}

void Service::streamUnderflow(pa_stream*, void* data)
{
    auto* s = static_cast<Service*>(data);
    if (!s->corked_)
        s->dropouts_++;
}

void Service::movePlayback(const Sink& out)
{
    moving_ = true;
    pa_operation* op = pa_context_move_sink_input_by_index(context_, pa_stream_get_index(playback_), out.index, playbackMoved, this);
    if (!op)
        moving_ = false;
    done(op);
}

void Service::playbackMoved(pa_context*, int success, void* data)
{
    auto* s = static_cast<Service*>(data);
    s->moving_ = false;
    if (success || !s->playback_)
        return;
    // An output of another kind (a rate or a format it cannot take): start over on it.
    s->destroyStreams();
    s->evaluate();
}

void Service::updateActivity()
{
    const Sink* own = findSink(opt_.sinkName);
    bool playing = false;
    if (own)
        for (const auto& entry : inputs_)
            playing = playing || (entry.second.sink == own->index && !entry.second.corked && !entry.second.ours);
    if (playing) {
        armIdle(false);
        if (corked_)
            resume();
        setState(State::Running);
    } else if (!corked_) {
        // The time covers the tail of a reverb after the last sound.
        if (opt_.idleSeconds > 0)
            armIdle(true);
    } else {
        setState(State::Idle);
    }
}

void Service::resume()
{
    // What was recorded before the pause is old news.
    done(pa_stream_flush(record_, nullptr, nullptr));
    buffer_.drain();
    silent_ = 0;
    tail_ = 1;
    // The server asks for its whole buffer at the start. With silence in it
    // from the beginning it asks for one block at a time, at the pace of the
    // sound. Left to fill it out of what is captured, PulseAudio takes more
    // than arrives for a while and the sound breaks up once or twice.
    size_t room = pa_stream_writable_size(playback_);
    if (room != (size_t)-1) {
        for (room -= room % speakers_.bytes(); room > 0;) {
            const size_t part = std::min(room, zeros_.size() * sizeof(float));
            if (pa_stream_write(playback_, zeros_.data(), part, nullptr, 0, PA_SEEK_RELATIVE) < 0)
                break;
            room -= part;
        }
    }
    done(pa_stream_cork(record_, 0, nullptr, nullptr));
    done(pa_stream_cork(playback_, 0, nullptr, nullptr));
    corked_ = false;
}

// Nothing plays: with both streams stopped the program does not wake up and
// the sound card is free to sleep.
void Service::pause()
{
    if (!record_ || !playback_ || corked_)
        return;
    done(pa_stream_cork(record_, 1, nullptr, nullptr));
    done(pa_stream_cork(playback_, 1, nullptr, nullptr));
    done(pa_stream_flush(playback_, nullptr, nullptr));
    corked_ = true;
    load_ = 0.0f;
    setState(State::Idle);
}

void Service::armIdle(bool on)
{
    if (on == idleArmed_ || !loop_)
        return;
    idleArmed_ = on;
    pa_mainloop_api* api = pa_threaded_mainloop_get_api(loop_);
    if (!on) {
        if (idle_)
            api->time_restart(idle_, nullptr);
        return;
    }
    struct timeval at;
    pa_timeval_add(pa_gettimeofday(&at), (pa_usec_t)(opt_.idleSeconds * PA_USEC_PER_SEC));
    if (idle_)
        api->time_restart(idle_, &at);
    else
        idle_ = api->time_new(api, &at, idleTimer, this);
}

void Service::idleTimer(pa_mainloop_api*, pa_time_event*, const struct timeval*, void* data)
{
    auto* s = static_cast<Service*>(data);
    if (!s->idleArmed_)
        return;
    s->idleArmed_ = false;
    s->pause();
}

void Service::streamRead(pa_stream* stream, size_t, void* data)
{
    static_cast<Service*>(data)->read(stream);
}

void Service::streamWrite(pa_stream* stream, size_t bytes, void* data)
{
    static_cast<Service*>(data)->write(stream, bytes);
}

void Service::read(pa_stream* stream)
{
    while (pa_stream_readable_size(stream) > 0) {
        const void* data = nullptr;
        size_t bytes = 0;
        if (pa_stream_peek(stream, &data, &bytes) < 0 || bytes == 0)
            break;
        unsigned frames = (unsigned)(bytes / kFrame);
        if (!corked_) {
            if (data) {
                buffer_.write(static_cast<const float*>(data), frames, seconds());
            } else {
                // A hole: the server skipped that much.
                for (; frames; frames -= std::min(frames, 1024u))
                    buffer_.write(zeros_.data(), std::min(frames, 1024u), seconds());
            }
        }
        pa_stream_drop(stream);
    }
}

void Service::write(pa_stream* stream, size_t bytes)
{
    size_t frames = bytes / speakers_.bytes();
    const double now = seconds(), period = (double)block_ / rate_;
    float* block = work_.data();
    float peak = 0;
    for (unsigned k = 0; frames >= block_; k++, frames -= block_) {
        // The blocks of one request play one after another: each is read as
        // of the moment it will sound.
        const bool sound = buffer_.read(block, block_, now + k * period);
        if (sound && peakOf(block, block_ * 2) > 0)
            silent_ = 0;
        else
            silent_ += block_;
        float load = load_.load(std::memory_order_relaxed);
        if (silent_ <= rate_ || tail_ > 1e-6f) {
            const double t0 = seconds();
            engine_.process(block, block_);
            load += ((float)((seconds() - t0) / period) - load) * 0.05f;
            tail_ = peakOf(block, block_ * 2);
            peak = tail_ > peak ? tail_ : peak;
        } else {
            // A second of silence in and nothing left ringing: applications
            // that keep a stream open cost nothing while they are quiet.
            std::memset(block, 0, sizeof(float) * 2 * block_);
            load *= 0.95f;
        }
        load_.store(load, std::memory_order_relaxed);
        if (pa_stream_write(stream, speakers_.route(block,block_), (size_t)block_ * speakers_.bytes(), nullptr, 0, PA_SEEK_RELATIVE) < 0)
            break;
    }
    if (peak > peak_.load(std::memory_order_relaxed))
        peak_.store(peak, std::memory_order_relaxed);
}

// ------------------------------------------------------------ applications

bool Service::wanted(const Input& in) const
{
    // Streams of modules (loopbacks, echo cancelling) and calls are never
    // touched: a call needs its own path and no added delay.
    if (in.ours || in.client == PA_INVALID_INDEX || in.role == "phone")
        return false;
    if (!opt_.events && (in.role == "event" || in.role == "a11y"))
        return false;
    const bool listed = std::find(opt_.excluded.begin(), opt_.excluded.end(), in.id) != opt_.excluded.end();
    return opt_.onlyListed ? listed : !listed;
}

void Service::route(bool all)
{
    const Sink* own = findSink(opt_.sinkName);
    const Sink* out = pickOutput();
    if (!own || !opt_.route)
        return;
    for (auto& entry : inputs_) {
        Input& in = entry.second;
        // Only when it appears or the rules change: a stream the user moved
        // away by hand stays where they put it.
        if (!in.fresh && !all)
            continue;
        in.fresh = false;
        if (in.ours)
            continue;
        const bool want = wanted(in);
        if (want && in.sink != own->index)
            moveInput(in.index, own->index);
        else if (!want && in.sink == own->index && out)
            moveInput(in.index, out->index);
    }
}

// Before the sink goes, so no application is left to the mercy of the server.
void Service::release(const Sink* out)
{
    const Sink* own = findSink(opt_.sinkName);
    if (!own || !out || module_ == PA_INVALID_INDEX)
        return;
    for (auto& entry : inputs_) {
        Input& in = entry.second;
        if (in.sink == own->index && !in.ours) {
            moveInput(in.index, out->index);
            in.sink = out->index;
        }
        in.fresh = true;
    }
}

void Service::moveInput(uint32_t index, uint32_t sink)
{
    done(pa_context_move_sink_input_by_index(context_, index, sink, nullptr, nullptr));
}

} // namespace audio
