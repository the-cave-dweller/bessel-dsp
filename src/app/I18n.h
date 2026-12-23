// Texts of the interface. The tables are those of RootlessJamesDSP, with
// its translations, plus the ones this program adds (own.json).
#pragma once
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace i18n {

// "system" follows the language of the session. Missing texts fall back to
// English.
void load(const std::string& language);
const std::string& current();
bool rightToLeft();

const char* t(const char* key);
inline const char* t(const std::string& key) { return t(key.c_str()); }
// Replaces %s, %d, %1$s... with the arguments.
std::string tf(const char* key, std::initializer_list<std::string> args);

// Code and the name each language gives itself.
const std::vector<std::pair<std::string, std::string>>& languages();

} // namespace i18n
