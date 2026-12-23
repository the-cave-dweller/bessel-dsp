// Dialogs, sheets, menus and toasts, asked for from QML (`ui.confirm(…)`) or
// from C++. DialogLayer.qml draws them. Without a window nothing is shown.
#pragma once
#include "Callback.h"
#include <QObject>
#include <QVariantMap>
#include <map>
#include <utility>
#include <vector>

class QQuickItem;

class Ui : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

    using Fn = std::function<void()>;
    using TextFn = std::function<void(const QString&)>;
    using Check = std::function<QString(const QString&)>; // the complaint, empty when good
    struct Answer {
        QString id, label;
        int look = 0; // 1 suggested, 2 destructive
    };
    struct Option {
        QString value, text, detail; // detail: a second line, may be empty
    };
    using Options = std::vector<Option>;

    // ------------------------------------------------------------- C++
    // done gets the id of the answer, empty when dismissed.
    void ask(const QString& title, const QString& text, const std::vector<Answer>& answers, TextFn done);
    void confirm(const QString& title, const QString& text, Fn yes, const QString& action = {}, bool destructive = false);
    // done and picked are not called when dismissed.
    void prompt(const QString& title, const QString& value, const QString& hint, Check check, TextFn done, bool multiline = false);
    void choose(const QString& title, const Options& options, const QString& current, TextFn picked);
    void chooseMany(const QString& title, const Options& options, const QString& action, std::function<void(const QStringList&)> done);
    // Paths of the files. Extensions with their dot; none: any file.
    void openFiles(const QString& title, const QStringList& extensions, bool several, std::function<void(const QStringList&)> done);
    // Asks where and writes the file; done gets if it was written.
    void saveFile(const QString& name, const QByteArray& data, std::function<void(bool)> done = {});

    // ------------------------------------------------------- C++ and QML
    Q_INVOKABLE void toast(const QString& text);
    Q_INVOKABLE void inform(const QString& title, const QString& text);

    // ------------------------------------------------------------- QML
    // answers: [{id, label, suggested, destructive}]
    Q_INVOKABLE void ask(const QString& title, const QString& text, const QVariantList& answers, const QJSValue& done);
    // options: {action, destructive}
    Q_INVOKABLE void confirm(const QString& title, const QString& text, const QJSValue& yes, const QVariantMap& options = {});
    // options: {hint, multiline, check: function(text) → complaint or ""}
    Q_INVOKABLE void prompt(const QString& title, const QString& value, const QJSValue& done, const QJSValue& options = {});
    // options: [{value, text, detail}]
    Q_INVOKABLE void choose(const QString& title, const QVariantList& options, const QString& current, const QJSValue& picked);
    Q_INVOKABLE void chooseMany(const QString& title, const QVariantList& options, const QString& action, const QJSValue& done);
    // items: [{text, icon, run: function()}], next to the item `anchor`
    Q_INVOKABLE void menu(QQuickItem* anchor, const QJSValue& items);
    Q_INVOKABLE void openFiles(const QString& title, const QStringList& extensions, bool several, const QJSValue& done);
    // done gets the path chosen; writing is up to the caller.
    Q_INVOKABLE void saveFile(const QString& name, const QJSValue& done);

    // -------------------------------------------------- DialogLayer.qml
    Q_INVOKABLE void answer(int id, const QVariant& value);
    Q_INVOKABLE void dismissed(int id);
    Q_INVOKABLE QString check(int id, const QString& text) const;

Q_SIGNALS:
    void show(int id, const QString& kind, const QVariantMap& spec);
    void toasted(const QString& text);

private:
    struct Pending {
        Callback done;
        Check check;
        bool tellDismissal = false;
    };
    void pickFiles(const QString& kind, const QVariantMap& spec, Pending pending);
    void request(const QString& kind, const QVariantMap& spec, Pending pending);

    std::map<int, Pending> pending_;
    int next_ = 1;
};
