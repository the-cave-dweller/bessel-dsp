#include "Window.h"
#include "App.h"
#include "AppIcons.h"
#include "Apps.h"
#include "AutoEqBridge.h"
#include "Cards.h"
#include "Catalogue.h"
#include "CurveView.h"
#include "Equalizers.h"
#include "Icons.h"
#include "Library.h"
#include "Liveprog.h"
#include "Loop.h"
#include "Maps.h"
#include "Nav.h"
#include "Program.h"
#include "ResponseView.h"
#include "SettingsBridge.h"
#include "Status.h"
#include "Theme.h"
#include "Ui.h"
#include <QDirIterator>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <clocale>
#include <cstring>
#ifdef __GLIBC__
#include <malloc.h>
#endif

Window::Window(GApplication* application, char* program, bool onlyWindow)
    : application_(application), argv_{program, nullptr}, onlyWindow_(onlyWindow)
{
}

Window::~Window()
{
    end();
    if (qt_)
        loop::detach();
}

// ------------------------------------------------- objects that QML sees
// Every bridge between the core and QML is made here, in one line, under the
// name QML gives it. They are made with the window and go with it.
void Window::addBridges()
{
    QQmlContext* context = engine_->rootContext();
    QObject* owner = bridges_.get();
    auto add = [context](const char* name, auto* bridge) {
        context->setContextProperty(QString::fromLatin1(name), bridge);
        return bridge;
    };
    auto* texts = add("T", new TextMap(owner));
    auto* ui = add("ui", new Ui(owner));
    nav_ = add("nav", new Nav(owner));
    app_ = add("app", new App(application_, texts, ui, owner));
    add("dsp", new StoreMap(app::core().dsp, owner));
    add("prefs", new StoreMap(app::core().app, owner));
    add("theme", new Theme(owner));
    add("status", new Status(app_, owner));
    add("cards", new Cards(owner));
    add("settings", new SettingsBridge(ui, owner));
    add("apps", new Apps(owner));
    engine_->addImageProvider(QStringLiteral("application"), new AppIcons);
    add("equalizers", new Equalizers(ui, owner));
    add("catalogue", new Catalogue(owner));
    add("autoeq", new AutoEqBridge(ui, owner));
    qmlRegisterType<CurveView>("JamesDSP", 1, 0, "CurveView");
    qmlRegisterType<ResponseView>("JamesDSP", 1, 0, "ResponseView");
    add("library", new Library(ui, owner));
    liveprog::addTypes();
}

// ----------------------------------------------------------------- window
// Only the first time that there is something to show: a command, or a start
// with the session, needs no display.
bool Window::startQt()
{
    if (qt_)
        return true;
    // Qt would abort the program, and the sound with it.
    if (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY") && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        g_printerr("jamesdsp-mobile: there is no display to show the window on\n");
        return false;
    }
    QCoreApplication::setApplicationName(QStringLiteral("jamesdsp-mobile"));
    QCoreApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("JamesDSP"));
    QGuiApplication::setDesktopFileName(QStringLiteral(APP_ID));
    qt_ = std::make_unique<QGuiApplication>(argc_, argv_);
    if (std::strcmp(std::setlocale(LC_NUMERIC, nullptr), "C") != 0)
        app::setLocale();
    if (!loop::attach()) {
        g_printerr("jamesdsp-mobile: this Qt was built without GLib, and the program runs in its main loop\n");
        qt_.reset();
        return false;
    }
    // The program outlives its window.
    QGuiApplication::setQuitOnLastWindowClosed(false);
    QGuiApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral(APP_ID)));
    QQuickStyle::setStyle(QStringLiteral("Material"));
    return true;
}

void Window::show()
{
    if (closing_)
        destroy();
    if (window_) {
        window_->setWindowStates(window_->windowStates() & ~Qt::WindowMinimized);
        window_->show();
        window_->raise();
        window_->requestActivate();
        return;
    }
    if (!startQt()) {
        if (onlyWindow_) {
            failed_ = true;
            g_application_quit(application_);
        }
        return;
    }
    onlyWindow_ = false; // from here it is a program like any other
    build();
    if (!window_) {
        failed_ = true;
        destroy();
        g_application_quit(application_);
    }
}

void Window::build()
{
    bridges_ = std::make_unique<QObject>();
    engine_ = std::make_unique<QQmlEngine>();
    engine_->addImageProvider(QStringLiteral("icon"), new Icons);
    addBridges();
    connect(engine_.get(), &QQmlEngine::quit, this, [this] { g_application_quit(application_); });

    QQmlComponent component(engine_.get(), QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    QObject* root = component.create();
    window_ = qobject_cast<QQuickWindow*>(root);
    if (!window_) {
        for (const QQmlError& error : component.errors())
            g_printerr("%s\n", qPrintable(error.toString()));
        delete root;
        return;
    }
    const app::Store& prefs = app::core().app;
    window_->resize(static_cast<int>(prefs.num("window_width")), static_cast<int>(prefs.num("window_height")));
    window_->installEventFilter(this);
    window_->show();
    lookAtVisibility();

    // For screenshots and tests: opens a screen right away.
    const QString wanted = qEnvironmentVariable("JAMESDSP_OPEN");
    if (wanted == QLatin1String("every-file")) {
        // Every QML file through the compiler of this Qt, also the ones that
        // only a dialog or a menu loads. A complaint names its file and line.
        QDirIterator files(QStringLiteral(":/qml"), {QStringLiteral("*.qml")}, QDir::Files, QDirIterator::Subdirectories);
        while (files.hasNext()) {
            const QQmlComponent one(engine_.get(), QUrl(QStringLiteral("qrc") + files.next()));
            for (const QQmlError& error : one.errors())
                g_printerr("%s\n", qPrintable(error.toString()));
        }
    } else if (!wanted.isEmpty()) {
        QTimer::singleShot(300, nav_, [nav = nav_, wanted] { nav->open(wanted); });
    }
}

bool Window::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == window_) {
        switch (event->type()) {
        case QEvent::Expose:
        case QEvent::Show:
        case QEvent::Hide:
        case QEvent::WindowStateChange:
            // The state is set after the event is delivered.
            QMetaObject::invokeMethod(this, &Window::lookAtVisibility, Qt::QueuedConnection);
            break;
        case QEvent::Close:
            closed();
            break;
        default:
            break;
        }
    }
    return QObject::eventFilter(watched, event);
}

void Window::lookAtVisibility()
{
    if (window_ && app_)
        app_->setVisible(window_->isExposed() && window_->isVisible() && !(window_->windowStates() & Qt::WindowMinimized));
}

void Window::closed()
{
    if (closing_)
        return;
    closing_ = true;
    if (window_->visibility() == QWindow::Windowed && window_->width() > 0 && window_->height() > 0) {
        app::Store& prefs = app::core().app;
        prefs.set("window_width", static_cast<double>(window_->width()));
        prefs.set("window_height", static_cast<double>(window_->height()));
    }
    // Not from inside of an event of the window itself.
    QMetaObject::invokeMethod(this, [this] {
        if (!closing_)
            return; // shown again in the meantime
        destroy();
        app::windowClosed(application_);
    }, Qt::QueuedConnection);
}

void Window::destroy()
{
    closing_ = false;
    if (window_)
        window_->removeEventFilter(this);
    // The objects made by QML first, while what they use is there.
    delete window_;
    app_ = nullptr;
    nav_ = nullptr;
    engine_.reset();
    bridges_.reset();
#ifdef __GLIBC__
    // The program may run for days without a window: give its memory back.
    malloc_trim(0);
#endif
}

void Window::end() { destroy(); }
