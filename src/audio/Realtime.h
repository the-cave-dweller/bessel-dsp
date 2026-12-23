// Scheduling of the audio thread. A phone that is opening an application has
// every core busy; without priority the sound breaks up at that moment.
#pragma once

namespace audio {

// Called in the thread that processes the sound. Tries the real-time class
// directly, then through RealtimeKit, then a high priority; whatever the
// system grants. Safe to call when nothing is granted.
void makeThreadRealtime();

} // namespace audio
