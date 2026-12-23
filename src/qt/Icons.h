// The icons of the program for QML: image://icon/NAME/COLOUR, with the
// colour as rrggbb or aarrggbb. Icon.qml writes the address.
#pragma once
#include <QQuickImageProvider>

class Icons : public QQuickImageProvider {
public:
    Icons() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString& id, QSize* size, const QSize& requested) override;
};
