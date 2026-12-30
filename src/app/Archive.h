// Presets (.tar) and backups (.tar.gz) of the mobile app, both directions.
#pragma once
#include "Defaults.h"
#include <string>
#include <vector>

namespace archive {

struct Entry { std::string name; std::string data; };       // data is binary safe
std::string pack(const std::vector<Entry>& entries);         // ustar with GNU long names
bool unpack(const std::string& tar, std::vector<Entry>& entries);   // false when corrupt
std::string gzip(const std::string& data);
bool gunzip(const std::string& data, std::string& out);

struct Library { const char* folder; std::vector<const char*> extensions; };
const std::vector<Library>& libraries();
const std::vector<std::string>& presetKeys();                // every key a preset holds, in group order
std::string safeName(const std::string& name);

enum class Error { None, Corrupt, IsBackup, NotBackup, Io };

// Preset of the phone app (.tar): each group of preferences as XML, the active Liveprog script and "metadata".
std::string makePreset(const app::Values& values, const std::string& libraryRoot);
// On success `values` holds every preset key (the default for those the preset does not mention) and the
// Liveprog script it carries has been written or merged into libraryRoot/Liveprog.
Error applyPreset(const std::string& bytes, const std::string& libraryRoot, app::Values& values);
// The settings alone: nothing is written.
Error presetValues(const std::string& bytes, app::Values& values);

std::string makeBackup(const app::Values& values, const std::string& libraryRoot, const std::vector<Entry>& profiles = {});        // .tar.gz
// clean: empty the libraries first. files: how many library files were written.
Error restoreBackup(const std::string& bytes, const std::string& libraryRoot, bool clean, app::Values& values, int* files, std::vector<Entry>* profiles = nullptr);
std::string backupName();                                    // besseldsp_backup_YYYY-MM-DD_HH-MM.tar.gz

} // namespace archive
