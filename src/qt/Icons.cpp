#include "Icons.h"
#include <QPainter>
#include <QSvgRenderer>
#include <gio/gio.h>

QImage Icons::requestImage(const QString& id, QSize* size, const QSize& requested)
{
    // The size asked for already counts the pixels of the screen.
    const QSize wanted(requested.width() > 0 ? requested.width() : 24, requested.height() > 0 ? requested.height() : 24);
    QImage image(wanted, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    if (size)
        *size = wanted;

    const QString name = id.section(QLatin1Char('/'), 0, 0).replace(QLatin1Char('_'), QLatin1Char('-'));
    const QColor colour(QLatin1Char('#') + id.section(QLatin1Char('/'), 1, 1));
    const QByteArray path = QByteArray(RESOURCE_PATH "/icons/scalable/actions/jd-") + name.toUtf8() + "-symbolic.svg";
    GBytes* bytes = g_resources_lookup_data(path.constData(), G_RESOURCE_LOOKUP_FLAGS_NONE, nullptr);
    if (!bytes) {
        qWarning("There is no icon named %s", qPrintable(name));
        return image;
    }
    gsize length = 0;
    const char* data = static_cast<const char*>(g_bytes_get_data(bytes, &length));
    QSvgRenderer svg(QByteArray(data, static_cast<qsizetype>(length)));
    g_bytes_unref(bytes);

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    svg.render(&painter, QRectF(QPointF(0, 0), QSizeF(wanted)));
    // The drawing only says where there is ink.
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(image.rect(), colour);
    return image;
}
