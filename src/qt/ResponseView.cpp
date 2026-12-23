#include "ResponseView.h"
#include "AutoEqBridge.h"
#include "Store.h"
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

namespace {

QColor faded(QColor color, double opacity)
{
    color.setAlphaF(static_cast<float>(opacity));
    return color;
}

} // namespace

ResponseView::ResponseView(QQuickItem* parent) : QQuickPaintedItem(parent) { setAntialiasing(true); }
ResponseView::~ResponseView() = default;

QObject* ResponseView::source() const { return source_; }

void ResponseView::setSource(QObject* source)
{
    if (source_)
        source_->disconnect(this);
    source_ = qobject_cast<AutoEqBridge*>(source);
    if (source_)
        connect(source_, &AutoEqBridge::changed, this, [this] { update(); });
    update();
    Q_EMIT sourceChanged();
}

void ResponseView::setAccent(const QColor& accent)
{
    accent_ = accent;
    update();
    Q_EMIT lookChanged();
}

void ResponseView::setInk(const QColor& ink)
{
    ink_ = ink;
    update();
    Q_EMIT lookChanged();
}

void ResponseView::paint(QPainter* p)
{
    const double w = width(), h = height();
    if (!source_ || w < 2 || h < 2)
        return;
    const autoeq::Result& r = source_->result();
    p->setRenderHint(QPainter::Antialiasing);

    // The range that holds every curve, in steps of 5 dB.
    double top = 10, bottom = -10;
    std::vector<double> corrected(r.freq.size());
    for (size_t i = 0; i < r.freq.size(); i++) {
        corrected[i] = r.measured[i] + r.fitted[i];
        for (double v : {r.measured[i], r.target[i], corrected[i]}) {
            top = std::max(top, v);
            bottom = std::min(bottom, v);
        }
    }
    top = std::ceil(top / 5) * 5;
    bottom = std::floor(bottom / 5) * 5;
    const double span = top - bottom;
    auto x = [w](double f) { return (std::log(f) - std::log(20.0)) / (std::log(20000.0) - std::log(20.0)) * w; };
    auto y = [h, top, span](double db) { return (top - db) / span * h; };

    p->setPen(QPen(faded(ink_, 0.12), 1, Qt::SolidLine, Qt::FlatCap));
    for (double db = bottom; db <= top; db += 5) {
        const double at = std::round(y(db)) + 0.5;
        p->drawLine(QPointF(0, at), QPointF(w, at));
    }
    for (double f : {100.0, 1000.0, 10000.0}) {
        const double at = std::round(x(f)) + 0.5;
        p->drawLine(QPointF(at, 0), QPointF(at, h));
    }
    QFont font = p->font();
    font.setPixelSize(10);
    p->setFont(font);
    p->setPen(faded(ink_, 0.55));
    p->drawText(QPointF(x(100) + 3, h - 4), QStringLiteral("100"));
    p->drawText(QPointF(x(1000) + 3, h - 4), QStringLiteral("1k"));
    p->drawText(QPointF(x(10000) + 3, h - 4), QStringLiteral("10k"));
    p->drawText(QPointF(3, 11), QString::fromStdString(app::formatNumber(top, 0)) + QStringLiteral(" dB"));
    if (!r.good)
        return;

    auto trace = [&](const std::vector<double>& db, const QPen& pen) {
        QPainterPath path;
        for (size_t i = 0; i < r.freq.size() && i < db.size(); i++) {
            const QPointF point(x(r.freq[i]), y(db[i]));
            if (i)
                path.lineTo(point);
            else
                path.moveTo(point);
        }
        p->setPen(pen);
        p->drawPath(path);
    };
    p->setBrush(Qt::NoBrush);
    trace(r.measured, QPen(faded(ink_, 0.45), 1.5, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
    QPen dashed(faded(ink_, 0.8), 1.5, Qt::CustomDashLine, Qt::FlatCap, Qt::RoundJoin);
    dashed.setDashPattern({5 / 1.5, 4 / 1.5}); // in widths of the line
    trace(r.target, dashed);
    trace(corrected, QPen(accent_, 2.5, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
}
