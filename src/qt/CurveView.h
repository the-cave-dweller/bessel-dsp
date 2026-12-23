// The response curve of an equalizer: grid, a line with a gradient under it,
// the gain above and the frequency below each band and, in the editor, a knob
// in each one. It is fed with the text of a setting; `kind` is its key.
//
// While it is hidden, or `live` is false, it only notes that it is out of date.
#pragma once
#include <QColor>
#include <QQuickPaintedItem>
#include <QTimer>
#include <vector>

class CurveView : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QString kind MEMBER kind_ WRITE setKind NOTIFY kindChanged) // compander_response, eq_bands, peq_bands, geq_nodes
    Q_PROPERTY(QString text MEMBER text_ WRITE setText NOTIFY textChanged)
    Q_PROPERTY(double preamp MEMBER preamp_ WRITE setPreamp NOTIFY preampChanged) // of peq_bands
    Q_PROPERTY(int filter MEMBER filter_ WRITE setFilter NOTIFY filterChanged) // eq_filter_type
    Q_PROPERTY(int interpolation MEMBER interpolation_ WRITE setInterpolation NOTIFY interpolationChanged) // eq_interpolation
    Q_PROPERTY(bool live MEMBER live_ WRITE setLive NOTIFY liveChanged)
    Q_PROPERTY(QColor accent MEMBER accent_ WRITE setAccent NOTIFY lookChanged)
    Q_PROPERTY(QColor ink MEMBER ink_ WRITE setInk NOTIFY lookChanged)
    Q_PROPERTY(bool bold MEMBER bold_ NOTIFY lookChanged)
    Q_PROPERTY(bool knobs MEMBER knobs_ NOTIFY lookChanged)
    // The band the editor works on.
    Q_PROPERTY(int selected MEMBER selected_ WRITE setSelected NOTIFY selectionChanged)
    Q_PROPERTY(int count READ count NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedName READ selectedName NOTIFY selectionChanged) // "1.6k"
    Q_PROPERTY(double selectedGain READ selectedGain NOTIFY selectionChanged)
    Q_PROPERTY(double least READ least NOTIFY axisChanged) // of the axis, and of the gains
    Q_PROPERTY(double most READ most NOTIFY axisChanged)
    Q_PROPERTY(double step READ step NOTIFY axisChanged)
    Q_PROPERTY(int digits READ digits NOTIFY axisChanged)
public:
    explicit CurveView(QQuickItem* parent = nullptr);

    void setKind(const QString& kind);
    void setText(const QString& text);
    void setPreamp(double preamp);
    void setFilter(int filter);
    void setInterpolation(int interpolation);
    void setLive(bool live);
    void setAccent(const QColor& accent);
    void setInk(const QColor& ink);
    void setSelected(int band);

    int count();
    QString selectedName();
    double selectedGain();
    double least() const { return axis_.min; }
    double most() const { return axis_.max; }
    double step() const { return step_; }
    int digits() const { return digits_; }

    Q_INVOKABLE int nearest(double x); // the band under a finger
    Q_INVOKABLE double gainAt(double y) const;
    Q_INVOKABLE double snapped(double gain) const;

    void paint(QPainter* painter) override;

Q_SIGNALS:
    void kindChanged();
    void textChanged();
    void preampChanged();
    void filterChanged();
    void interpolationChanged();
    void liveChanged();
    void axisChanged();
    void lookChanged();
    void selectionChanged();

protected:
    void componentComplete() override;
    void itemChange(ItemChange change, const ItemChangeData& data) override;
    void updatePolish() override;

private:
    struct Axis {
        double min = -12, max = 12, grid = 3;
        double low = 20, high = 20000; // Hz
    };
    bool fixedBands() const;
    void outdated();
    void read();
    void refine();
    void fit(const std::vector<double>& values);
    double x(double freq) const;
    double y(double db) const;

    QString kind_, text_;
    double preamp_ = 0;
    int filter_ = 0, interpolation_ = 0;
    bool live_ = true, bold_ = false, knobs_ = false;
    QColor accent_ = Qt::black, ink_ = Qt::black;

    Axis axis_;
    double step_ = 0.1;
    int digits_ = 1, selected_ = 0;
    std::vector<double> at_, freqs_, gains_, response_;
    std::vector<int> types_;
    std::vector<double> qs_;
    bool unread_ = true, stale_ = true;
    QTimer rest_;
};
