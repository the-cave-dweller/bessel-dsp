// The icons of other programs, from the theme of the system:
// image://application/NAME
#pragma once
#include <QIcon>
#include <QQuickImageProvider>

class AppIcons : public QQuickImageProvider {
public:
    AppIcons() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}

    QPixmap requestPixmap(const QString& id, QSize* size, const QSize& requested) override
    {
        // The size asked for already counts the pixels of the screen.
        const QSize wanted(requested.width() > 0 ? requested.width() : 32, requested.height() > 0 ? requested.height() : 32);
        const QPixmap pixmap = QIcon::fromTheme(id).pixmap(wanted, 1.0);
        if (size)
            *size = pixmap.size();
        return pixmap;
    }
};
