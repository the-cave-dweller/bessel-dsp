// The life of the program, the same for every interface: one instance runs
// and keeps processing without a window; starting it again shows the window
// of the one that runs, or passes it a command.
#pragma once
#include <functional>
#include <gio/gio.h>

namespace app {

// What an interface gives the program.
struct Front {
    std::function<void()> show; // shows the window, making it when there is none
    std::function<void()> end;  // the program is stopping: the window goes, if any. May be empty
};

// First thing in main(): true when this process is not the program (the
// guardian of the virtual sink) and main() returns `status`.
bool sideProcess(int argc, char** argv, int& status);
// The locale of the session, with numbers read and written with a point.
// An interface that sets the locale by itself is told not to before this.
void setLocale();
// Runs `application`, made with G_APPLICATION_HANDLES_COMMAND_LINE, until it
// is told to quit.
int run(GApplication* application, int argc, char** argv, Front front);
// The last window was closed: the program ends, unless it stays in the background.
void windowClosed(GApplication* application);

} // namespace app
