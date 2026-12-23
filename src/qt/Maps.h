// The settings and the texts as objects whose properties are their keys.
#pragma once
#include "Watch.h"
#include <QQmlPropertyMap>
#include <map>

// `dsp.bass_enable`: true or false, a number or a text, by the default value
// of the key. Writing one writes the setting; a change made anywhere else
// arrives through the bindings.
class StoreMap : public QQmlPropertyMap {
    Q_OBJECT
public:
    StoreMap(app::Store& store, QObject* parent);

    Q_INVOKABLE QVariant fallback(const QString& key) const; // the default value
    app::Store& store() { return store_; }

protected:
    QVariant updateValue(const QString& key, const QVariant& input) override;

private:
    QVariant typed(const std::string& key, const std::string& text) const;
    void refresh();

    app::Store& store_;
    std::map<std::string, std::string> shown_;
    Watches watches_;
};

// `T.bass_enable`: the text in the language in use.
class TextMap : public QQmlPropertyMap {
    Q_OBJECT
public:
    explicit TextMap(QObject* parent);
    void refresh(); // after another language was loaded

private:
    QStringList keys_;
};
