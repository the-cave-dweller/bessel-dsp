#include "Apps.h"
#include <QIcon>
#include <algorithm>

Apps::Apps(QObject* parent) : QObject(parent)
{
    refresh();
    watches_.keys(app::core().app, {"excluded_apps", "only_listed"}, [this] { refresh(); });
    watches_.topic(app::Topic::Apps, [this] { refresh(); });
}

void Apps::setSearch(const QString& text)
{
    if (text == search_)
        return;
    search_ = text;
    refresh();
}

void Apps::refresh()
{
    const std::vector<audio::App> all = app::core().apps();
    const std::vector<std::string> list = app::core().excluded();
    const bool only = app::core().app.flag("only_listed");
    auto wanted = [this](const QString& name) { return search_.isEmpty() || name.contains(search_, Qt::CaseInsensitive); };

    QStringList sounding, silent;
    QVariantMap about;
    for (const audio::App& app : all) {
        const QString id = QString::fromStdString(app.id), name = QString::fromStdString(app.name);
        const bool inList = std::find(list.begin(), list.end(), app.id) != list.end();
        about.insert(id, QVariantMap{{"name", name.isEmpty() ? id : name}, {"icon", QString::fromStdString(app.icon)}, {"on", only == inList},
                                     {"playing", app.playing}, {"rate", static_cast<int>(app.rate)}, {"channels", static_cast<int>(app.channels)},
                                     {"format", QString::fromStdString(app.format)}, {"streams", static_cast<int>(app.streams)}});
        if (wanted(name + QLatin1Char(' ') + id))
            sounding << id;
    }
    for (const std::string& entry : list) {
        const QString id = QString::fromStdString(entry);
        if (!about.contains(id) && wanted(id))
            silent << id;
    }

    // First what the rows say, then which rows there are: a new one finds its data.
    about_ = about;
    total_ = static_cast<int>(all.size());
    listed_ = static_cast<int>(list.size());
    const bool others = sounding != sounding_, otherSilent = silent != silent_;
    sounding_ = sounding;
    silent_ = silent;
    Q_EMIT changed();
    if (others)
        Q_EMIT soundingChanged();
    if (otherSilent)
        Q_EMIT silentChanged();
}

void Apps::setListed(const std::string& id, bool listed)
{
    std::vector<std::string> list = app::core().excluded();
    list.erase(std::remove(list.begin(), list.end(), id), list.end());
    if (listed)
        list.push_back(id);
    app::core().setExcluded(list);
}

void Apps::setProcessed(const QString& id, bool on) { setListed(id.toStdString(), app::core().app.flag("only_listed") == on); }
void Apps::forget(const QString& id) { setListed(id.toStdString(), false); }
void Apps::empty() { app::core().setExcluded({}); }

void Apps::changeMode()
{
    app::core().setExcluded({});
    app::core().app.set("only_listed", !app::core().app.flag("only_listed"));
}

QString Apps::iconFor(const QString& name) const
{
    for (const QString& candidate : {name, QStringLiteral("application-x-executable")})
        if (!candidate.isEmpty() && QIcon::hasThemeIcon(candidate))
            return candidate;
    return {};
}
