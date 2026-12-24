#include "Guardian.h"
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <glib.h>
#include <pulse/pulseaudio.h>
#include <unistd.h>

namespace audio {

Guardian::~Guardian()
{
    if (fd_ >= 0)
        close(fd_);
}

void Guardian::say(const std::string& line)
{
    if (failed_)
        return;
    if (fd_ < 0) {
        char self[4096];
        ssize_t n = readlink("/proc/self/exe", self, sizeof(self) - 1);
        if (n <= 0) {
            failed_ = true;
            return;
        }
        self[n] = 0;
        char arg[] = "--guardian";
        char* argv[] = {self, arg, nullptr};
        int in = -1;
        GError* error = nullptr;
        // Not reaped: it outlives us on purpose, and init collects it.
        if (!g_spawn_async_with_pipes(nullptr, argv, nullptr, G_SPAWN_DEFAULT, nullptr, nullptr, nullptr, &in, nullptr, nullptr, &error)) {
            g_warning("[guardian] could not start: %s", error ? error->message : "?");
            g_clear_error(&error);
            failed_ = true;
            return;
        }
        fd_ = in;
        fcntl(fd_, F_SETFD, FD_CLOEXEC);
        fcntl(fd_, F_SETFL, fcntl(fd_, F_GETFL) | O_NONBLOCK);
    }
    if (write(fd_, line.data(), line.size()) < 0 && errno == EPIPE) {
        close(fd_);
        fd_ = -1;
    }
}

void Guardian::set(uint32_t module, const std::string& sinkName)
{
    say("set " + std::to_string(module) + " " + sinkName + "\n");
}

void Guardian::clear()
{
    if (fd_ >= 0)
        say("clear\n");
}

namespace {

struct Job {
    uint32_t module = PA_INVALID_INDEX;
    std::string sink;
    bool ours = false, done = false;
};

void checked(pa_context*, const pa_module_info* info, int eol, void* data)
{
    auto* job = static_cast<Job*>(data);
    if (eol || !info) {
        job->done = true;
        return;
    }
    // Indices start again when the server does: only a null sink with our
    // name is ours to remove.
    const std::string wanted = "sink_name=" + job->sink;
    job->ours = info->name && !std::strcmp(info->name, "module-null-sink") && info->argument && std::strstr(info->argument, wanted.c_str());
}

void unloaded(pa_context*, int, void* data)
{
    static_cast<Job*>(data)->done = true;
}

bool turn(pa_mainloop* loop, bool& flag)
{
    while (!flag)
        if (pa_mainloop_iterate(loop, 1, nullptr) < 0)
            return false;
    return true;
}

} // namespace

int guardianMain()
{
    // Whatever ends the program may be sent to the whole group.
    for (int sig : {SIGINT, SIGTERM, SIGHUP, SIGPIPE})
        signal(sig, SIG_IGN);

    Job job;
    char line[512];
    while (fgets(line, sizeof line, stdin)) {
        unsigned index = 0;
        char name[256] = "";
        if (sscanf(line, "set %u %255s", &index, name) == 2) {
            job.module = index;
            job.sink = name;
        } else if (!strncmp(line, "clear", 5)) {
            job.module = PA_INVALID_INDEX;
        }
    }
    if (job.module == PA_INVALID_INDEX)
        return 0;

    alarm(10); // never hang around
    pa_mainloop* loop = pa_mainloop_new();
    pa_context* context = pa_context_new(pa_mainloop_get_api(loop), "BesselDSP guardian");
    if (pa_context_connect(context, nullptr, PA_CONTEXT_NOAUTOSPAWN, nullptr) < 0)
        return 1;
    for (;;) {
        pa_context_state_t state = pa_context_get_state(context);
        if (state == PA_CONTEXT_READY)
            break;
        if (!PA_CONTEXT_IS_GOOD(state) || pa_mainloop_iterate(loop, 1, nullptr) < 0)
            return 1;
    }
    if (pa_operation* op = pa_context_get_module_info(context, job.module, checked, &job)) {
        turn(loop, job.done);
        pa_operation_unref(op);
    }
    if (job.ours) {
        job.done = false;
        if (pa_operation* op = pa_context_unload_module(context, job.module, unloaded, &job)) {
            turn(loop, job.done);
            pa_operation_unref(op);
        }
    }
    pa_context_disconnect(context);
    pa_context_unref(context);
    pa_mainloop_free(loop);
    return 0;
}

} // namespace audio
