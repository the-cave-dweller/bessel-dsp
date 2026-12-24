#include "I18n.h"
#include "Json.h"
#include <gio/gio.h>
#include <map>

namespace i18n {

namespace {

std::map<std::string, std::string> table; // stable addresses: t() hands out pointers
std::string active = "en";

bool readResource(const std::string& name, Json& out)
{
    const std::string path = std::string(RESOURCE_PATH "/lang/") + name + ".json";
    GBytes* bytes = g_resources_lookup_data(path.c_str(), G_RESOURCE_LOOKUP_FLAGS_NONE, nullptr);
    if (!bytes)
        return false;
    gsize size = 0;
    const char* data = static_cast<const char*>(g_bytes_get_data(bytes, &size));
    const bool ok = Json::parse(std::string(data, size), out);
    g_bytes_unref(bytes);
    return ok;
}

void merge(const Json& strings)
{
    for (const auto& entry : strings.members())
        if (!entry.second.text().empty())
            table[entry.first] = entry.second.text();
}

bool known(const std::string& code)
{
    for (const auto& l : languages())
        if (l.first == code)
            return true;
    return false;
}

std::string systemLanguage()
{
    for (const gchar* const* names = g_get_language_names(); names && *names; names++) {
        std::string name = *names;
        name = name.substr(0, name.find_first_of(".@"));
        for (char& c : name)
            if (c == '_')
                c = '-';
        if (name == "C" || name == "POSIX")
            continue;
        if (known(name))
            return name;
        const std::string base = name.substr(0, name.find('-'));
        if (base == "zh")
            return name.find("TW") != std::string::npos || name.find("HK") != std::string::npos
                       || name.find("Hant") != std::string::npos ? "zh-TW" : "zh-CN";
        if (base == "pt")
            return name.find("BR") != std::string::npos ? "pt-BR" : "pt-PT";
        if (base == "no" || base == "nn")
            return "nb";
        if (known(base))
            return base;
    }
    return "en";
}

} // namespace

const std::vector<std::pair<std::string, std::string>>& languages()
{
    static const std::vector<std::pair<std::string, std::string>> all = {
        {"af", "Afrikaans"}, {"ar", "العربية"}, {"az", "Azərbaycanca"}, {"bg", "Български"}, {"ca", "Català"},
        {"cs", "Čeština"}, {"da", "Dansk"}, {"de", "Deutsch"}, {"el", "Ελληνικά"}, {"en", "English"},
        {"es", "Español"}, {"fa", "فارسی"}, {"fi", "Suomi"}, {"fr", "Français"}, {"he", "עברית"},
        {"hi", "हिन्दी"}, {"hr", "Hrvatski"}, {"hu", "Magyar"}, {"id", "Indonesia"}, {"it", "Italiano"},
        {"ja", "日本語"}, {"ko", "한국어"}, {"lt", "Lietuvių"}, {"lv", "Latviešu"}, {"ms", "Melayu"},
        {"nb", "Norsk bokmål"}, {"nl", "Nederlands"}, {"pl", "Polski"}, {"pt-BR", "Português (Brasil)"},
        {"pt-PT", "Português (Portugal)"}, {"ro", "Română"}, {"ru", "Русский"}, {"sk", "Slovenčina"},
        {"sl", "Slovenščina"}, {"sr", "Српски"}, {"sv", "Svenska"}, {"th", "ไทย"}, {"tr", "Türkçe"},
        {"uk", "Українська"}, {"vi", "Tiếng Việt"}, {"zh-CN", "简体中文"}, {"zh-TW", "繁體中文"},
    };
    return all;
}

void load(const std::string& language)
{
    active = language.empty() || language == "system" || !known(language) ? systemLanguage() : language;
    table.clear();
    Json own, strings;
    readResource("own", own);
    if (readResource("en", strings))
        merge(strings);
    merge(own["en"]);
    if (active != "en") {
        if (readResource(active, strings))
            merge(strings);
        merge(own[active.c_str()]);
    }
    // The texts of the Android app that name the program say the name of this one.
    for (const char* key : {"editor_engine_down", "editor_engine_down_title", "revert_confirmation"}) {
        const auto it = table.find(key);
        if (it == table.end())
            continue;
        std::string& text = it->second;
        for (size_t at = text.find("JamesDSP"); at != std::string::npos; at = text.find("JamesDSP", at + 9))
            text.replace(at, 8, "BesselDSP");
    }
}

const std::string& current() { return active; }

bool rightToLeft() { return active == "ar" || active == "fa" || active == "he"; }

const char* t(const char* key)
{
    auto it = table.find(key);
    return it == table.end() ? key : it->second.c_str();
}

std::string tf(const char* key, std::initializer_list<std::string> args)
{
    const std::string text = t(key);
    std::string out;
    size_t next = 0;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] != '%' || i + 1 >= text.size()) {
            out += text[i];
            continue;
        }
        size_t j = i + 1, index = 0;
        bool positional = false;
        while (j < text.size() && g_ascii_isdigit(text[j]))
            index = index * 10 + (size_t)(text[j++] - '0');
        if (j < text.size() && text[j] == '$' && index > 0) {
            positional = true;
            j++;
        } else {
            j = i + 1;
        }
        if (j < text.size() && text[j] == '%' && !positional) {
            out += '%';
            i = j;
        } else if (j < text.size() && (text[j] == 's' || text[j] == 'd')) {
            const size_t at = positional ? index - 1 : next++;
            if (at < args.size())
                out += *(args.begin() + at);
            i = j;
        } else {
            out += text[i];
        }
    }
    return out;
}

} // namespace i18n
