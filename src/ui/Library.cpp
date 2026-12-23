// The file lists: impulse responses, DDC files, scripts and presets.
#include "Archive.h"
#include "Files.h"
#include "Ui.h"
#include <algorithm>
#include <memory>

namespace ui {

namespace {

const char* settingOf(const std::string& folder)
{
    if (folder == "Convolver") return "convolver_file";
    if (folder == "DDC") return "ddc_file";
    if (folder == "Liveprog") return "liveprog_file";
    return nullptr;
}

const char* titleOf(const std::string& folder)
{
    if (folder == "Convolver") return "convolver_impulse";
    if (folder == "DDC") return "ddc_file";
    if (folder == "Liveprog") return "liveprog_file";
    return "action_presets";
}

std::vector<std::string> extensionsOf(const std::string& folder)
{
    for (const auto& lib : archive::libraries())
        if (folder == lib.folder)
            return std::vector<std::string>(lib.extensions.begin(), lib.extensions.end());
    return {};
}

std::string lower(const std::string& s)
{
    gchar* l = g_utf8_strdown(s.c_str(), -1);
    std::string out = l;
    g_free(l);
    return out;
}

struct Library {
    std::string folder, current;
    bool none = false, presets = false;
    std::function<void(const std::string&)> done;
    GtkWidget* list = nullptr;
    GtkWidget* search = nullptr;
    AdwNavigationPage* page = nullptr;
    std::vector<std::string> names;
};
using LibraryPtr = std::shared_ptr<Library>;

void show(const LibraryPtr& lib);

void refresh(const LibraryPtr& lib)
{
    lib->names = files::list(lib->folder);
    show(lib);
}

// A file that a setting points to keeps being the chosen one under its new name.
void follow(const LibraryPtr& lib, const std::string& from, const std::string& to)
{
    if (const char* key = settingOf(lib->folder))
        if (dsp().get(key) == from)
            dsp().set(key, to);
    if (lib->current == from)
        lib->current = to;
}

std::function<std::string(const std::string&)> nameCheck(const LibraryPtr& lib, const std::string& extension, const std::string& except)
{
    return [lib, extension, except](const std::string& typed) -> std::string {
        const std::string name = archive::safeName(typed);
        if (name.empty())
            return t("x_name_needed");
        for (const std::string& other : lib->names)
            if (other != except && lower(other) == lower(name + extension))
                return t("filelibrary_file_exists");
        return {};
    };
}

void pick(const LibraryPtr& lib, const std::string& name)
{
    if (lib->presets) {
        if (core().loadPreset(name)) {
            toast(tf("filelibrary_preset_loaded", {files::stem(name)}));
            closePage(lib->page);
        } else {
            inform(t("filelibrary_corrupted_title"), tf("filelibrary_preset_load_failed", {files::stem(name)}));
        }
        return;
    }
    auto done = lib->done;
    const std::string result = name.empty() ? std::string() : lib->folder + "/" + name;
    closePage(lib->page);
    if (done)
        done(result);
}

void fileMenu(const LibraryPtr& lib, const std::string& file, GtkWidget* anchor)
{
    const std::string name = files::stem(file), ext = files::extension(file), path = lib->folder + "/" + file;
    std::vector<MenuItem> items;
    if (lib->presets)
        items.push_back({t("filelibrary_context_load"), "check", [lib, file] { pick(lib, file); }});
    if (lib->folder == "Liveprog")
        items.push_back({t("filelibrary_context_edit"), "edit", [file] { openEditor(file); }});
    if (lib->presets)
        items.push_back({t("filelibrary_context_overwrite"), "save", [name] {
            confirm(t("x_overwrite_title"), tf("x_overwrite_preset", {name}), [name] {
                std::string error;
                if (core().savePreset(name, &error))
                    toast(tf("filelibrary_preset_overwritten", {name}));
                else
                    toast(error);
            });
        }});
    items.push_back({t("filelibrary_context_rename"), "edit", [lib, file, name, ext, path] {
        PromptSpec p;
        p.hint = t("filelibrary_new_file_name");
        p.check = nameCheck(lib, ext, file);
        prompt(t("filelibrary_context_rename"), name, p, [lib, file, name, ext, path](const std::string& typed) {
            const std::string to = archive::safeName(typed);
            if (to == name)
                return;
            std::string error;
            if (files::rename(lib->folder, file, to + ext, &error)) {
                follow(lib, path, lib->folder + "/" + to + ext);
                toast(tf("filelibrary_renamed", {to}));
            } else {
                toast(error);
            }
            core().filesChanged(lib->folder);
        });
    }});
    items.push_back({t("filelibrary_context_duplicate"), "add", [lib, file, name, ext] {
        PromptSpec p;
        p.hint = t("filelibrary_new_file_name");
        p.check = nameCheck(lib, ext, {});
        prompt(t("filelibrary_context_duplicate"), name, p, [lib, file, ext](const std::string& typed) {
            std::string error;
            if (!files::copy(lib->folder, file, archive::safeName(typed) + ext, &error))
                toast(error);
            core().filesChanged(lib->folder);
        });
    }});
    items.push_back({t("x_save_copy"), "launch", [lib, file] {
        std::string data;
        if (files::read(lib->folder, file, data))
            saveFile(file, data, {});
    }});
    items.push_back({t("filelibrary_context_delete"), "delete", [lib, file, name, path] {
        confirm(t("x_delete_title"), tf("x_delete_file", {name}), [lib, file, name, path] {
            std::string error;
            if (files::remove(lib->folder, file, &error)) {
                follow(lib, path, "");
                toast(tf("filelibrary_deleted", {name}));
            } else {
                toast(error);
            }
            core().filesChanged(lib->folder);
        }, t("delete"), true);
    }});
    menu(anchor, items);
}

GtkWidget* item(const LibraryPtr& lib, const std::string& file)
{
    GtkWidget* r = row({file.empty() ? std::string(t("x_none")) : files::stem(file)});
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(r), TRUE);
    if (!lib->presets) {
        GtkWidget* mark = gtk_check_button_new();
        gtk_check_button_set_active(GTK_CHECK_BUTTON(mark), file.empty() ? lib->current.empty() : lib->current == lib->folder + "/" + file);
        gtk_widget_set_can_target(mark, FALSE);
        gtk_widget_set_can_focus(mark, FALSE);
        addStyle(mark, "selection-mode");
        adw_action_row_add_prefix(ADW_ACTION_ROW(r), mark);
    }
    if (!file.empty()) {
        GtkWidget* more = iconButton("more_vert", std::string(t("x_more")) + ": " + files::stem(file), {});
        on(more, "clicked", [lib, file, more] { fileMenu(lib, file, more); });
        adw_action_row_add_suffix(ADW_ACTION_ROW(r), more);
    }
    on(r, "activated", [lib, file] { pick(lib, file); });
    return r;
}

void show(const LibraryPtr& lib)
{
    const std::string wanted = lower(gtk_editable_get_text(GTK_EDITABLE(lib->search)));
    gtk_widget_set_visible(lib->search, lib->names.size() >= 8);
    clear(lib->list);
    bool any = false;
    if (lib->none && wanted.empty()) {
        gtk_list_box_append(GTK_LIST_BOX(lib->list), item(lib, ""));
        any = true;
    }
    for (const std::string& name : lib->names) {
        if (!wanted.empty() && lower(name).find(wanted) == std::string::npos)
            continue;
        gtk_list_box_append(GTK_LIST_BOX(lib->list), item(lib, name));
        any = true;
    }
    gtk_widget_set_visible(lib->list, any);
    GtkWidget* nothing = static_cast<GtkWidget*>(g_object_get_data(G_OBJECT(lib->list), "jd-empty"));
    gtk_widget_set_visible(nothing, !any);
    gtk_label_set_text(GTK_LABEL(nothing), !lib->names.empty() ? t("autoeq_no_results") : lib->presets ? t("filelibrary_no_presets") : t("x_empty_folder"));
}

void importFiles(const LibraryPtr& lib)
{
    openFiles(t("action_import"), extensionsOf(lib->folder), true, [lib](const std::vector<std::string>& paths) {
        int added = 0;
        std::string refused;
        for (const std::string& path : paths) {
            if (files::import(lib->folder, path).empty())
                refused += (refused.empty() ? "" : "\n") + path.substr(path.find_last_of('/') + 1);
            else
                added++;
        }
        if (!refused.empty())
            inform(t("filelibrary_unsupported_format_title"), refused);
        if (added) {
            core().filesChanged(lib->folder);
            toast(tf("x_imported", {std::to_string(added)}));
        }
    });
}

void newPreset(const LibraryPtr& lib)
{
    PromptSpec p;
    p.hint = t("filelibrary_new_file_name");
    p.check = [](const std::string& typed) { return archive::safeName(typed).empty() ? std::string(t("x_name_needed")) : std::string(); };
    prompt(t("filelibrary_context_new_preset_long"), "", p, [lib](const std::string& typed) {
        const std::string name = archive::safeName(typed);
        bool exists = false;
        for (const std::string& other : lib->names)
            exists = exists || lower(other) == lower(name + ".tar");
        auto save = [name, exists] {
            std::string error;
            if (core().savePreset(name, &error))
                toast(tf(exists ? "filelibrary_preset_overwritten" : "filelibrary_preset_created", {name}));
            else
                toast(std::string(t("filelibrary_preset_save_failed")) + ": " + error);
        };
        if (exists)
            confirm(t("filelibrary_file_exists"), tf("x_overwrite_preset", {name}), save);
        else
            save();
    });
}

void newScript(const LibraryPtr& lib)
{
    PromptSpec p;
    p.hint = t("filelibrary_new_file_name");
    p.check = nameCheck(lib, ".eel", {});
    prompt(t("x_new_script"), "", p, [lib](const std::string& typed) {
        std::string name = archive::safeName(typed);
        if (files::extension(name) == ".eel")
            name = files::stem(name);
        std::string error;
        if (!files::write("Liveprog", name + ".eel", "desc: " + name + "\n\n@init\n\n@sample\n", false, &error)) {
            toast(error);
            return;
        }
        core().filesChanged("Liveprog");
        openEditor(name + ".eel");
    });
}

} // namespace

void openLibrary(const std::string& folder, const LibrarySpec& spec, std::function<void(const std::string&)> done)
{
    auto lib = std::make_shared<Library>();
    lib->folder = folder;
    lib->current = spec.current;
    lib->none = spec.none;
    lib->presets = folder == "Presets";
    lib->done = std::move(done);

    lib->search = gtk_search_entry_new();
    gtk_search_entry_set_placeholder_text(GTK_SEARCH_ENTRY(lib->search), t("app_list_search"));
    lib->list = rows({});
    gtk_widget_remove_css_class(lib->list, "jd-rows");
    addStyle(lib->list, "boxed-list");
    GtkWidget* nothing = empty("");
    g_object_set_data(G_OBJECT(lib->list), "jd-empty", nothing);
    on(lib->search, "search-changed", [lib] { show(lib); });

    GtkWidget* add = iconButton(lib->presets || folder == "Liveprog" ? "add" : "download", t(lib->presets || folder == "Liveprog" ? "add" : "action_import"), {});
    on(add, "clicked", [lib, add] {
        if (lib->presets)
            menu(add, {{t("filelibrary_context_new_preset"), "add", [lib] { newPreset(lib); }}, {t("action_import"), "download", [lib] { importFiles(lib); }}});
        else if (lib->folder == "Liveprog")
            menu(add, {{t("x_new_script"), "add", [lib] { newScript(lib); }}, {t("action_import"), "download", [lib] { importFiles(lib); }}});
        else
            importFiles(lib);
    });
    GtkWidget* open = iconButton("launch", t("x_open_folder"), [folder] { openFolder(files::path(folder)); });

    GtkWidget* content = column({lib->search, lib->list, nothing});
    PageSpec page;
    page.actions = {add, open};
    lib->page = openPage(spec.title.empty() ? std::string(t(titleOf(folder))) : spec.title, content, page);
    if (!lib->page)
        return;
    // The closures above hold the library; the page must not be held by it in turn.
    core().listen(content, app::Topic::Files, [lib] {
        if (core().folder() == lib->folder)
            refresh(lib);
    });
    refresh(lib);
}

} // namespace ui
