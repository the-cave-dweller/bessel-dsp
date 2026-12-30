#include "App.h"
#include <QPointer>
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
    auto dirty=[this]{ mode_=0; ++revision_; Q_EMIT studioChanged(); };
    watches_.keys(app::core().dsp,{},dirty);
    watches_.topic(app::Topic::Status,dirty);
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

QString App::studioSummary(const QString& key) const
{
    return QString::fromStdString(studio::summary(key.toStdString()));
}
void App::earEditor(const QString& key,const QString& title)
{
    if (key!="ear_left" && key!="ear_right") return;
    auto k=key.toStdString();
    ui_->prompt(title,QString::fromStdString(app::core().dsp.get(k)),i18n::t("x_studio_earhint"),
        [](const QString& value){
            std::string out;
            return studio::parseEar(value.toStdString(),out)?QString():QString::fromUtf8(i18n::t("x_studio_invalid"));
        },[k](const QString& value){
            std::string out;
            if (studio::parseEar(value.toStdString(),out)) app::core().dsp.set(k,out);
        },true);
}
QVariantMap App::studioPlot(bool draw) const
{
    auto& s=app::core().dsp;
    QVariantMap data{{"bank",s.bankB()},{"undo",s.canUndo()},{"redo",s.canRedo()},{"busy",measuring_},{"mode",mode_}};
    if (!draw) return data;
    auto p=mode_?plot_:studio::preview(s.values(),studio::rate(),studio::block());
    auto& curves=mode_==2?p.phase:mode_==3?p.delay:p.db;
    double limit=mode_==2?180:mode_==3?10:12;
    for (int ch=0;ch<2;ch++) {
        QVariantList values;
        for (double v:curves[ch]) {
            if (std::isfinite(v)) limit=std::max(limit,std::min(mode_==3?200.:36.,std::ceil(std::abs(v))));
            values.append(v);
        }
        if (!ch || curves[0]!=curves[1]) data[ch?"right":"left"]=values;
    }
    data["limit"]=limit;
    std::string name=i18n::t(!mode_?"x_studio_target":mode_==1?"x_studio_mag":mode_==2?"x_studio_phase":"x_studio_delay");
    name+="  ·  "+(mode_?std::to_string(studio::rate())+" Hz":p.label);
    if (mode_>=2) name+=mode_==2?"  (°)":"  (ms)";
    if (mode_<2) name+="  ·  "+app::formatNumber(p.peak,1)+" dB";
    data["caption"]=QString::fromStdString(name);
    return data;
}
void App::studioAction(const QString& action)
{
    auto& s=app::core().dsp;
    using i18n::t;
    if (action=="undo" || action=="redo") s.history(action=="undo"?-1:1);
    else if (action=="A" || action=="B") s.selectBank(action=="B");
    else if (action=="head") studio::headroom();
    else if (action=="target") mode_=0;
    else if (action=="copy") { s.copyBank(); ui_->toast(t("x_studio_copied")); }
    else if (action=="match") ui_->toast(t(studio::match()?"x_studio_matched":"x_studio_need"));
    else if (action=="vst") ui_->prompt(t("x_studio_vst"),QString::fromStdString(app::core().pluginPath()),t("x_studio_trusted"),Ui::Check{},[this](const QString& path){
        if (!app::core().setPlugin(path.toStdString())) ui_->toast(i18n::t("x_studio_vsterror"));
    });
    else if (action=="help") ui_->inform(t("x_studio_more"),t("x_studio_help"));
    else if (!measuring_ && (action=="phase" || action=="mag" || action=="delay" || action=="bench")) {
        measuring_=true; ui_->toast(t("x_studio_busy"));
        studio::analyze(action=="bench",[self=QPointer<App>(this),action,rev=revision_](studio::Plot p,std::string out) {
            if (!self) return;
            self->measuring_=false;
            if (!out.empty()) {
                if (action=="bench") out=std::string(t("x_studio_benchtext"))+"\n\n"+out;
                self->ui_->inform(t("x_studio_more"),QString::fromStdString(out));
            } else if (rev==self->revision_) {
                self->plot_=std::move(p);
                self->mode_=action=="mag"?1:action=="phase"?2:3;
            }
            Q_EMIT self->studioChanged();
        });
    }
    Q_EMIT studioChanged();
}
