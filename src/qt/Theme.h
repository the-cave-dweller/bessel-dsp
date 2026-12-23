// The colours in use: the roles of Material 3 for the theme chosen in Settings.
#pragma once
#include "Themes.h"
#include "Watch.h"
#include <QColor>
#include <QObject>
#include <QVariantList>

class Theme : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
    Q_PROPERTY(QColor primary MEMBER primary_ NOTIFY changed)
    Q_PROPERTY(QColor onPrimary MEMBER onPrimary_ NOTIFY changed)
    Q_PROPERTY(QColor primaryContainer MEMBER primaryContainer_ NOTIFY changed)
    Q_PROPERTY(QColor onPrimaryContainer MEMBER onPrimaryContainer_ NOTIFY changed)
    Q_PROPERTY(QColor secondaryContainer MEMBER secondaryContainer_ NOTIFY changed)
    Q_PROPERTY(QColor onSecondaryContainer MEMBER onSecondaryContainer_ NOTIFY changed)
    Q_PROPERTY(QColor background MEMBER background_ NOTIFY changed)
    Q_PROPERTY(QColor onBackground MEMBER onBackground_ NOTIFY changed)
    Q_PROPERTY(QColor surface MEMBER surface_ NOTIFY changed)
    Q_PROPERTY(QColor onSurface MEMBER onSurface_ NOTIFY changed)
    Q_PROPERTY(QColor surfaceVariant MEMBER surfaceVariant_ NOTIFY changed)
    Q_PROPERTY(QColor onSurfaceVariant MEMBER onSurfaceVariant_ NOTIFY changed)
    Q_PROPERTY(QColor outline MEMBER outline_ NOTIFY changed)
    // Made from the others: cards and what floats over the page.
    Q_PROPERTY(QColor card MEMBER card_ NOTIFY changed)
    Q_PROPERTY(QColor raised MEMBER raised_ NOTIFY changed)
    // Of the power button.
    Q_PROPERTY(QColor fab MEMBER fab_ NOTIFY changed)
    Q_PROPERTY(QColor onFab MEMBER onFab_ NOTIFY changed)
    Q_PROPERTY(QColor error READ error NOTIFY changed)
    // For the picker: {id, title (key of its text), primary} of every theme.
    Q_PROPERTY(QVariantList all READ all NOTIFY changed)
public:
    explicit Theme(QObject* parent);

    bool dark() const { return dark_; }
    QColor error() const { return QColor(dark_ ? "#ffb4ab" : "#ba1a1a"); }
    QVariantList all() const;

Q_SIGNALS:
    void changed();

private:
    void refresh();

    bool dark_ = false;
    QColor primary_, onPrimary_, primaryContainer_, onPrimaryContainer_, secondaryContainer_, onSecondaryContainer_, background_, onBackground_,
        surface_, onSurface_, surfaceVariant_, onSurfaceVariant_, outline_, card_, raised_, fab_, onFab_;
    Watches watches_;
};
