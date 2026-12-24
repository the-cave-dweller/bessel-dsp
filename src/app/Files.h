// The files of the effects: impulse responses, DDC files, scripts, presets.
#pragma once
#include <string>
#include <vector>

namespace files {

std::string stem(const std::string& name);      // "Liveprog/a.eel" -> "a"
std::string extension(const std::string& name); // ".eel", lower case
std::string path(const std::string& folder, const std::string& name = {});

// Names of the files of a folder that the effect can use, sorted.
std::vector<std::string> list(const std::string& folder);
bool supported(const std::string& folder, const std::string& name);
bool exists(const std::string& folder, const std::string& name);
bool read(const std::string& folder, const std::string& name, std::string& data);
// False with `error` set. Refuses to replace a file unless `overwrite`.
bool write(const std::string& folder, const std::string& name, const std::string& data, bool overwrite, std::string* error = nullptr);
bool rename(const std::string& folder, const std::string& from, const std::string& to, std::string* error = nullptr);
bool copy(const std::string& folder, const std::string& from, const std::string& to, std::string* error = nullptr);
bool remove(const std::string& folder, const std::string& name, std::string* error = nullptr);
// Copies a file from anywhere into the folder. The name it got, empty when refused.
// A .conf of JamesDSP for Linux goes into the presets as a preset of this program.
std::string import(const std::string& folder, const std::string& source, std::string* error = nullptr);
// The extensions `import` takes for the folder.
std::vector<std::string> importable(const std::string& folder);

} // namespace files
