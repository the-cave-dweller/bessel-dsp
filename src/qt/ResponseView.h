// The graph of the AutoEQ screen: what was measured, the target and the
// result, in a range that holds the three.
#pragma once
#include <QColor>
#include <QPointer>
#include <QQuickPaintedItem>

class AutoEqBridge;

class ResponseView : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QObject* source READ source WRITE setSource NOTIFY sourceChanged) // `autoeq`
    Q_PROPERTY(QColor accent MEMBER accent_ WRITE setAccent NOTIFY lookChanged)
    Q_PROPERTY(QColor ink MEMBER ink_ WRITE setInk NOTIFY lookChanged)
public:
    explicit ResponseView(QQuickItem* parent = nullptr);
    ~ResponseView() override;

    QObject* source() const;
    void setSource(QObject* source);
    void setAccent(const QColor& accent);
    void setInk(const QColor& ink);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void sourceChanged();
    void lookChanged();

private:
    QPointer<AutoEqBridge> source_;
    QColor accent_ = Qt::black, ink_ = Qt::black;
};
