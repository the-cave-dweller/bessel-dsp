#include "Realtime.h"
#include <atomic>
#include <csignal>
#include <gio/gio.h>
#include <sched.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace audio {

namespace {

const int kPriority = 5;         // modest: below the sound server
const int kNice = -11;
const rlim_t kBudget = 150000;   // microseconds of real-time without a pause
const rlim_t kHardBudget = 200000; // the most RealtimeKit accepts

std::atomic<int> audioThread{0};

// An effect that takes longer than the sound it produces would hold a core
// in the real-time class. The kernel warns with this signal before killing:
// drop back to the normal class and keep playing as well as possible.
void overBudget(int)
{
    const int tid = audioThread.load();
    if (tid > 0) {
        struct sched_param normal = {};
        sched_setscheduler(tid, SCHED_OTHER, &normal);
    }
}

void limitBudget()
{
    struct sigaction action = {};
    action.sa_handler = overBudget;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    sigaction(SIGXCPU, &action, nullptr);
    struct rlimit limit = {kBudget, kHardBudget};
    setrlimit(RLIMIT_RTTIME, &limit);
}

void answered(GObject* source, GAsyncResult* result, gpointer data)
{
    GError* error = nullptr;
    GVariant* reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), result, &error);
    const bool realtime = GPOINTER_TO_INT(data) != 0;
    if (reply) {
        g_variant_unref(reply);
        g_debug("[audio] %s granted by RealtimeKit", realtime ? "real-time" : "high priority");
        return;
    }
    g_debug("[audio] RealtimeKit: %s", error ? error->message : "?");
    g_clear_error(&error);
    if (realtime) // second best
        g_dbus_connection_call(G_DBUS_CONNECTION(source), "org.freedesktop.RealtimeKit1", "/org/freedesktop/RealtimeKit1",
                               "org.freedesktop.RealtimeKit1", "MakeThreadHighPriority",
                               g_variant_new("(ti)", (guint64)audioThread.load(), kNice), nullptr, G_DBUS_CALL_FLAGS_NONE, 2000, nullptr,
                               answered, GINT_TO_POINTER(0));
}

void connected(GObject*, GAsyncResult* result, gpointer)
{
    GDBusConnection* bus = g_bus_get_finish(result, nullptr);
    if (!bus)
        return;
    g_dbus_connection_call(bus, "org.freedesktop.RealtimeKit1", "/org/freedesktop/RealtimeKit1", "org.freedesktop.RealtimeKit1",
                           "MakeThreadRealtime", g_variant_new("(tu)", (guint64)audioThread.load(), (guint32)kPriority), nullptr,
                           G_DBUS_CALL_FLAGS_NONE, 2000, nullptr, answered, GINT_TO_POINTER(1));
    g_object_unref(bus);
}

gboolean askRealtimeKit(gpointer)
{
    g_bus_get(G_BUS_TYPE_SYSTEM, nullptr, connected, nullptr);
    return G_SOURCE_REMOVE;
}

} // namespace

void makeThreadRealtime()
{
    const int tid = (int)syscall(SYS_gettid);
    audioThread = tid;
    limitBudget();
    struct sched_param param = {};
    param.sched_priority = kPriority;
    if (sched_setscheduler(tid, SCHED_RR | SCHED_RESET_ON_FORK, &param) == 0) {
        g_debug("[audio] real-time granted directly");
        return;
    }
    // The answer comes later and from the main thread: nothing here waits.
    g_idle_add(askRealtimeKit, nullptr);
}

} // namespace audio
