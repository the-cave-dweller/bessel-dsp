// Removes the virtual sink when the program dies without doing it.
//
// In PipeWire the virtual sink belongs to the client that made it and goes
// away with it. A PulseAudio module stays loaded: if the program were killed
// (out of memory on a phone, a crash), the applications would keep playing
// into a sink that nobody listens to, in silence, until the next login.
//
// A small child process holds the read end of a pipe. When the other end
// closes, for whatever reason, it unloads the module and the server moves the
// applications back to the default output.
#pragma once
#include <cstdint>
#include <string>

namespace audio {

class Guardian {
public:
    ~Guardian();
    // The module that has to go, or clear() once it is gone.
    void set(uint32_t module, const std::string& sinkName);
    void clear();

private:
    void say(const std::string& line);
    int fd_ = -1;
    bool failed_ = false;
};

// The child: `jamesdsp-mobile --guardian`, with the pipe as standard input.
int guardianMain();

} // namespace audio
