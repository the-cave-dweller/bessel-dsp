// `settings`: what the pages of settings need besides the settings
// themselves, which are in `prefs`. Not Settings.h: the engine has one.
#pragma once
#include "Watch.h"
#include <QObject>
#include <QVariantList>

class Ui;

class SettingsBridge : public QObject {
    Q_OBJECT
    // [{name, text, port}], with what it is and where it comes out apart
    Q_PROPERTY(QVariantMap codec READ codec NOTIFY codecChanged)
    Q_PROPERTY(QVariantList outputs READ outputs NOTIFY outputsChanged)
    // The outputs that have settings of their own: [{id, name, active}]
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
    // [{value, text}], each with the name it gives itself
    Q_PROPERTY(QVariantList languages READ languages CONSTANT)
    Q_PROPERTY(QString library READ library CONSTANT) // the folder of the files
    // Whether JamesDSP for Linux has left presets or files in this account.
    Q_PROPERTY(bool desktopFound READ desktopFound CONSTANT)
    // What the report says may be another thing now.
    Q_PROPERTY(QString report READ report NOTIFY reportChanged)
public:
    SettingsBridge(Ui* ui, QObject* parent);

    QVariantMap codec() const;
    Q_INVOKABLE void selectCodec(const QString& device, const QString& value);
    QVariantList outputs() const;
    QVariantList profiles() const;
    QVariantList languages() const;
    QString library() const;
    bool desktopFound() const;
    QString report() const;

    // The colours of the picker: [{id, title, primary, container, surface, outline}]
    Q_INVOKABLE QVariantList swatches(bool dark) const;

    Q_INVOKABLE void profileMenu(); // asks which of the two that follow
    Q_INVOKABLE void copyProfile();
    Q_INVOKABLE void deleteProfiles();

    Q_INVOKABLE void backup();
    Q_INVOKABLE void restore();
    Q_INVOKABLE void bringDesktop(); // what JamesDSP for Linux has, into the library
    Q_INVOKABLE void repair();

    Q_INVOKABLE void saveReport();
    Q_INVOKABLE void copyReport();

Q_SIGNALS:
    void codecChanged();
    void outputsChanged();
    void profilesChanged();
    void reportChanged();

private:
    void restoreFrom(const QString& path);

    Ui* ui_;
    Watches watches_;
};
