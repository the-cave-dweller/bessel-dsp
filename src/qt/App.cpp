#include "App.h"
#include "Files.h"
#include "I18n.h"
#include "Maps.h"
#include "Settings.h"
#include "Ui.h"
#include <QDesktopServices>
#include <QGuiApplication>
#include <QUrl>
#include <cmath>
#include <map>

App::App(GApplication* application, TextMap* texts, Ui* ui, QObject* parent)
    : QObject(parent), application_(application), texts_(texts), ui_(ui), language_(app::core().app.get("language"))
{
    QGuiApplication::setLayoutDirection(rtl() ? Qt::RightToLeft : Qt::LeftToRight);
    watches_.keys(app::core().app, {"language"}, [this] { languageMayHaveChanged(); });
    watches_.topic(app::Topic::Engine, [this] { engineSaid(); });
}

bool App::rtl() const { return i18n::rightToLeft(); }

void App::setVisible(bool visible)
{
    if (visible == visible_)
        return;
    visible_ = visible;
    Q_EMIT visibleChanged();
}

void App::languageMayHaveChanged()
{
    const std::string& now = app::core().app.get("language");
    if (now == language_)
        return;
    language_ = now;
    i18n::load(now);
    QGuiApplication::setLayoutDirection(rtl() ? Qt::RightToLeft : Qt::LeftToRight);
    texts_->refresh();
    Q_EMIT languageChanged();
}

// What the engine could not do is said once, not on every new stream.
void App::engineSaid()
{
    static std::map<std::string, gint64> said;
    const jdsp::Event& e = app::core().event();
    auto text = [](const char* key) { return QString::fromUtf8(i18n::t(key)); };
    switch (e.kind) {
    case jdsp::EventKind::FileMissing: {
        const gint64 now = g_get_monotonic_time();
        auto it = said.find(e.file);
        if (it != said.end() && now - it->second < 600 * G_USEC_PER_SEC)
            break;
        said[e.file] = now;
        ui_->toast(QString::fromStdString(i18n::tf("x_file_missing", {files::stem(e.file)})));
        break;
    }
    case jdsp::EventKind::ConvolverError:
        ui_->toast(text(e.text == "params" ? "message_convolver_advimp_invalid" : "message_irs_corrupt"));
        break;
    case jdsp::EventKind::DdcError:
        ui_->toast(text("message_vdc_corrupt"));
        break;
    case jdsp::EventKind::LiveprogResult:
        if (e.code <= 0 && !editing_)
            ui_->toast(text("message_liveprog_compile_fail")
                       + (e.text.empty() ? QString() : QString::fromStdString("\n" + files::stem(e.file) + ": " + e.text)));
        break;
    default:
        break;
    }
}

QString App::tf(const QString& text, const QVariantList& arguments) const
{
    std::string a[4]; // no text has more
    for (qsizetype i = 0; i < arguments.size() && i < 4; i++) {
        const QVariant& v = arguments[i];
        a[i] = v.typeId() == QMetaType::Double ? app::formatNumber(v.toDouble()) : v.toString().toStdString();
    }
    return QString::fromStdString(i18n::tf(text.toStdString().c_str(), {a[0], a[1], a[2], a[3]}));
}

QString App::number(double value, int digits) const { return QString::fromStdString(app::formatNumber(value, digits)); }

QString App::fixed(double value, int digits) const { return QString::number(value, 'f', std::clamp(digits, 0, 9)); }

double App::typed(const QString& text) const
{
    double value = 0;
    const std::string plain = QString(text).replace(QLatin1Char(','), QLatin1Char('.')).toStdString();
    return jdsp::parseNumber(plain, value) && std::isfinite(value) ? value : std::nan("");
}

QString App::stem(const QString& file) const { return QString::fromStdString(files::stem(file.toStdString())); }

void App::revert() { app::core().revert(); }
void App::restartAudio() { app::core().restartAudio(); }
void App::quit() { g_application_quit(application_); }
void App::openLink(const QString& address) { QDesktopServices::openUrl(QUrl(address)); }
void App::openFolder(const QString& path) { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); }
