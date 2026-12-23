#include "AutoEqBridge.h"
#include "Archive.h"
#include "AutoEq.h"
#include "Files.h"
#include "I18n.h"
#include "Ui.h"
#include <QFile>
#include <QFileInfo>
#include <algorithm>
#include <gio/gio.h>

namespace {

QString text(const char* key) { return QString::fromUtf8(i18n::t(key)); }

bool readFile(const QString& path, std::string& data)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    data = file.readAll().toStdString();
    return true;
}

std::string label(const QString& path) { return files::stem(QFileInfo(path).fileName().toStdString()); }

} // namespace

AutoEqBridge::AutoEqBridge(Ui* ui, QObject* parent) : QObject(parent), ui_(ui)
{
    writing_.setSingleShot(true);
    writing_.setInterval(200);
    connect(&writing_, &QTimer::timeout, this, [this] {
        if (applied() && !vdc_.empty() && vdc_ != written_)
            play();
    });
}

// The window may be closed with the screen open.
AutoEqBridge::~AutoEqBridge() { close(); }

void AutoEqBridge::open()
{
    close();
    open_ = std::make_shared<bool>(true);
    watches_ = std::make_unique<Watches>();
    watches_->keys(app::core().app, {"autoeq_gain", "autoeq_filters"}, [this] { compute(); });
    watches_->keys(app::core().dsp, {"ddc_enable", "ddc_file"}, [this] { settle(); });
    reload();
}

void AutoEqBridge::close()
{
    if (!open_)
        return;
    open_.reset();
    watches_.reset();
    // What the sliders left pending is written now: the page goes, the sound stays.
    if (writing_.isActive()) {
        writing_.stop();
        if (applied() && !vdc_.empty() && vdc_ != written_)
            play();
    }
    fitting_ = again_ = false;
    measured_ = target_ = {};
    result_ = {};
    vdc_.clear();
    written_.clear();
}

QString AutoEqBridge::state() const
{
    if (measured_.empty())
        return QStringLiteral("empty");
    if (target_.empty())
        return QStringLiteral("notarget");
    if (ready())
        return QStringLiteral("ready");
    return fitting_ ? QStringLiteral("working") : QStringLiteral("nodata");
}

bool AutoEqBridge::applied() const { return autoeq::applied(app::core()); }

// --------------------------------------------------------------- the fit
// It takes a moment on a phone: it runs on another thread, one at a time,
// and the last request is the one that stays.
struct AutoEqBridge::Fit {
    AutoEqBridge* bridge;
    std::weak_ptr<bool> open;
    autoeq::Curve measured, target;
    autoeq::Options options;
    autoeq::Result result;
    std::string vdc;
};

void AutoEqBridge::compute()
{
    if (!open_)
        return;
    if (fitting_) {
        again_ = true;
        return;
    }
    const app::Store& prefs = app::core().app;
    auto* fit = new Fit{this, open_, measured_, target_, {}, {}, {}};
    fit->options.maxGain = std::clamp(prefs.num("autoeq_gain"), 0.0, 12.0);
    fit->options.filters = std::clamp(static_cast<int>(prefs.num("autoeq_filters")), 3, 20);
    fitting_ = true;
    again_ = false;
    GTask* task = g_task_new(nullptr, nullptr, [](GObject*, GAsyncResult* result, gpointer) {
        auto* done = static_cast<Fit*>(g_task_get_task_data(G_TASK(result)));
        if (!done->open.expired())
            done->bridge->fitted(*done);
    }, nullptr);
    g_task_set_task_data(task, fit, [](gpointer data) { delete static_cast<Fit*>(data); });
    g_task_run_in_thread(task, [](GTask* running, gpointer, gpointer data, GCancellable*) {
        auto* f = static_cast<Fit*>(data);
        f->result = autoeq::correct(f->measured, f->target, f->options);
        if (f->result.good)
            f->vdc = autoeq::toVdc(f->result.filters, f->result.preamp);
        g_task_return_boolean(running, TRUE);
    });
    g_object_unref(task);
    settle();
}

void AutoEqBridge::fitted(Fit& fit)
{
    fitting_ = false;
    result_ = std::move(fit.result);
    vdc_ = std::move(fit.vdc);
    if (again_)
        compute();
    settle();
}

void AutoEqBridge::settle()
{
    // What is playing follows the sliders, without a write for every step of them.
    if (applied() && ready() && !fitting_ && !writing_.isActive() && vdc_ != written_)
        writing_.start();
    Q_EMIT changed();
}

void AutoEqBridge::play()
{
    std::string error;
    if (!autoeq::refresh(app::core(), vdc_, &error)) {
        ui_->toast(QString::fromStdString(error));
        return;
    }
    written_ = vdc_;
}

// ------------------------------------------------- measurement and target
void AutoEqBridge::reload()
{
    if (!open_)
        return;
    autoeq::loadMeasured(measured_);
    loadTarget();
}

// The target of the choice: the one the measurement came with, a file of
// the user, or one of AutoEq, downloaded once and kept.
void AutoEqBridge::loadTarget()
{
    if (!open_)
        return;
    if (autoeq::loadTarget(app::core(), target_) == autoeq::Target::Download) {
        const std::string chosen = app::core().app.get("autoeq_target");
        const std::weak_ptr<bool> open = open_;
        download_.get(autoeq::targetAddress(chosen), [this, open, chosen](const std::string& body, const QString& error) {
            if (open.expired() || app::core().app.get("autoeq_target") != chosen)
                return;
            if (!autoeq::keepTarget(chosen, body)) {
                Q_EMIT targetFailed(error);
                return;
            }
            autoeq::loadTarget(app::core(), target_);
            compute();
        });
    }
    compute();
}

bool AutoEqBridge::measurementFrom(const QString& path)
{
    std::string data;
    if (!readFile(path, data) || !autoeq::setHeadphones(app::core(), label(path), "", data))
        return false;
    reload();
    return true;
}

bool AutoEqBridge::targetFrom(const QString& path)
{
    std::string data;
    if (!readFile(path, data) || !autoeq::setTargetFile(app::core(), label(path), data))
        return false;
    loadTarget();
    return true;
}

bool AutoEqBridge::hasOwnTarget() const { return autoeq::hasOwnTarget(); }

QStringList AutoEqBridge::targets() const
{
    QStringList names;
    for (const std::string& name : autoeq::targets())
        names << QString::fromStdString(name);
    return names;
}

void AutoEqBridge::chooseTarget(const QString& name)
{
    app::core().app.set("autoeq_target", name.toStdString());
    loadTarget();
}

// --------------------------------------------------------- the correction
void AutoEqBridge::toggle()
{
    if (applied()) {
        autoeq::stop(app::core());
        ui_->toast(text("x_autoeq_stopped"));
        return;
    }
    if (vdc_.empty())
        return;
    const std::string applying = vdc_;
    std::string error;
    if (!autoeq::apply(app::core(), applying, &error)) {
        ui_->toast(QString::fromStdString(error));
        return;
    }
    written_ = applying;
    ui_->toast(text(app::core().dsp.flag("powered_on") ? "x_autoeq_applied" : "x_autoeq_applied_off"));
}

QString AutoEqBridge::profileName() const { return QString::fromStdString(autoeq::profileName(app::core())); }
QString AutoEqBridge::safeName(const QString& typed) const { return QString::fromStdString(archive::safeName(typed.toStdString())); }
bool AutoEqBridge::profileExists(const QString& name) const { return files::exists("DDC", name.toStdString() + ".vdc"); }

void AutoEqBridge::saveProfile(const QString& name)
{
    if (vdc_.empty())
        return;
    std::string error;
    const std::string safe = name.toStdString();
    if (autoeq::saveProfile(app::core(), safe, vdc_, &error))
        ui_->toast(QString::fromStdString(i18n::tf("x_autoeq_saved", {safe})));
    else
        ui_->toast(QString::fromStdString(error));
}

void AutoEqBridge::exportProfile()
{
    if (vdc_.empty())
        return;
    Ui* ui = ui_;
    ui_->saveFile(profileName() + QStringLiteral(".vdc"), QByteArray::fromStdString(vdc_), [ui](bool saved) {
        if (saved)
            ui->toast(text("x_saved"));
    });
}
