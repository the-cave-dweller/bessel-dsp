// `apps`: the applications that have sound and the list of the ones turned
// off (or, with `only_listed`, of the only ones processed).
#pragma once
#include "Watch.h"
#include <QObject>
#include <QStringList>
#include <QVariantMap>

class Apps : public QObject {
    Q_OBJECT
    // Ids of the ones with sound that match the search. It only says that it
    // changed when they are others: their rows, and the switch in the middle
    // of its movement, stay.
    Q_PROPERTY(QStringList sounding READ sounding NOTIFY soundingChanged)
    // id → {name, icon, on, playing, rate, channels, format, streams}
    Q_PROPERTY(QVariantMap about READ about NOTIFY changed)
    // Ids of the ones in the list without sound now that match the search.
    Q_PROPERTY(QStringList silent READ silent NOTIFY silentChanged)
    Q_PROPERTY(int total READ total NOTIFY changed)   // with sound, whatever is searched
    Q_PROPERTY(int listed READ listed NOTIFY changed) // in the list
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY changed)
public:
    explicit Apps(QObject* parent);

    QStringList sounding() const { return sounding_; }
    QStringList silent() const { return silent_; }
    QVariantMap about() const { return about_; }
    int total() const { return total_; }
    int listed() const { return listed_; }
    QString search() const { return search_; }
    void setSearch(const QString& text);

    Q_INVOKABLE void setProcessed(const QString& id, bool on);
    Q_INVOKABLE void forget(const QString& id); // out of the list
    Q_INVOKABLE void empty();
    Q_INVOKABLE void changeMode(); // the list means the opposite: it starts empty
    // The name to ask image://application for; empty when the system has no icon at all.
    Q_INVOKABLE QString iconFor(const QString& name) const;

Q_SIGNALS:
    void changed();
    void soundingChanged();
    void silentChanged();

private:
    void refresh();
    void setListed(const std::string& id, bool listed);

    QStringList sounding_, silent_;
    QVariantMap about_;
    QString search_;
    int total_ = 0, listed_ = 0;
    Watches watches_;
};
