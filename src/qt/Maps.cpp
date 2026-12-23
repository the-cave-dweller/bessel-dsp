#include "Maps.h"
#include "I18n.h"
#include "Settings.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>
#include <gio/gio.h>

StoreMap::StoreMap(app::Store& store, QObject* parent) : QQmlPropertyMap(this, parent), store_(store)
{
    QVariantHash all;
    for (const auto& entry : store_.defaults()) {
        const std::string& now = store_.get(entry.first);
        shown_[entry.first] = now;
        all.insert(QString::fromStdString(entry.first), typed(entry.first, now));
    }
    insert(all); // at once: one by one, each key builds the object again
    freeze();    // a key that does not exist is a mistake, not a new setting
    watches_.keys(store_, {}, [this] { refresh(); });
}

QVariant StoreMap::typed(const std::string& key, const std::string& text) const
{
    const std::string& usual = store_.fallback(key);
    if (usual == "true" || usual == "false")
        return text == "true";
    double number = 0;
    if (jdsp::parseNumber(usual, number))
        return store_.num(key);
    return QString::fromStdString(text);
}

QVariant StoreMap::fallback(const QString& key) const
{
    const std::string name = key.toStdString();
    const std::string& usual = store_.fallback(name);
    double number = 0;
    if (usual == "true" || usual == "false")
        return usual == "true";
    if (jdsp::parseNumber(usual, number))
        return number;
    return QString::fromStdString(usual);
}

void StoreMap::refresh()
{
    for (auto& entry : shown_) {
        const std::string& now = store_.get(entry.first);
        if (now == entry.second)
            continue;
        entry.second = now;
        insert(QString::fromStdString(entry.first), typed(entry.first, now));
    }
}

// QML wrote a property.
QVariant StoreMap::updateValue(const QString& key, const QVariant& input)
{
    const std::string name = key.toStdString();
    const std::string& usual = store_.fallback(name);
    double number = 0;
    if (usual == "true" || usual == "false") {
        store_.set(name, input.toBool());
    } else if (jdsp::parseNumber(usual, number)) {
        bool ok = false;
        const double value = input.toDouble(&ok); // the text of an option too
        if (ok && std::isfinite(value))
            store_.set(name, value);
    } else {
        store_.set(name, input.toString().toStdString());
    }
    return typed(name, store_.get(name));
}

namespace {

QJsonObject table(const char* name)
{
    const std::string path = std::string(RESOURCE_PATH "/lang/") + name + ".json";
    GBytes* bytes = g_resources_lookup_data(path.c_str(), G_RESOURCE_LOOKUP_FLAGS_NONE, nullptr);
    if (!bytes)
        return {};
    gsize size = 0;
    const char* data = static_cast<const char*>(g_bytes_get_data(bytes, &size));
    const QJsonObject read = QJsonDocument::fromJson(QByteArray::fromRawData(data, static_cast<qsizetype>(size))).object();
    g_bytes_unref(bytes);
    return read;
}

} // namespace

TextMap::TextMap(QObject* parent) : QQmlPropertyMap(this, parent)
{
    // English has every key; the other languages may miss some.
    keys_ = table("en").keys() + table("own").value(QLatin1String("en")).toObject().keys();
    keys_.removeDuplicates();
    refresh();
    freeze();
}

void TextMap::refresh()
{
    QVariantHash all;
    for (const QString& key : std::as_const(keys_))
        all.insert(key, QString::fromUtf8(i18n::t(key.toStdString())));
    insert(all);
}
