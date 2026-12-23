// `autoeq`: the screen of AutoEQ. The measured response of a pair of
// headphones, a target curve, and the correction between them, played by the
// DDC effect. It works only between open() and close().
#pragma once
#include "Correction.h"
#include "Download.h"
#include "Watch.h"
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <memory>

class Ui;

class AutoEqBridge : public QObject {
    Q_OBJECT
    // empty: no measurement; notarget; working; nodata: nothing came out of them; ready
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool applied READ applied NOTIFY changed)
    // Of the fit: dB, how many filters, dB.
    Q_PROPERTY(double error READ error NOTIFY changed)
    Q_PROPERTY(int filters READ filters NOTIFY changed)
    Q_PROPERTY(double preamp READ preamp NOTIFY changed)
public:
    AutoEqBridge(Ui* ui, QObject* parent);
    ~AutoEqBridge() override;

    QString state() const;
    bool ready() const { return result_.good && !vdc_.empty(); }
    bool applied() const;
    double error() const { return result_.error; }
    int filters() const { return static_cast<int>(result_.filters.size()); }
    double preamp() const { return result_.preamp; }
    const autoeq::Result& result() const { return result_; }

    Q_INVOKABLE void open();
    Q_INVOKABLE void close();
    Q_INVOKABLE void reload(); // the measurement is another one

    // Files of the user. False when there is no curve in it.
    Q_INVOKABLE bool measurementFrom(const QString& path);
    Q_INVOKABLE bool targetFrom(const QString& path);
    Q_INVOKABLE bool hasOwnTarget() const;
    Q_INVOKABLE QStringList targets() const;
    Q_INVOKABLE void chooseTarget(const QString& name); // "": the one of the measurement

    Q_INVOKABLE void toggle(); // apply or stop
    Q_INVOKABLE QString profileName() const;
    Q_INVOKABLE QString safeName(const QString& typed) const; // empty: not good for a file
    Q_INVOKABLE bool profileExists(const QString& name) const;
    Q_INVOKABLE void saveProfile(const QString& name);
    Q_INVOKABLE void exportProfile();

Q_SIGNALS:
    void changed();
    void targetFailed(const QString& error); // its download; "HTTP 404" or empty

private:
    struct Fit;
    void loadTarget();
    void compute();
    void fitted(Fit& fit);
    void settle();
    void play();

    Ui* ui_;
    Download download_;
    autoeq::Curve measured_, target_;
    autoeq::Result result_;
    std::string vdc_, written_;            // written_: what the file being played holds
    QTimer writing_;                       // pending write of that file
    bool fitting_ = false, again_ = false; // a fit is running; what it was given has changed since
    std::shared_ptr<bool> open_;           // gone when the screen is: a fit that ends later is dropped
    std::unique_ptr<Watches> watches_;
};
