// `equalizers`: the texts of the equalizers as lists that QML can edit, and
// back. The curves are drawn by CurveView.
#pragma once
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class Ui;

class Equalizers : public QObject {
    Q_OBJECT
    // Of the 15 band equalizer: [{title (key of its text), gains}]
    Q_PROPERTY(QVariantList presets READ presets CONSTANT)
public:
    Equalizers(Ui* ui, QObject* parent) : QObject(parent), ui_(ui) {}

    QVariantList presets() const;
    Q_INVOKABLE int presetOf(const QString& bands) const; // the one those bands are, or -1
    // The equalizers of fixed bands, by the key of their setting.
    Q_INVOKABLE void setGain(const QString& key, int band, double gain);
    Q_INVOKABLE void setGains(const QString& key, const QVariantList& gains); // zero for the ones missing

    // [{freq, gain}]
    Q_INVOKABLE QVariantList parseGraphic(const QString& text) const;
    Q_INVOKABLE QString formatGraphic(const QVariantList& nodes) const;
    // [{freq, gain, q, type}]
    Q_INVOKABLE QVariantList parseParametric(const QString& text) const;
    Q_INVOKABLE QString formatParametric(const QVariantList& bands) const;

    // The text of Equalizer APO: {bands, preamp, skipped, good}, where good
    // is if there was something to take from it.
    Q_INVOKABLE QString toApo(const QVariantList& bands, double preamp) const;
    Q_INVOKABLE QVariantMap fromApo(const QString& text) const;
    // The same from a file, with `error` when it cannot be read.
    Q_INVOKABLE QVariantMap readApo(const QString& path) const;
    Q_INVOKABLE void exportApo(const QVariantList& bands, double preamp);

private:
    Ui* ui_;
};
