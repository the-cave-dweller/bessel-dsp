#include "Portal.h"
#include <QGuiApplication>
#include <QRandomGenerator>
#include <QWindow>
#include <gio/gio.h>

namespace portal {

namespace {

struct Request {
    GDBusConnection* bus = nullptr;
    guint subscription = 0;
    std::function<void(const QStringList&)> done;
    std::function<void()> missing;

    ~Request()
    {
        if (subscription)
            g_dbus_connection_signal_unsubscribe(bus, subscription);
        g_object_unref(bus);
    }
};

void answered(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar*, GVariant* parameters, gpointer data)
{
    auto* request = static_cast<Request*>(data);
    guint32 response = 2;
    GVariant* results = nullptr;
    g_variant_get(parameters, "(u@a{sv})", &response, &results);
    QStringList paths;
    const gchar** uris = nullptr;
    if (response == 0 && g_variant_lookup(results, "uris", "^a&s", &uris)) {
        for (int i = 0; uris[i]; i++) {
            if (gchar* path = g_filename_from_uri(uris[i], nullptr, nullptr)) {
                paths << QString::fromUtf8(path);
                g_free(path);
            }
        }
        g_free(uris);
    }
    g_variant_unref(results);
    const auto done = std::move(request->done);
    delete request; // the signal comes once
    done(paths);
}

void called(GObject* source, GAsyncResult* result, gpointer data)
{
    GError* error = nullptr;
    if (GVariant* reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), result, &error)) {
        g_variant_unref(reply); // the answer comes as a signal
        return;
    }
    g_error_free(error);
    auto* request = static_cast<Request*>(data);
    const auto missing = std::move(request->missing);
    delete request;
    missing();
}

QByteArray parentWindow()
{
    // On Wayland the handle needs a protocol that Qt keeps to itself.
    const QWindow* window = QGuiApplication::focusWindow();
    return window && QGuiApplication::platformName() == QLatin1String("xcb") ? "x11:" + QByteArray::number(window->winId(), 16) : QByteArray();
}

} // namespace

void files(const Files& what, std::function<void(const QStringList&)> done, std::function<void()> missing)
{
    GDBusConnection* bus = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr);
    if (!bus) {
        missing();
        return;
    }
    const QByteArray token = "besseldsp" + QByteArray::number(QRandomGenerator::global()->generate());
    QByteArray sender = g_dbus_connection_get_unique_name(bus);
    sender = sender.mid(1).replace('.', '_');

    auto* request = new Request{bus, 0, std::move(done), std::move(missing)};
    const QByteArray path = "/org/freedesktop/portal/desktop/request/" + sender + "/" + token;
    request->subscription = g_dbus_connection_signal_subscribe(bus, "org.freedesktop.portal.Desktop", "org.freedesktop.portal.Request", "Response",
                                                               path.constData(), nullptr, G_DBUS_SIGNAL_FLAGS_NONE, answered, request, nullptr);

    GVariantBuilder options;
    g_variant_builder_init(&options, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&options, "{sv}", "handle_token", g_variant_new_string(token.constData()));
    if (what.save)
        g_variant_builder_add(&options, "{sv}", "current_name", g_variant_new_string(what.name.toUtf8().constData()));
    else
        g_variant_builder_add(&options, "{sv}", "multiple", g_variant_new_boolean(what.several));
    if (!what.extensions.isEmpty()) {
        GVariantBuilder patterns, filters;
        g_variant_builder_init(&patterns, G_VARIANT_TYPE("a(us)"));
        QStringList names;
        for (const QString& extension : what.extensions) {
            // Patterns tell capitals apart, and files come from everywhere.
            QString either;
            for (const QChar c : extension)
                either += c.isLetter() ? QStringLiteral("[%1%2]").arg(c.toLower()).arg(c.toUpper()) : QString(c);
            g_variant_builder_add(&patterns, "(us)", 0u, ("*" + either).toUtf8().constData());
            names << "*" + extension;
        }
        g_variant_builder_init(&filters, G_VARIANT_TYPE("a(sa(us))"));
        g_variant_builder_add(&filters, "(sa(us))", names.join(QStringLiteral(", ")).toUtf8().constData(), &patterns);
        g_variant_builder_add(&options, "{sv}", "filters", g_variant_builder_end(&filters));
    }
    g_dbus_connection_call(bus, "org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop", "org.freedesktop.portal.FileChooser",
                           what.save ? "SaveFile" : "OpenFile",
                           g_variant_new("(ssa{sv})", parentWindow().constData(), what.title.toUtf8().constData(), &options), G_VARIANT_TYPE("(o)"),
                           G_DBUS_CALL_FLAGS_NONE, -1, nullptr, called, request);
}

} // namespace portal
