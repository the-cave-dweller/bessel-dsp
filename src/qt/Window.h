// The window and all that only lives with it: the QML engine and the objects
// between QML and the core. Closed, nothing of them is left but the
// QGuiApplication, and the core goes on.
#pragma once
#include <QObject>
#include <QPointer>
#include <gio/gio.h>
#include <memory>

class App;
class Nav;
class QGuiApplication;
class QQmlEngine;
class QQuickWindow;

class Window : public QObject {
    Q_OBJECT
public:
    // onlyWindow: the program was started just to show it. Without a display
    // it ends; otherwise it keeps processing.
    Window(GApplication* application, char* program, bool onlyWindow);
    ~Window() override;

    void show(); // makes the window, or raises the one there is
    void end();  // the program is stopping
    bool failed() const { return failed_; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool startQt();
    void addBridges();
    void build();
    void closed(); // by the person
    void destroy();
    void lookAtVisibility();

    GApplication* application_;
    // Qt keeps references to these two.
    int argc_ = 1;
    char* argv_[2];
    std::unique_ptr<QGuiApplication> qt_;
    std::unique_ptr<QObject> bridges_; // owner of the context objects
    std::unique_ptr<QQmlEngine> engine_;
    QPointer<QQuickWindow> window_;
    App* app_ = nullptr;
    Nav* nav_ = nullptr;
    bool onlyWindow_, failed_ = false, closing_ = false;
};
