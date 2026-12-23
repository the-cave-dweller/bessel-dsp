// Qt inside a GLib main loop that Qt does not run.
#pragma once

namespace loop {

// After the QGuiApplication is made. False when its events do not go through
// GLib: nothing would work.
bool attach();
void detach(); // before the QGuiApplication goes

} // namespace loop
