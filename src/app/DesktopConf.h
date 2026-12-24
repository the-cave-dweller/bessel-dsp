// Settings and presets of JamesDSP for Linux (JDSP4Linux): its audio.conf and
// its presets/*.conf. One way, into this program, whose own format is the one
// of the phone app.
#pragma once
#include "Defaults.h"
#include <string>

namespace desktopconf {

// Whether the text is one of those files.
bool looksLike(const std::string& text);

// Every key of a preset, from the text of a .conf. The impulse response, the
// DDC file and the script it names are looked for where it says, then by name
// around the .conf (`beside` is its folder) and in the library, and copied into
// the library. False when the text is not a .conf.
bool convert(const std::string& text, const std::string& beside, const std::string& libraryRoot, app::Values& values);

// The folder of JamesDSP for Linux in this account; empty when it has nothing to bring.
std::string folder();

struct Brought {
    int presets = 0;
    int files = 0;
};
// Its presets, its current settings as one more preset (`settingsName`) and
// its impulse responses, DDC files and scripts, into the library. What is
// already there is left alone, so a second time brings nothing.
Brought bringAll(const std::string& from, const std::string& libraryRoot, const std::string& settingsName);

} // namespace desktopconf
