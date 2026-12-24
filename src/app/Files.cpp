#include "Files.h"
#include "Archive.h"
#include "DesktopConf.h"
#include "Paths.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <glib.h>
#include <sstream>

namespace fs = std::filesystem;

namespace files {

namespace {

std::string lower(std::string s)
{
    gchar* l = g_utf8_strdown(s.c_str(), -1);
    s = l;
    g_free(l);
    return s;
}

void fail(std::string* error, const std::error_code& ec, const char* fallback = "")
{
    if (error)
        *error = ec ? ec.message() : fallback;
}

// Names never leave their folder.
bool plain(const std::string& name)
{
    return !name.empty() && name != "." && name != ".." && name.find('/') == std::string::npos;
}

} // namespace

std::string stem(const std::string& name)
{
    std::string base = name.substr(name.find_last_of('/') + 1);
    const size_t dot = base.find_last_of('.');
    return dot == std::string::npos || dot == 0 ? base : base.substr(0, dot);
}

std::string extension(const std::string& name)
{
    const std::string base = name.substr(name.find_last_of('/') + 1);
    const size_t dot = base.find_last_of('.');
    return dot == std::string::npos || dot == 0 ? std::string() : lower(base.substr(dot));
}

std::string path(const std::string& folder, const std::string& name)
{
    return paths::library() + "/" + folder + (name.empty() ? "" : "/" + name);
}

bool supported(const std::string& folder, const std::string& name)
{
    const std::string ext = extension(name);
    for (const auto& lib : archive::libraries())
        if (folder == lib.folder)
            for (const char* e : lib.extensions)
                if (ext == e)
                    return true;
    return false;
}

std::vector<std::string> list(const std::string& folder)
{
    std::vector<std::string> names;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(path(folder), ec)) {
        const std::string name = entry.path().filename().string();
        if (entry.is_regular_file(ec) && supported(folder, name))
            names.push_back(name);
    }
    std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) {
        const std::string x = lower(a), y = lower(b);
        return x == y ? a < b : x < y;
    });
    return names;
}

bool exists(const std::string& folder, const std::string& name)
{
    std::error_code ec;
    return plain(name) && fs::is_regular_file(path(folder, name), ec);
}

bool read(const std::string& folder, const std::string& name, std::string& data)
{
    gchar* text = nullptr;
    gsize size = 0;
    if (!plain(name) || !g_file_get_contents(path(folder, name).c_str(), &text, &size, nullptr))
        return false;
    data.assign(text, size);
    g_free(text);
    return true;
}

bool write(const std::string& folder, const std::string& name, const std::string& data, bool overwrite, std::string* error)
{
    std::error_code ec;
    if (!plain(name)) {
        fail(error, ec, "bad name");
        return false;
    }
    fs::create_directories(path(folder), ec);
    if (!overwrite && fs::exists(path(folder, name), ec)) {
        fail(error, std::make_error_code(std::errc::file_exists));
        return false;
    }
    GError* problem = nullptr;
    if (!g_file_set_contents(path(folder, name).c_str(), data.data(), (gssize)data.size(), &problem)) {
        if (error)
            *error = problem ? problem->message : "";
        g_clear_error(&problem);
        return false;
    }
    return true;
}

bool rename(const std::string& folder, const std::string& from, const std::string& to, std::string* error)
{
    std::error_code ec;
    if (!plain(from) || !plain(to) || fs::exists(path(folder, to), ec)) {
        fail(error, std::make_error_code(std::errc::file_exists));
        return false;
    }
    fs::rename(path(folder, from), path(folder, to), ec);
    fail(error, ec);
    return !ec;
}

bool copy(const std::string& folder, const std::string& from, const std::string& to, std::string* error)
{
    std::error_code ec;
    if (!plain(from) || !plain(to) || fs::exists(path(folder, to), ec)) {
        fail(error, std::make_error_code(std::errc::file_exists));
        return false;
    }
    fs::copy_file(path(folder, from), path(folder, to), ec);
    fail(error, ec);
    return !ec;
}

bool remove(const std::string& folder, const std::string& name, std::string* error)
{
    std::error_code ec;
    if (!plain(name) || !fs::remove(path(folder, name), ec)) {
        fail(error, ec, "not found");
        return false;
    }
    return true;
}

std::vector<std::string> importable(const std::string& folder)
{
    std::vector<std::string> extensions;
    for (const auto& lib : archive::libraries())
        if (folder == lib.folder)
            extensions.assign(lib.extensions.begin(), lib.extensions.end());
    if (folder == "Presets")
        extensions.push_back(".conf");
    return extensions;
}

// A preset or the settings of JamesDSP for Linux: kept as a preset of this
// program, with the files it names beside it or where it says.
static std::string importConf(const std::string& source, std::string* error)
{
    std::error_code ec;
    std::string text, name = archive::safeName(stem(fs::path(source).filename().string()));
    app::Values values;
    {
        std::ifstream in(source, std::ios::binary);
        std::ostringstream all;
        if (in && fs::file_size(source, ec) < (1u << 20))
            all << in.rdbuf();
        text = all.str();
    }
    if (!desktopconf::convert(text, fs::path(source).parent_path().string(), paths::library(), values)) {
        fail(error, ec, "unsupported");
        return {};
    }
    if (name.empty())
        name = "file";
    std::string target = name + ".tar";
    for (int n = 2; fs::exists(path("Presets", target), ec) && n < 1000; n++)
        target = name + " (" + std::to_string(n) + ").tar";
    return write("Presets", target, archive::makePreset(values, paths::library()), false, error) ? target : std::string();
}

std::string import(const std::string& folder, const std::string& source, std::string* error)
{
    std::error_code ec;
    const std::string original = fs::path(source).filename().string();
    if (folder == "Presets" && extension(original) == ".conf")
        return importConf(source, error);
    if (!supported(folder, original)) {
        fail(error, ec, "unsupported");
        return {};
    }
    std::string name = archive::safeName(stem(original));
    if (name.empty())
        name = "file";
    const std::string ext = extension(original);
    fs::create_directories(path(folder), ec);
    // A second file with the same name gets a number instead of replacing the first.
    std::string target = name + ext;
    for (int n = 2; fs::exists(path(folder, target), ec) && n < 1000; n++)
        target = name + " (" + std::to_string(n) + ")" + ext;
    fs::copy_file(source, path(folder, target), ec);
    if (ec) {
        fail(error, ec);
        return {};
    }
    fs::permissions(path(folder, target), fs::perms::owner_write | fs::perms::owner_read, fs::perm_options::add, ec);
    return target;
}

} // namespace files
