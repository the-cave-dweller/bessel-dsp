// `status`: the sound service, as the screens show it.
#pragma once
#include "Watch.h"
#include <QObject>
#include <QTimer>
#include <QVariantList>

class App;

class Status : public QObject {
    Q_OBJECT
    // off, connecting, nooutput, idle, running or failed
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString text READ text NOTIFY changed) // the line under the output
    Q_PROPERTY(QString detail READ detail NOTIFY changed)
    Q_PROPERTY(QString server READ server NOTIFY changed)
    Q_PROPERTY(QString output READ output NOTIFY changed) // its name, or that there is none
    Q_PROPERTY(QString outputId READ outputId NOTIFY changed)
    Q_PROPERTY(QString outputIcon READ outputIcon NOTIFY changed)
    Q_PROPERTY(int rate READ rate NOTIFY changed) // of the processing, 0 while there is none
    Q_PROPERTY(double delay READ delay NOTIFY changed) // milliseconds added
    // [{name, id, text, icon, kind, rate, isDefault}]
    Q_PROPERTY(QVariantList outputs READ outputs NOTIFY outputsChanged)
    // These move only while something plays and the window is seen.
    Q_PROPERTY(double level READ level NOTIFY metered)      // 0 to 1, 60 dB
    Q_PROPERTY(QString load READ load NOTIFY metered)       // "3.2 %", empty when nothing plays
public:
    Status(App* app, QObject* parent);

    QString state() const;
    QString text() const;
    QString detail() const { return QString::fromStdString(now_.detail); }
    QString server() const { return QString::fromStdString(now_.server); }
    QString output() const;
    QString outputId() const { return QString::fromStdString(now_.output.id()); }
    QString outputIcon() const { return iconOf(now_.output.kind); }
    int rate() const { return static_cast<int>(now_.rate); }
    double delay() const { return now_.delayMs; }
    QVariantList outputs() const;
    double level() const { return level_; }
    QString load() const { return load_; }

    static QString iconOf(const std::string& kind);

Q_SIGNALS:
    void changed();
    void outputsChanged();
    void metered();

private:
    void refresh();
    void meter();
    void measure(); // starts or stops the meter

    App* app_;
    audio::Status now_;
    double level_ = 0;
    QString load_;
    QTimer timer_;
    Watches watches_;
};
