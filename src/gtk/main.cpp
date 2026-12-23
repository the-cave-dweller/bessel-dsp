// JamesDSP for Linux phones, with the interface made with GTK and libadwaita.
#include "Program.h"
#include "Ui.h"

namespace {

void windowGone(GtkApplication* application, GtkWindow*, gpointer)
{
    if (!gtk_application_get_windows(application))
        app::windowClosed(G_APPLICATION(application));
}

} // namespace

int main(int argc, char** argv)
{
    int status = 0;
    if (app::sideProcess(argc, argv, status))
        return status;
    // GTK would set the locale again when it starts.
    gtk_disable_setlocale();
    app::setLocale();

    AdwApplication* application = adw_application_new(APP_ID, G_APPLICATION_HANDLES_COMMAND_LINE);
    g_signal_connect(application, "window-removed", G_CALLBACK(windowGone), nullptr);
    app::Front front;
    front.show = [application] { ui::showWindow(application); };
    status = app::run(G_APPLICATION(application), argc, argv, front);
    g_object_unref(application);
    return status;
}
