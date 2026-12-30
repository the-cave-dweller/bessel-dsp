#include "CurveView.h"
#include "Core.h"
#include "Engine.h"
#include "Eq.h"
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

namespace {

const int kPoints = 128;
const int kIirOrders[] = {4, 6, 8, 10, 12};
// What an equalizer without bands shows on its axis.
const std::vector<double> kNoFreqs = {30, 100, 300, 1000, 3000, 10000};

QString pretty(double f)
{
    return QString::fromStdString(f < 1000 ? app::formatNumber(f, 1) : app::formatNumber(f / 1000, 1) + "k");
}

QColor faded(QColor color, double opacity)
{
    color.setAlphaF(static_cast<float>(opacity));
    return color;
}

} // namespace

CurveView::CurveView(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    // Designing the filter takes a few milliseconds: only for the position
    // where the finger rests.
    rest_.setSingleShot(true);
    rest_.setInterval(45);
    connect(&rest_, &QTimer::timeout, this, &CurveView::refine);
}

// ---------------------------------------------------------------- inputs
void CurveView::setKind(const QString& kind)
{
    if (kind == kind_)
        return;
    kind_ = kind;
    axis_ = {};
    step_ = 0.1;
    digits_ = 1;
    if (kind == QLatin1String("compander_response")) {
        axis_ = {-1.2, 1.2, 0.2, 40, 20000};
        step_ = 0.01;
        digits_ = 2;
    } else if (kind == QLatin1String("geq_nodes")) {
        axis_.high = 24000;
    }
    at_.clear();
    for (int i = 0; i < kPoints; i++)
        at_.push_back(axis_.low * std::pow(axis_.high / axis_.low, static_cast<double>(i) / (kPoints - 1)));
    response_.assign(kPoints, 0.0);
    unread_ = true;
    outdated();
    Q_EMIT kindChanged();
    Q_EMIT axisChanged();
    Q_EMIT selectionChanged();
}

void CurveView::setText(const QString& text)
{
    if (text == text_)
        return;
    text_ = text;
    unread_ = true;
    outdated();
    Q_EMIT textChanged();
    if (knobs_)
        Q_EMIT selectionChanged();
}

void CurveView::setPreamp(double preamp)
{
    if (preamp == preamp_)
        return;
    preamp_ = preamp;
    outdated();
    Q_EMIT preampChanged();
}

void CurveView::setFilter(int filter)
{
    if (filter == filter_)
        return;
    filter_ = filter;
    outdated();
    Q_EMIT filterChanged();
}

void CurveView::setInterpolation(int interpolation)
{
    if (interpolation == interpolation_)
        return;
    interpolation_ = interpolation;
    outdated();
    Q_EMIT interpolationChanged();
}

void CurveView::setLive(bool live)
{
    if (live == live_)
        return;
    live_ = live;
    if (live_ && stale_)
        polish();
    Q_EMIT liveChanged();
}

void CurveView::setAccent(const QColor& accent)
{
    accent_ = accent;
    update();
    Q_EMIT lookChanged();
}

void CurveView::setInk(const QColor& ink)
{
    ink_ = ink;
    update();
    Q_EMIT lookChanged();
}

void CurveView::setSelected(int band)
{
    band = std::clamp(band, 0, std::max(0, count() - 1));
    if (band == selected_)
        return;
    selected_ = band;
    update();
    Q_EMIT selectionChanged();
}

void CurveView::componentComplete()
{
    QQuickPaintedItem::componentComplete();
    outdated();
}

void CurveView::itemChange(ItemChange change, const ItemChangeData& data)
{
    if (change == ItemVisibleHasChanged && data.boolValue && stale_)
        polish();
    QQuickPaintedItem::itemChange(change, data);
}

// ----------------------------------------------------------------- curve
bool CurveView::fixedBands() const { return kind_ == QLatin1String("compander_response") || kind_ == QLatin1String("eq_bands"); }

// The curve is worked out before the next frame, once for all that changed.
void CurveView::outdated()
{
    stale_ = true;
    if (isComponentComplete() && live_ && isVisible())
        polish();
}

void CurveView::read()
{
    if (!unread_)
        return;
    unread_ = false;
    freqs_.clear();
    gains_.clear();
    qs_.clear();
    types_.clear();
    const std::string text = text_.toStdString();
    if (fixedBands()) {
        const std::string key = kind_.toStdString();
        const size_t count = key == "eq_bands" ? 15 : 7;
        if (!eq::parseBands(text, count, freqs_, gains_))
            eq::parseBands(app::core().dsp.fallback(key), count, freqs_, gains_);
    } else if (kind_ == QLatin1String("geq_nodes")) {
        std::vector<eq::Node> nodes = eq::parseGraphic(text);
        for (eq::Node& n : nodes)
            n.freq = std::max(n.freq, 1.0); // the axis is logarithmic
        std::stable_sort(nodes.begin(), nodes.end(), [](const eq::Node& a, const eq::Node& b) { return a.freq < b.freq; });
        for (const eq::Node& n : nodes) {
            freqs_.push_back(n.freq);
            gains_.push_back(n.gain);
        }
    } else {
        std::vector<eq::Band> bands = eq::parseParametric(text);
        std::stable_sort(bands.begin(), bands.end(), [](const eq::Band& a, const eq::Band& b) { return a.freq < b.freq; });
        for (const eq::Band& b : bands) {
            freqs_.push_back(b.freq);
            gains_.push_back(b.gain);
            qs_.push_back(b.q);
            types_.push_back(b.type);
        }
    }
}

void CurveView::updatePolish()
{
    if (!stale_ || !live_ || !isVisible() || at_.empty())
        return;
    stale_ = false;
    read();
    if (fixedBands()) {
        // A quick curve now, the one of the engine a moment later.
        response_ = eq::bandsQuick(freqs_, gains_, at_);
        rest_.start();
    } else if (kind_ == QLatin1String("geq_nodes")) {
        std::vector<eq::Node> nodes;
        for (size_t i = 0; i < freqs_.size(); i++)
            nodes.push_back({freqs_[i], gains_[i]});
        fit(gains_);
        response_ = nodes.empty() ? std::vector<double>(at_.size(), 0.0) : eq::nodesCurve(nodes, at_);
    } else {
        std::vector<eq::Band> bands;
        for (size_t i = 0; i < freqs_.size(); i++)
            bands.push_back({freqs_[i], gains_[i], qs_[i], types_[i]});
        response_ = eq::parametricCurve(bands, preamp_, at_, app::core().dsp.get("peq_engine")=="legacy"?48000:jdsp::processingRate(app::core().status().rate));
        fit(response_);
    }
    if (response_.size() != at_.size())
        response_.assign(at_.size(), 0.0);
    update();
}

void CurveView::refine()
{
    if (!live_ || !isVisible()) {
        stale_ = true; // it starts over when it is seen again
        return;
    }
    read();
    const int type = std::clamp(filter_, 0, 5);
    std::vector<float> exact;
    if (kind_ == QLatin1String("compander_response"))
        exact = jdsp::response("comp", 0, freqs_, gains_, at_);
    else
        exact = jdsp::response(type ? "iir" : "fir", type ? kIirOrders[type - 1] : interpolation_, freqs_, gains_, at_);
    if (exact.size() != at_.size())
        return;
    response_.assign(exact.begin(), exact.end());
    update();
}

// The range that shows every value, in steps of the grid.
void CurveView::fit(const std::vector<double>& values)
{
    const double usual = 15;
    double top = 0, bottom = 0;
    for (double v : values) {
        top = std::max(top, v);
        bottom = std::min(bottom, v);
    }
    axis_.max = std::max(usual, std::ceil((top + 1) / 3) * 3);
    axis_.min = std::min(-usual, std::floor((bottom - 1) / 3) * 3);
    axis_.grid = axis_.max - axis_.min > 48 ? 6 : 3;
}

double CurveView::x(double freq) const { return std::log(freq / axis_.low) / std::log(axis_.high / axis_.low) * width(); }
double CurveView::y(double db) const { return (1 - (db - axis_.min) / (axis_.max - axis_.min)) * height(); }

// ---------------------------------------------------------------- editor
int CurveView::count()
{
    read();
    return static_cast<int>(gains_.size());
}

QString CurveView::selectedName() { return selected_ < count() ? pretty(freqs_[static_cast<size_t>(selected_)]) : QString(); }
double CurveView::selectedGain() { return selected_ < count() ? gains_[static_cast<size_t>(selected_)] : 0; }

int CurveView::nearest(double px)
{
    read();
    size_t best = 0;
    for (size_t i = 1; i < freqs_.size(); i++)
        if (std::abs(x(freqs_[i]) - px) < std::abs(x(freqs_[best]) - px))
            best = i;
    return static_cast<int>(best);
}

double CurveView::gainAt(double py) const { return axis_.max - py / std::max(1.0, height()) * (axis_.max - axis_.min); }

double CurveView::snapped(double gain) const
{
    return std::clamp(std::round(std::round(gain / step_) * step_ * 100) / 100, axis_.min, axis_.max);
}

// ----------------------------------------------------------------- paint
void CurveView::paint(QPainter* p)
{
    const double w = width(), h = height();
    if (w < 2 || h < 2 || at_.empty())
        return;
    p->setRenderHint(QPainter::Antialiasing);

    auto line = [p](const QPointF& a, const QPointF& b, const QColor& color, double thick) {
        p->setPen(QPen(color, thick, Qt::SolidLine, Qt::FlatCap));
        p->drawLine(a, b);
    };
    const QColor grid = faded(ink_, 0.16);
    for (double db = axis_.min + axis_.grid; db < axis_.max - axis_.grid / 2; db += axis_.grid)
        line({0, y(db)}, {w, y(db)}, grid, std::abs(db) < 1e-6 ? 2.5 : 1.4);
    const std::vector<double>& freqs = freqs_.empty() ? kNoFreqs : freqs_;
    auto gain = [this](size_t i) { return i < gains_.size() ? gains_[i] : 0.0; };
    for (size_t i = 0; i < freqs.size(); i++)
        line({x(freqs[i]), h}, {x(freqs[i]), std::clamp(y(gain(i)), 0.0, h)}, grid, 1.4);

    QPainterPath curve;
    for (size_t i = 0; i < at_.size(); i++) {
        const QPointF point(x(at_[i]), y(response_[i]));
        if (i)
            curve.lineTo(point);
        else
            curve.moveTo(point);
    }
    QPainterPath under = curve;
    under.lineTo(w, h);
    under.lineTo(0, h);
    under.closeSubpath();
    QLinearGradient fade(0, 0, 0, h);
    fade.setColorAt(0, faded(accent_, 0.75));
    fade.setColorAt(1, faded(accent_, 0));
    p->fillPath(under, fade);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(accent_, 3, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
    p->drawPath(curve);

    if (knobs_) {
        for (size_t i = 0; i < freqs_.size() && i < gains_.size(); i++) {
            const bool chosen = static_cast<int>(i) == selected_;
            p->setPen(chosen ? QPen(ink_, 2) : QPen(Qt::NoPen));
            p->setBrush(accent_);
            p->drawEllipse(QPointF(x(freqs_[i]), y(gains_[i])), chosen ? 8 : 6.5, chosen ? 8 : 6.5);
        }
    }

    // Gain above and frequency below each band, where there is room.
    QFont font = p->font();
    font.setPixelSize(11);
    font.setBold(bold_);
    p->setFont(font);
    p->setPen(faded(ink_, 0.9));
    const QFontMetricsF metrics(font);
    double used = -1e9;
    for (size_t i = 0; i < freqs.size(); i++) {
        const QString top = QString::number(gain(i), 'f', digits_), bottom = pretty(freqs[i]);
        const double wt = metrics.horizontalAdvance(top), wb = metrics.horizontalAdvance(bottom), half = std::max(wt, wb) / 2;
        const double px = std::clamp(x(freqs[i]), half + 2, std::max(half + 2, w - half - 2));
        if (px - half < used + 5)
            continue;
        used = px + half;
        p->drawText(QPointF(px - wb / 2, h - 3 - metrics.descent()), bottom);
        p->drawText(QPointF(px - wt / 2, 3 + metrics.ascent()), top);
    }
}
