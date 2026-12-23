// Where things are kept. Settings in the configuration folder of the user,
// the files of the effects (impulse responses, DDC, scripts, presets) in the
// data folder, both under jamesdsp-mobile.
#pragma once
#include <string>

namespace paths {

std::string config();    // $XDG_CONFIG_HOME/jamesdsp-mobile
std::string library();   // $XDG_DATA_HOME/jamesdsp-mobile: Convolver, DDC, Liveprog, Presets
std::string profiles();  // settings of each output
std::string assets();    // the files that come with the program
std::string autostart(); // the desktop entry that starts it with the session

// Creates the folders. False when the home of the user cannot be written.
bool prepare();
// Copies the files that come with the program into the library. Returns how
// many were written; existing ones are kept unless `replace`.
int installAssets(bool replace);

} // namespace paths
