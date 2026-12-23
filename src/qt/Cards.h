// `cards`: what the cards of the main screen say about the files in use.
#pragma once
#include "Watch.h"
#include <QObject>
#include <QVariantMap>

class Cards : public QObject {
    Q_OBJECT
    // The impulse response chosen for each sample rate: {"48000": "Convolver/a.irs"}
    Q_PROPERTY(QVariantMap rateFiles READ rateFiles NOTIFY rateFilesChanged)
    // The active script: {name, found, parameters}
    Q_PROPERTY(QVariantMap script READ script NOTIFY scriptChanged)
public:
    explicit Cards(QObject* parent);

    QVariantMap rateFiles() const;
    QVariantMap script() const { return script_; }
    Q_INVOKABLE void setRateFile(int rate, const QString& file); // empty: none
    // If the text is good for convolver_adv_imp: six whole numbers.
    Q_INVOKABLE bool goodImpulseSettings(const QString& text) const;

Q_SIGNALS:
    void rateFilesChanged();
    void scriptChanged();

private:
    void readScript();

    QVariantMap script_;
    Watches watches_;
};
