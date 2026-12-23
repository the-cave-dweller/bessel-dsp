#include "Loop.h"
#include <QAbstractEventDispatcher>
#include <QCoreApplication>
#include <QEvent>
#include <glib.h>

namespace loop {

namespace {

// The events of Qt arrive through its GLib sources whoever runs the loop. Two
// things only happen in QEventLoop, and there is none here:
//  - The dispatcher says that it is about to sleep, and that it woke up. Qt
//    and its platform plugins hang from those signals what must not wait,
//    such as sending what they have for the compositor.
//  - Objects given to deleteLater() from outside of an event of Qt (from a
//    callback of the core) are deleted when the loop is reached again.
// GLib calls this in place of poll(), which is the same moment.
gint sleepUntilEvent(GPollFD* fds, guint count, gint timeout)
{
    QAbstractEventDispatcher* dispatcher = QAbstractEventDispatcher::instance();
    if (!dispatcher || timeout == 0)
        return g_poll(fds, count, timeout);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    Q_EMIT dispatcher->aboutToBlock();
    // What this posted wakes the context up through one of the fds.
    const gint ready = g_poll(fds, count, timeout);
    Q_EMIT dispatcher->awake();
    return ready;
}

} // namespace

bool attach()
{
    const QAbstractEventDispatcher* dispatcher = QAbstractEventDispatcher::instance();
    if (!dispatcher || !dispatcher->inherits("QEventDispatcherGlib"))
        return false;
    g_main_context_set_poll_func(nullptr, sleepUntilEvent);
    return true;
}

void detach() { g_main_context_set_poll_func(nullptr, nullptr); }

} // namespace loop
