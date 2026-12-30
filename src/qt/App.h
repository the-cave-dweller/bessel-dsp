// `app`: what the screens need from the program itself.
#pragma once
#include "Watch.h"
#include "Studio.h"
#include <QVariantMap>
#include <QObject>
#include <QVariantList>
#include <gio/gio.h>

class TextMap;
class Ui;

class App : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool rtl READ rtl NOTIFY languageChanged)
    // False while the window is closed, minimized or covered: timers stop.
    Q_PROPERTY(bool visible READ visible NOTIFY visibleChanged)
    // The script editor sets it while it is open: it shows the result of the
    // script in its own console, not in a toast.
    Q_PROPERTY(bool editing MEMBER editing_ NOTIFY editingChanged)
public:
    App(GApplication* application, TextMap* texts, Ui* ui, QObject* parent);

    QString version() const { return QStringLiteral(APP_VERSION); }
    bool rtl() const;
    bool visible() const { return visible_; }
    void setVisible(bool visible);

    // Fills %s, %d, %1$s… of a text: app.tf(T.x_parameters, [3]). Given the
    // text and not its key, the binding follows the language.
    Q_INVOKABLE QString tf(const QString& text, const QVariantList& arguments) const;
    Q_INVOKABLE QString number(double value, int digits = 6) const; // without trailing zeros
    Q_INVOKABLE QString fixed(double value, int digits) const;      // with them
    // A number typed by a person, with either decimal separator; NaN when it is not one.
    Q_INVOKABLE double typed(const QString& text) const;
    Q_INVOKABLE QString stem(const QString& file) const; // "DDC/a.vdc" → "a"

    Q_INVOKABLE QVariantMap studioPlot(bool draw) const;
    Q_INVOKABLE QString studioSummary(const QString& key) const;
    Q_INVOKABLE void studioAction(const QString& action);
    Q_INVOKABLE void earEditor(const QString& key,const QString& title);
    Q_INVOKABLE void revert(); // every effect to its default
    Q_INVOKABLE void restartAudio();
    Q_INVOKABLE void quit();
    Q_INVOKABLE void openLink(const QString& address);
    Q_INVOKABLE void openFolder(const QString& path);

Q_SIGNALS:
    void studioChanged();
    void languageChanged();
    void visibleChanged();
    void editingChanged();

private:
    void engineSaid();
    void languageMayHaveChanged();

    GApplication* application_;
    TextMap* texts_;
    Ui* ui_;
    std::string language_;
    bool visible_ = false, editing_ = false;
    studio::Plot plot_;
    unsigned revision_=0;
    bool measuring_=false;
    int mode_=0;
    Watches watches_;
};
