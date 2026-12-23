#include "Paths.h"
#include "Archive.h"
#include <filesystem>
#include <glib.h>

namespace fs = std::filesystem;

namespace paths {

namespace {
const char* kName = "jamesdsp-mobile";
}

std::string config() { return std::string(g_get_user_config_dir()) + "/" + kName; }
std::string library() { return std::string(g_get_user_data_dir()) + "/" + kName; }
std::string profiles() { return config() + "/profiles"; }
std::string autostart() { return std::string(g_get_user_config_dir()) + "/autostart/" APP_ID ".desktop"; }

std::string assets()
{
    // Set by the tests and when running from the build folder.
    if (const char* dir = g_getenv("JAMESDSP_ASSETS"))
        return dir;
    return PKGDATADIR "/assets";
}

bool prepare()
{
    std::error_code ec;
    fs::create_directories(profiles(), ec);
    for (const auto& lib : archive::libraries())
        fs::create_directories(library() + "/" + lib.folder, ec);
    fs::create_directories(library() + "/Presets", ec);
    return fs::is_directory(config(), ec) && fs::is_directory(library(), ec);
}

int installAssets(bool replace)
{
    int written = 0;
    std::error_code ec;
    for (const auto& lib : archive::libraries()) {
        const fs::path from = fs::path(assets()) / lib.folder, to = fs::path(library()) / lib.folder;
        if (!fs::is_directory(from, ec))
            continue;
        fs::create_directories(to, ec);
        for (const auto& entry : fs::directory_iterator(from, ec)) {
            if (!entry.is_regular_file(ec))
                continue;
            const fs::path target = to / entry.path().filename();
            if (fs::exists(target, ec) && !replace)
                continue;
            fs::copy_file(entry.path(), target, fs::copy_options::overwrite_existing, ec);
            if (!ec) {
                // Packages install them read-only; the user may want to edit a script.
                fs::permissions(target, fs::perms::owner_write, fs::perm_options::add, ec);
                written++;
            }
        }
    }
    return written;
}

} // namespace paths
