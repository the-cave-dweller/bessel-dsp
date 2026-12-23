#include "Nav.h"
#include <QFile>

namespace {

QString capital(const QString& name) { return name.left(1).toUpper() + name.mid(1); }

bool plain(const QString& name)
{
    for (const QChar c : name)
        if (c < QLatin1Char('a') || c > QLatin1Char('z'))
            return false;
    return !name.isEmpty();
}

} // namespace

QVariantMap Nav::prepare(const QString& name, QVariantMap params, Callback done, QUrl& file)
{
    const QString page = name.section(QLatin1Char(':'), 0, 0), argument = name.section(QLatin1Char(':'), 1);
    QStringList candidates;
    if (plain(page)) { // the name may come from the environment
        if (plain(argument))
            candidates << capital(page) + capital(argument);
        candidates << capital(page);
    }
    QString found = QStringLiteral("Placeholder");
    for (const QString& candidate : std::as_const(candidates)) {
        if (QFile::exists(QStringLiteral(":/qml/pages/%1.qml").arg(candidate))) {
            found = candidate;
            break;
        }
    }
    file = QUrl(QStringLiteral("qrc:/qml/pages/%1.qml").arg(found));
    if (found == QLatin1String("Placeholder"))
        params = {{"wanted", name}, {"params", params}};

    const int id = next_++;
    pending_[id] = std::move(done);
    params.insert("argument", argument);
    params.insert("navId", id);
    return params;
}

void Nav::open(const QString& name, const QVariantMap& params, Callback done)
{
    QUrl file;
    const QVariantMap properties = prepare(name, params, std::move(done), file);
    Q_EMIT opening(name, file, properties);
}

void Nav::open(const QString& name, const QVariantMap& params, const QJSValue& done) { open(name, params, fromScript(this, done)); }

void Nav::sheet(const QString& name, const QVariantMap& params, Callback done)
{
    QUrl file;
    const QVariantMap properties = prepare(name, params, std::move(done), file);
    if (file.fileName() == QLatin1String("Placeholder.qml"))
        Q_EMIT opening(name, file, properties);
    else
        Q_EMIT openingSheet(file, properties);
}

void Nav::sheet(const QString& name, const QVariantMap& params, const QJSValue& done) { sheet(name, params, fromScript(this, done)); }

void Nav::answer(int id, const QVariant& result)
{
    auto it = pending_.find(id);
    if (it == pending_.end())
        return;
    const Callback done = std::move(it->second);
    pending_.erase(it);
    if (done)
        done(result);
}

void Nav::gone(int id) { pending_.erase(id); }
