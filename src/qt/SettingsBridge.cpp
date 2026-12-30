#include "SettingsBridge.h"
#include "Archive.h"
#include "DesktopConf.h"
#include "I18n.h"
#include "Paths.h"
#include "Themes.h"
#include "Ui.h"
#include <QClipboard>
#include <QColor>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <memory>

namespace {

QString text(const char* key) { return QString::fromUtf8(i18n::t(key)); }
QString filled(const char* key, const std::string& argument) { return QString::fromStdString(i18n::tf(key, {argument})); }

const char* restoreProblem(int error)
{
    switch (static_cast<archive::Error>(error)) {
    case archive::Error::NotBackup: return "x_error_not_backup";
    case archive::Error::Io: return "x_error_io";
    default: return "x_error_corrupt";
    }
}

std::vector<std::string> plain(const QStringList& list)
{
    std::vector<std::string> out;
    for (const QString& item : list)
        out.push_back(item.toStdString());
    return out;
}

} // namespace

SettingsBridge::SettingsBridge(Ui* ui, QObject* parent) : QObject(parent), ui_(ui)
{
    // The core changes of profile before it tells anybody else.
    watches_.topic(app::Topic::Status, [this] {
        Q_EMIT codecChanged();
        Q_EMIT profilesChanged();
        Q_EMIT reportChanged();
    });
    watches_.topic(app::Topic::Outputs, [this] {
        Q_EMIT outputsChanged();
        Q_EMIT profilesChanged();
        Q_EMIT reportChanged();
    });
    watches_.keys(app::core().app, {"profiles"}, [this] { Q_EMIT profilesChanged(); });
}

QVariantMap SettingsBridge::codec() const
{
    const auto list = app::core().status().codecs;
    QVariantList choices;
    for (const auto& item : list.choices)
        choices.append(QVariantMap{{"value", QString::fromStdString(item.first)}, {"text", QString::fromStdString(item.second)}});
    return {{"device", QString::fromStdString(list.device)}, {"choices", choices},
            {"preferred", QString::fromStdString(list.preferred)}, {"active", QString::fromStdString(list.label())},
            {"failed", list.failed}};
}

void SettingsBridge::selectCodec(const QString& device, const QString& value)
{
    app::core().selectCodec(device.toStdString(), value.toStdString());
}

QVariantList SettingsBridge::outputs() const
{
    QVariantList out;
    for (const audio::Output& o : app::core().outputs())
        out.append(QVariantMap{{"name", QString::fromStdString(o.name)}, {"text", QString::fromStdString(o.description)},
                               {"port", QString::fromStdString(o.portDescription)}});
    return out;
}

QVariantList SettingsBridge::languages() const
{
    QVariantList out;
    for (const auto& language : i18n::languages())
        out.append(QVariantMap{{"value", QString::fromStdString(language.first)}, {"text", QString::fromStdString(language.second)}});
    return out;
}

QString SettingsBridge::library() const { return QString::fromStdString(paths::library()); }
bool SettingsBridge::desktopFound() const { return !desktopconf::folder().empty(); }

QVariantList SettingsBridge::swatches(bool dark) const
{
    QVariantList out;
    for (const ui::Theme& theme : ui::kThemes) {
        const ui::Palette& p = dark ? theme.dark : theme.light;
        out.append(QVariantMap{{"id", theme.id}, {"title", theme.title}, {"primary", QColor(p.primary)}, {"container", QColor(p.primaryContainer)},
                               {"surface", QColor(p.surface)}, {"outline", QColor(p.outline)}});
    }
    return out;
}

// ------------------------------------------------------------- profiles
QVariantList SettingsBridge::profiles() const
{
    QVariantList out;
    for (const app::Profile& p : app::core().profiles())
        out.append(QVariantMap{{"id", QString::fromStdString(p.id)}, {"name", QString::fromStdString(p.name)}, {"active", p.active}});
    return out;
}

void SettingsBridge::profileMenu()
{
    ui_->ask(text("x_profiles_manage"), text("x_profiles_manage_text"),
             {{"", text("x_cancel"), 0}, {"copy", text("device_profile_manage_copy"), 0}, {"delete", text("device_profile_manage_delete"), 2}},
             Ui::TextFn([this](const QString& answer) {
                 if (answer == QLatin1String("copy"))
                     copyProfile();
                 else if (answer == QLatin1String("delete"))
                     deleteProfiles();
             }));
}

void SettingsBridge::copyProfile()
{
    const std::vector<app::Profile> all = app::core().profiles();
    if (all.size() < 2) {
        ui_->toast(text("device_profile_manage_copy_select_no_target"));
        return;
    }
    Ui::Options sources;
    for (const app::Profile& p : all)
        sources.push_back({QString::fromStdString(p.id), QString::fromStdString(p.name), {}});
    ui_->choose(text("device_profile_manage_copy_select"), sources, {}, Ui::TextFn([this](const QString& from) {
        Ui::Options targets;
        for (const app::Profile& p : app::core().profiles())
            if (p.id != from.toStdString())
                targets.push_back({QString::fromStdString(p.id), QString::fromStdString(p.name), {}});
        ui_->chooseMany(text("device_profile_manage_paste_select"), targets, text("paste"),
                        std::function<void(const QStringList&)>([this, from](const QStringList& to) {
                            if (to.isEmpty())
                                return;
                            app::core().copyProfile(from.toStdString(), plain(to));
                            ui_->toast(text("x_copied"));
                        }));
    }));
}

void SettingsBridge::deleteProfiles()
{
    Ui::Options options;
    for (const app::Profile& p : app::core().profiles())
        options.push_back({QString::fromStdString(p.id), QString::fromStdString(p.name), {}});
    if (options.empty()) {
        ui_->toast(text("x_no_profiles"));
        return;
    }
    ui_->chooseMany(text("x_profiles_delete"), options, text("delete"), std::function<void(const QStringList&)>([this](const QStringList& ids) {
        if (ids.isEmpty())
            return;
        app::core().deleteProfiles(plain(ids));
        Q_EMIT profilesChanged(); // the core has no topic for it
        ui_->toast(text("x_deleted"));
    }));
}

// --------------------------------------------------------------- backup
void SettingsBridge::backup()
{
    auto data=app::core().makeBackup();
    if (data.empty()) { ui_->inform(text("backup_create"),text("x_studio_backup_failed")); return; }
    ui_->saveFile(QString::fromStdString(archive::backupName()), QByteArray::fromStdString(data),
                  std::function<void(bool)>([this](bool saved) {
                      if (saved)
                          ui_->toast(text("x_backup_saved"));
                  }));
}

void SettingsBridge::restore()
{
    ui_->openFiles(text("backup_restore"), {QStringLiteral(".gz"), QStringLiteral(".tar")}, false,
                   std::function<void(const QStringList&)>([this](const QStringList& paths) {
                       if (!paths.isEmpty())
                           restoreFrom(paths.first());
                   }));
}

void SettingsBridge::restoreFrom(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        ui_->inform(text("backup_restore"), text("x_error_corrupt"));
        return;
    }
    const auto bytes = std::make_shared<std::string>(file.readAll().toStdString());
    ui_->ask(text("backup_restore"), filled("x_restore_text", QFileInfo(path).fileName().toStdString()),
             {{"", text("x_cancel"), 0}, {"merge", text("x_restore_merge"), 0}, {"clean", text("x_restore_clean"), 2}},
             Ui::TextFn([this, bytes](const QString& answer) {
                 if (answer.isEmpty())
                     return;
                 int files = 0;
                 const int error = app::core().restoreBackup(*bytes, answer == QLatin1String("clean"), &files);
                 if (error)
                     ui_->inform(text("backup_restore"), text(restoreProblem(error)));
                 else
                     ui_->toast(filled("x_restore_done", std::to_string(files)));
             }));
}

void SettingsBridge::bringDesktop()
{
    int presets = 0, files = 0;
    app::core().bringDesktop(i18n::t("x_desktop_title"), &presets, &files);
    ui_->toast(presets || files ? QString::fromStdString(i18n::tf("x_desktop_done", {std::to_string(presets), std::to_string(files)}))
                                : text("x_desktop_nothing"));
}

void SettingsBridge::repair()
{
    ui_->confirm(text("troubleshooting_repair_assets"), text("x_repair_text"),
                 Ui::Fn([this] { ui_->toast(filled("x_repaired", std::to_string(app::core().repairAssets()))); }));
}

// --------------------------------------------------------------- report
QString SettingsBridge::report() const { return QString::fromStdString(app::core().report()); }

void SettingsBridge::saveReport()
{
    ui_->saveFile(QStringLiteral("bessel-dsp-report.txt"), report().toUtf8(), std::function<void(bool)>([this](bool saved) {
        if (saved)
            ui_->toast(text("x_saved"));
    }));
}

void SettingsBridge::copyReport()
{
    QGuiApplication::clipboard()->setText(report());
    ui_->toast(text("success"));
}
