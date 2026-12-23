#include "Library.h"
#include "Archive.h"
#include "Files.h"
#include "I18n.h"
#include "Ui.h"
#include <QDesktopServices>
#include <QQmlEngine>
#include <QSet>
#include <QUrl>
#include <algorithm>

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }
QString t(const char* key) { return QString::fromUtf8(i18n::t(key)); }
QString tf(const char* key, const std::string& argument) { return q(i18n::tf(key, {argument})); }

const char* settingOf(const std::string& folder)
{
    if (folder == "Convolver") return "convolver_file";
    if (folder == "DDC") return "ddc_file";
    if (folder == "Liveprog") return "liveprog_file";
    return nullptr;
}

QStringList extensionsOf(const std::string& folder)
{
    QStringList out;
    for (const auto& library : archive::libraries())
        if (folder == library.folder)
            for (const char* extension : library.extensions)
                out << QString::fromUtf8(extension);
    return out;
}

// Whether another file of the folder already has the name, capitals aside.
bool taken(const std::vector<std::string>& names, const std::string& name)
{
    const QString wanted = q(name).toLower();
    return std::any_of(names.begin(), names.end(), [&](const std::string& other) { return q(other).toLower() == wanted; });
}

// `except`: the file that is being renamed, which may keep its name.
Ui::Check nameCheck(const std::string& folder, const std::string& extension, const std::string& except = {})
{
    std::vector<std::string> names = files::list(folder);
    names.erase(std::remove(names.begin(), names.end(), except), names.end());
    return [names, extension](const QString& typed) {
        const std::string name = archive::safeName(typed.toStdString());
        return name.empty() ? t("x_name_needed") : taken(names, name + extension) ? t("filelibrary_file_exists") : QString();
    };
}

} // namespace

// ------------------------------------------------------------------ files
Library::Library(Ui* ui, QObject* parent) : QObject(parent), ui_(ui)
{
    static const int type = qmlRegisterType<FileList>("JamesDSP.Library", 1, 0, "FileList");
    Q_UNUSED(type)
}

// A file that a setting points to keeps being the chosen one under its new name.
void Library::follow(const std::string& folder, const std::string& from, const std::string& to)
{
    app::Store& dsp = app::core().dsp;
    if (const char* key = settingOf(folder))
        if (dsp.get(key) == from)
            dsp.set(key, to);
    Q_EMIT moved(q(from), q(to));
}

void Library::rename(const QString& folderName, const QString& fileName)
{
    const std::string folder = folderName.toStdString(), file = fileName.toStdString(), name = files::stem(file), ext = files::extension(file);
    ui_->prompt(t("filelibrary_context_rename"), q(name), t("filelibrary_new_file_name"), nameCheck(folder, ext, file),
                [this, folder, file, name, ext](const QString& typed) {
                    const std::string to = archive::safeName(typed.toStdString());
                    if (to == name)
                        return;
                    std::string error;
                    if (files::rename(folder, file, to + ext, &error)) {
                        follow(folder, folder + "/" + file, folder + "/" + to + ext);
                        ui_->toast(tf("filelibrary_renamed", to));
                    } else {
                        ui_->toast(q(error));
                    }
                    app::core().filesChanged(folder);
                });
}

void Library::duplicate(const QString& folderName, const QString& fileName)
{
    const std::string folder = folderName.toStdString(), file = fileName.toStdString(), ext = files::extension(file);
    ui_->prompt(t("filelibrary_context_duplicate"), q(files::stem(file)), t("filelibrary_new_file_name"), nameCheck(folder, ext),
                [this, folder, file, ext](const QString& typed) {
                    std::string error;
                    if (!files::copy(folder, file, archive::safeName(typed.toStdString()) + ext, &error))
                        ui_->toast(q(error));
                    app::core().filesChanged(folder);
                });
}

void Library::remove(const QString& folderName, const QString& fileName)
{
    const std::string folder = folderName.toStdString(), file = fileName.toStdString(), name = files::stem(file);
    ui_->confirm(t("x_delete_title"), tf("x_delete_file", name), [this, folder, file, name] {
        std::string error;
        if (files::remove(folder, file, &error)) {
            follow(folder, folder + "/" + file, "");
            ui_->toast(tf("filelibrary_deleted", name));
        } else {
            ui_->toast(q(error));
        }
        app::core().filesChanged(folder);
    }, t("delete"), true);
}

void Library::saveCopy(const QString& folder, const QString& file)
{
    std::string data;
    if (files::read(folder.toStdString(), file.toStdString(), data))
        ui_->saveFile(file, QByteArray::fromStdString(data));
}

void Library::importFiles(const QString& folderName)
{
    const std::string folder = folderName.toStdString();
    ui_->openFiles(t("action_import"), extensionsOf(folder), true, [this, folder](const QStringList& paths) {
        int added = 0;
        QStringList refused;
        for (const QString& path : paths) {
            if (files::import(folder, path.toStdString()).empty())
                refused << path.section(QLatin1Char('/'), -1);
            else
                added++;
        }
        if (!refused.isEmpty())
            ui_->inform(t("filelibrary_unsupported_format_title"), refused.join(QLatin1Char('\n')));
        if (added) {
            app::core().filesChanged(folder);
            ui_->toast(tf("x_imported", std::to_string(added)));
        }
    });
}

void Library::openFolder(const QString& folder) { QDesktopServices::openUrl(QUrl::fromLocalFile(q(files::path(folder.toStdString())))); }

// ---------------------------------------------------------------- presets
void Library::newPreset()
{
    const Ui::Check check = [](const QString& typed) { return archive::safeName(typed.toStdString()).empty() ? t("x_name_needed") : QString(); };
    ui_->prompt(t("filelibrary_context_new_preset_long"), {}, t("filelibrary_new_file_name"), check, [this](const QString& typed) {
        const std::string name = archive::safeName(typed.toStdString());
        const bool exists = taken(files::list("Presets"), name + ".tar");
        auto save = [this, name, exists] {
            std::string error;
            if (app::core().savePreset(name, &error))
                ui_->toast(tf(exists ? "filelibrary_preset_overwritten" : "filelibrary_preset_created", name));
            else
                ui_->toast(t("filelibrary_preset_save_failed") + QLatin1String(": ") + q(error));
        };
        if (exists)
            ui_->confirm(t("filelibrary_file_exists"), tf("x_overwrite_preset", name), save);
        else
            save();
    });
}

bool Library::loadPreset(const QString& file)
{
    const std::string name = file.toStdString();
    if (!app::core().loadPreset(name)) {
        ui_->inform(t("filelibrary_corrupted_title"), tf("filelibrary_preset_load_failed", files::stem(name)));
        return false;
    }
    ui_->toast(tf("filelibrary_preset_loaded", files::stem(name)));
    return true;
}

void Library::overwritePreset(const QString& file)
{
    const std::string name = files::stem(file.toStdString());
    ui_->confirm(t("x_overwrite_title"), tf("x_overwrite_preset", name), [this, name] {
        std::string error;
        ui_->toast(app::core().savePreset(name, &error) ? tf("filelibrary_preset_overwritten", name) : q(error));
    });
}

// ---------------------------------------------------------------- scripts
void Library::newScript()
{
    ui_->prompt(t("x_new_script"), {}, t("filelibrary_new_file_name"), nameCheck("Liveprog", ".eel"), [this](const QString& typed) {
        std::string name = archive::safeName(typed.toStdString());
        if (files::extension(name) == ".eel")
            name = files::stem(name);
        std::string error;
        if (!files::write("Liveprog", name + ".eel", "desc: " + name + "\n\n@init\n\n@sample\n", false, &error)) {
            ui_->toast(q(error));
            return;
        }
        app::core().filesChanged("Liveprog");
        Q_EMIT scriptMade(q(name + ".eel"));
    });
}

// ------------------------------------------------------------------- list
namespace {
enum Role { File = Qt::UserRole };
}

FileList::FileList(QObject* parent) : QAbstractListModel(parent)
{
    watches_.topic(app::Topic::Files, [this] {
        if (app::core().folder() == folder_.toStdString())
            read();
    });
}

int FileList::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : count(); }

QVariant FileList::data(const QModelIndex& index, int role) const
{
    return role == File && index.row() >= 0 && index.row() < count() ? QVariant(shown_[index.row()]) : QVariant();
}

QHash<int, QByteArray> FileList::roleNames() const { return {{File, "file"}}; }

void FileList::setFolder(const QString& folder)
{
    if (folder == folder_)
        return;
    folder_ = folder;
    Q_EMIT folderChanged();
    read();
}

void FileList::setWanted(const QString& wanted)
{
    if (wanted == wanted_)
        return;
    wanted_ = wanted;
    Q_EMIT wantedChanged();
    show();
}

void FileList::setNone(bool none)
{
    if (none == none_)
        return;
    none_ = none;
    Q_EMIT noneChanged();
    show();
}

void FileList::read()
{
    names_.clear();
    for (const std::string& name : files::list(folder_.toStdString()))
        names_ << q(name);
    Q_EMIT totalChanged();
    show();
}

// Row by row, and not all again: the list stays where it was scrolled to.
void FileList::show()
{
    QStringList next;
    if (none_ && wanted_.isEmpty())
        next << QString();
    for (const QString& name : std::as_const(names_))
        if (wanted_.isEmpty() || name.contains(wanted_, Qt::CaseInsensitive))
            next << name;

    const qsizetype before = shown_.size();
    if (shown_.isEmpty()) {
        beginResetModel();
        shown_ = next;
        endResetModel();
        if (!shown_.isEmpty())
            Q_EMIT countChanged();
        return;
    }
    const QSet<QString> staying(next.cbegin(), next.cend());
    for (qsizetype i = shown_.size() - 1; i >= 0; i--) {
        if (staying.contains(shown_[i]))
            continue;
        beginRemoveRows({}, static_cast<int>(i), static_cast<int>(i));
        shown_.removeAt(i);
        endRemoveRows();
    }
    // Both are in the same order, so what is left only has gaps.
    for (qsizetype i = 0; i < next.size(); i++) {
        if (i < shown_.size() && shown_[i] == next[i])
            continue;
        beginInsertRows({}, static_cast<int>(i), static_cast<int>(i));
        shown_.insert(i, next[i]);
        endInsertRows();
    }
    if (shown_.size() != before)
        Q_EMIT countChanged();
}
