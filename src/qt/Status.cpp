#include "Status.h"
#include "App.h"
#include "I18n.h"
#include <algorithm>
#include <cmath>

namespace {

std::string nameOf(const audio::Output& o)
{
    const std::string name = o.description.empty() ? o.name : o.description;
    return o.portDescription.empty() ? name : o.portDescription + " · " + name;
}

} // namespace

Status::Status(App* app, QObject* parent) : QObject(parent), app_(app), now_(app::core().status())
{
    timer_.setInterval(100);
    connect(&timer_, &QTimer::timeout, this, &Status::meter);
    connect(app_, &App::visibleChanged, this, &Status::measure);
    connect(app_, &App::languageChanged, this, &Status::changed);
    watches_.topic(app::Topic::Status, [this] { refresh(); });
    watches_.topic(app::Topic::Outputs, [this] { Q_EMIT outputsChanged(); });
    watches_.keys(app::core().app, {"profiles"}, [this] { Q_EMIT changed(); });
    measure();
}

void Status::refresh()
{
    now_ = app::core().status();
    Q_EMIT changed();
    measure();
}

void Status::measure()
{
    const bool moving = now_.state == audio::State::Running && app_->visible();
    if (moving == timer_.isActive())
        return;
    if (moving) {
        timer_.start();
        return;
    }
    timer_.stop();
    level_ = 0;
    load_.clear();
    Q_EMIT metered();
}

void Status::meter()
{
    const audio::Meter m = app::core().meter();
    const double db = m.peak > 0 ? 20 * std::log10(static_cast<double>(m.peak)) : -99;
    level_ = std::clamp((db + 60) / 60, 0.0, 1.0);
    load_ = QString::number(static_cast<double>(m.load) * 100, 'f', m.load < 0.1f ? 1 : 0) + QStringLiteral("\u00a0%\n") + (db<=-99 ? QStringLiteral("−∞") : QString::number(db,'f',1)) + QStringLiteral(" dBFS");
    Q_EMIT metered();
}

QString Status::state() const
{
    switch (now_.state) {
    case audio::State::Off: return QStringLiteral("off");
    case audio::State::Connecting: return QStringLiteral("connecting");
    case audio::State::NoOutput: return QStringLiteral("nooutput");
    case audio::State::Idle: return QStringLiteral("idle");
    case audio::State::Running: return QStringLiteral("running");
    case audio::State::Failed: return QStringLiteral("failed");
    }
    return {};
}

QString Status::text() const
{
    std::string text;
    switch (now_.state) {
    case audio::State::Off: text = i18n::t("x_state_off"); break;
    case audio::State::Connecting: text = i18n::t("x_state_connecting"); break;
    case audio::State::NoOutput: text = i18n::t("x_state_no_output"); break;
    case audio::State::Idle: text = i18n::t("x_state_idle"); break;
    case audio::State::Failed: text = i18n::t("x_state_failed"); break;
    case audio::State::Running:
        text = i18n::t("x_state_running");
        if (now_.rate)
            text += " · " + app::formatNumber(now_.rate / 1000.0, 1) + " kHz";
        break;
    }
    if (app::core().app.flag("profiles"))
        text = std::string(i18n::t("device_profile_status")) + " · " + text;
    return QString::fromStdString(text);
}

QString Status::output() const
{
    const std::string name = nameOf(now_.output);
    return QString::fromStdString(name.empty() ? i18n::t("x_no_outputs") : name);
}

QVariantList Status::outputs() const
{
    QVariantList out;
    for (const audio::Output& o : app::core().outputs())
        out.append(QVariantMap{{"name", QString::fromStdString(o.name)}, {"id", QString::fromStdString(o.id())},
                               {"text", QString::fromStdString(nameOf(o))}, {"icon", iconOf(o.kind)}, {"kind", QString::fromStdString(o.kind)},
                               {"rate", static_cast<int>(o.rate)}, {"isDefault", o.isDefault}});
    return out;
}

QString Status::iconOf(const std::string& kind)
{
    if (kind == "headphones") return QStringLiteral("headphones");
    if (kind == "bluetooth") return QStringLiteral("bluetooth");
    if (kind == "hdmi") return QStringLiteral("settings_input_hdmi");
    if (kind == "speaker") return QStringLiteral("speaker");
    if (kind == "usb") return QStringLiteral("usb");
    return QStringLiteral("device_unknown");
}
