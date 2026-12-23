// Opens the screens by name, from QML (`nav.open("apps")`) and from C++.
//
// A name is a file of qml/pages, and what follows a colon is its argument:
//   apps             pages/Apps.qml
//   library:DDC      pages/Library.qml   with argument "DDC"
//   settings:audio   pages/SettingsAudio.qml if it exists, else
//                    pages/Settings.qml  with argument "audio"
// A name without a file shows a page that says so. There is no list of
// screens to keep: adding the file is enough.
#pragma once
#include "Callback.h"
#include <QObject>
#include <QUrl>
#include <QVariantMap>
#include <map>

class Nav : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

    // params are set as properties of the page. done gets what the page gives
    // to finish(); it is not called when the page is left without an answer.
    void open(const QString& name, const QVariantMap& params, Callback done);
    Q_INVOKABLE void open(const QString& name, const QVariantMap& params = {}, const QJSValue& done = {});
    // The same for a sheet over the page: a file whose root is a Sheet.
    void sheet(const QString& name, const QVariantMap& params, Callback done);
    Q_INVOKABLE void sheet(const QString& name, const QVariantMap& params = {}, const QJSValue& done = {});

    // ------------------------------------------ AppPage.qml and Sheet.qml
    Q_INVOKABLE void answer(int id, const QVariant& result);
    Q_INVOKABLE void gone(int id);

Q_SIGNALS:
    void opening(const QString& name, const QUrl& file, const QVariantMap& properties);
    void openingSheet(const QUrl& file, const QVariantMap& properties);

private:
    QVariantMap prepare(const QString& name, QVariantMap params, Callback done, QUrl& file);

    std::map<int, Callback> pending_;
    int next_ = 1;
};
