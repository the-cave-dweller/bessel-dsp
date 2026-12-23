// `catalogue`: the search of headphones in AutoEq, on GitHub, and the
// download of the one chosen. Used by the page Headphones.qml.
#pragma once
#include "AutoEq.h"
#include "Download.h"
#include <QObject>
#include <QPointer>
#include <QVariantList>

class Catalogue : public QObject {
    Q_OBJECT
    // hint: nothing to look for yet; loading: the list is on its way; failed:
    // it did not come; none: no match; results
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QVariantList results READ results NOTIFY changed) // [{name, by, path}]
    Q_PROPERTY(bool partial READ partial NOTIFY changed)         // there were more
    Q_PROPERTY(QString error READ error NOTIFY changed)          // "HTTP 404", may be empty
    Q_PROPERTY(QString picking READ picking NOTIFY pickingChanged) // path of the one being downloaded
public:
    explicit Catalogue(QObject* parent);

    QString state() const { return state_; }
    QVariantList results() const { return results_; }
    bool partial() const { return partial_; }
    QString error() const { return error_; }
    QString picking() const { return picking_; }

    Q_INVOKABLE void search(const QString& text);
    // Downloads the graphic equalizer of a headphone, or its measurement,
    // which is kept as the one in use.
    Q_INVOKABLE void pick(const QVariantMap& headphone, bool graphic);
    Q_INVOKABLE void leave(); // the page is gone: forget the search and the download

Q_SIGNALS:
    void changed();
    void pickingChanged();
    void picked(const QString& text); // the text of the graphic equalizer, if that was asked for
    void failed(const QString& error);

private:
    void set(const QString& state);
    void load();
    void done(bool good, const QString& text);

    QString state_ = QStringLiteral("hint"), error_, picking_, wanted_;
    QVariantList results_;
    bool partial_ = false, loading_ = false;
    Download download_;
    QPointer<QNetworkReply> reply_; // of the headphone
};
