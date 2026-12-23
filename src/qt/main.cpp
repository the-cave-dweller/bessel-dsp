// JamesDSP for Linux phones, with the interface made with Qt Quick.
#include "Program.h"
#include "Window.h"
#include <QCoreApplication>

int main(int argc, char** argv)
{
    int status = 0;
    if (app::sideProcess(argc, argv, status))
        return status;
    // The program runs in the loop of GLib, and Qt has to live inside it.
    qunsetenv("QT_NO_GLIB");
    {
        // Qt sets the locale once, in the first application object. This one
        // spends it now: later, with the engine running, numbers would change
        // their decimal separator for a moment under its threads.
        int one = 1;
        QCoreApplication first(one, argv);
    }
    app::setLocale();

    GApplication* application = g_application_new(APP_ID, G_APPLICATION_HANDLES_COMMAND_LINE);
    {
        Window window(application, argv[0], argc == 1);
        app::Front front;
        front.show = [&window] { window.show(); };
        front.end = [&window] { window.end(); };
        status = app::run(application, argc, argv, front);
        if (window.failed() && status == 0)
            status = 1;
    }
    g_object_unref(application);
    return status;
}
