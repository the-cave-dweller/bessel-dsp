// What every screen uses: texts, rows, cards, pages and dialogs, built on
// GTK 4 and libadwaita. Everything in the main thread.
#pragma once
#include "Core.h"
#include "I18n.h"
#include <adwaita.h>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace ui {

using app::Store;
using i18n::t;
using i18n::tf;
using Fn = std::function<void()>;
using Options = std::vector<std::pair<std::string, std::string>>; // value, text

inline app::Core& core() { return app::core(); }
inline Store& dsp() { return app::core().dsp; }
inline Store& prefs() { return app::core().app; }

std::string number(double value, int digits);  // without trailing zeros
std::string fixed(double value, int digits);   // with them
// Text typed by a person: either decimal separator. False when it is not a number.
bool typedNumber(const std::string& text, double& value);

// ------------------------------------------------------------- signals
// For signals whose arguments are not needed. The function dies with the object.
gulong on(gpointer object, const char* signal, Fn fn);
// The same, dropped when the widget `owner` goes away before the object does.
gulong onWhile(GtkWidget* owner, gpointer object, const char* signal, Fn fn);
// Signals of gestures that carry two numbers (a point or an offset).
gulong onPoint(gpointer object, const char* signal, std::function<void(double, double)> fn);
// A press and release on a widget that is not a button.
void onTap(GtkWidget* widget, Fn fn);
// Keys while the widget has the focus; answer true when the key was used.
void onKey(GtkWidget* widget, std::function<bool(guint key, GdkModifierType state)> fn);
void later(Fn fn, unsigned milliseconds = 0);

// --------------------------------------------------------------- pieces
GtkWidget* icon(const char* name, int size = 24);
void setIcon(GtkWidget* image, const char* name);
GtkWidget* iconButton(const char* icon, const std::string& tooltip, Fn fn);
GtkWidget* textButton(const std::string& label, Fn fn, const char* style = nullptr);
// A chip: an icon (may be null) and a label.
GtkWidget* chip(const char* icon, const std::string& label, Fn fn);
GtkWidget* text(const std::string& s, const char* style = nullptr);
GtkWidget* box(GtkOrientation orientation, int spacing, const std::vector<GtkWidget*>& children = {});
GtkWidget* note(const std::string& text, const char* icon = "info");
GtkWidget* empty(const std::string& text);
void clear(GtkWidget* container);
void addAll(GtkWidget* container, const std::vector<GtkWidget*>& children);
void setEnabled(GtkWidget* widget, bool on, const std::string& why = {});
void addStyle(GtkWidget* widget, const char* style);
void setStyle(GtkWidget* widget, const char* style, bool on);

// ----------------------------------------------------------------- rows
struct RowSpec {
    std::string title, summary;
    const char* icon = nullptr;
    Fn onclick;
    GtkWidget* end = nullptr;
    bool arrow = false;
};
GtkWidget* row(const RowSpec& spec);
void setSummary(GtkWidget* row, const std::string& text);
void setTitle(GtkWidget* row, const std::string& text);
GtkWidget* switchRow(Store& store, const std::string& key, const std::string& title, const std::string& off = {},
                     const std::string& on = {});
struct SliderSpec {
    std::string title;
    double min = 0, max = 1;
    const char* unit = "";
    int digits = 2;
    double step = 0; // 0: one unit of the last digit
    std::function<std::string(double)> text; // what to show instead of the number
};
GtkWidget* sliderRow(Store& store, const std::string& key, const SliderSpec& spec);
// A slider on its own: value, and a function called while it moves.
GtkWidget* slider(double min, double max, double value, std::function<void(double)> moved);
void setSlider(GtkWidget* slider, double value);
// A round control: turned by going around it with the finger, typed by
// touching its number.
struct KnobSpec {
    std::string title;
    double min = 0, max = 1;
    const char* unit = "";
    int digits = 1;
    double step = 0; // 0: one unit of the last digit
    std::function<std::string(double)> text;
};
GtkWidget* knob(Store& store, const std::string& key, const KnobSpec& spec);
GtkWidget* listRow(Store& store, const std::string& key, const std::string& title, std::function<Options()> options);
// A group of rows inside a card.
GtkWidget* rows(const std::vector<GtkWidget*>& children);
// A title and a card with rows, for the pages of settings.
GtkWidget* section(const std::string& title, const std::vector<GtkWidget*>& children);
struct CardSpec {
    std::string title;
    const char* icon = nullptr;
    const char* enable = nullptr; // key of its switch; null: always open
    std::vector<GtkWidget*> body;
};
GtkWidget* card(const CardSpec& spec);

// ---------------------------------------------------------------- pages
struct PageSpec {
    std::vector<GtkWidget*> actions; // at the end of the header
    Fn onclose;
    // Asked before leaving; answer true to leave. Null: always leave.
    std::function<void(std::function<void(bool)>)> ask;
    bool fill = false; // the content takes the whole page and scrolls by itself
};
AdwNavigationPage* openPage(const std::string& title, GtkWidget* content, PageSpec spec = {});
void closePage(AdwNavigationPage* page);
void setPageTitle(AdwNavigationPage* page, const std::string& title);
// The content of a page: its pieces one under another.
GtkWidget* column(const std::vector<GtkWidget*>& children);

// -------------------------------------------------------------- dialogs
void toast(const std::string& text);
void inform(const std::string& title, const std::string& text);
struct Answer {
    std::string id, label;
    int look = 0; // 1 suggested, 2 destructive
};
// done gets the id of the answer, empty when dismissed.
void ask(const std::string& title, const std::string& text, const std::vector<Answer>& answers, std::function<void(const std::string&)> done);
void confirm(const std::string& title, const std::string& text, Fn yes, const std::string& action = {}, bool destructive = false);
struct PromptSpec {
    std::string hint;
    bool multiline = false;
    std::function<std::string(const std::string&)> check; // the complaint, empty when good
};
void prompt(const std::string& title, const std::string& value, const PromptSpec& spec, std::function<void(const std::string&)> done);
void choose(const std::string& title, const Options& options, const std::string& current, std::function<void(const std::string&)> done);
void chooseMany(const std::string& title, const Options& options, const std::string& action,
                std::function<void(const std::vector<std::string>&)> done);
struct MenuItem {
    std::string label;
    const char* icon;
    Fn run;
};
void menu(GtkWidget* anchor, const std::vector<MenuItem>& items);
// A sheet with its own content and a row of buttons. Returns it; close with adw_dialog_close.
AdwDialog* sheet(const std::string& title, GtkWidget* content, const std::vector<GtkWidget*>& buttons, Fn closed = {});

void openFiles(const std::string& title, const std::vector<std::string>& extensions, bool several,
               std::function<void(const std::vector<std::string>&)> done);
void saveFile(const std::string& name, const std::string& data, std::function<void(bool)> done);
void openFolder(const std::string& path);
void openLink(const std::string& address);

// --------------------------------------------------------------- window
GtkWindow* window();           // null while it is closed
AdwNavigationView* navigation();
AdwToastOverlay* toasts();
void showWindow(AdwApplication* application);
// The bar at the top of a page. On a phone it has no window buttons: the
// shell closes and switches applications.
GtkWidget* headerBar();
void applyTheme();
bool dark();

// -------------------------------------------------------------- screens
GtkWidget* cards();
void openSettings(const char* page = nullptr);
void openApps();
void profileMenu();
const char* outputIcon(const std::string& kind);

struct LibrarySpec {
    std::string current; // "Folder/name", the one marked
    bool none = false;   // offers "none"
    std::string title;
};
// done gets "Folder/name", or empty for "none". Not called when dismissed.
void openLibrary(const std::string& folder, const LibrarySpec& spec, std::function<void(const std::string&)> done);
GtkWidget* fileRow(const std::string& folder, const std::string& key, const std::string& title);

// The catalogue of AutoEq, on GitHub. Without libsoup nothing is downloaded.
struct Headphone {
    std::string name, path, by; // path: its folder under "results"
};
// done gets the body, or the reason when it failed.
using Got = std::function<void(const std::string& body, const std::string& error)>;
bool online();
void download(const std::string& address, Got done);
// Address of a file of its folder: the name of the headphone plus `suffix`.
std::string headphoneFile(const Headphone& headphone, const std::string& suffix);
// The search page. picked gets the choice and a function to call when it is
// done with it: true closes the page, false leaves it open with the reason.
void searchHeadphones(std::function<void(const Headphone&, std::function<void(bool, const std::string&)>)> picked);
void openAutoEq();

void openGraphic();
void openParametric();
void openParams();
void openEditor(const std::string& name);

} // namespace ui
