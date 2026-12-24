# The Qt interface

A second interface for the program, in Qt 6 Quick, built with `-Dui=qt`. The GTK one (`src/gtk`) is the reference of
what every screen has and does. Both sit on the same core (`src/app`): same settings, files, texts, icons and command line.

```sh
meson setup build-qt -Dui=qt && ninja -C build-qt
```

## How it is made

- **`main.cpp`** hands the program to `app::run()` (`src/app/Program.h`). The main loop is the one of GLib, not
  `QGuiApplication::exec()`. `Loop.cpp` adds what Qt expects of its own loop: `aboutToBlock`/`awake`, and the
  `deleteLater()` called from a callback of the core.
- **`Window.cpp`** makes the QGuiApplication the first time a window is needed, and the QML engine, the bridges and the
  window each time it is shown. Closing the window destroys the last three; the core goes on. So **a bridge must not
  keep anything that has to outlive the window**, and must drop what it listens to (`Watch.h` does).
- **Bridges** are the C++ objects QML sees: `app dsp prefs T theme status cards ui nav`.
- **`qml/`**: `Main.qml` (window and stack of pages), `DialogLayer.qml`, the components, the main screen. **`qml/pages/`**: the
  other screens.

## Rules

- Qt **6.8** is the minimum and the ceiling (Debian 13): look at the "since" note of what you are not sure about.
- Touch targets of 44 px or more. Nothing may need hover, a right click or a keyboard.
- No polling and no idle animation. A timer runs only while `app.visible` and there is something to show.
- Content is at most 640 px wide; `AppPage` does it for its column. Look at everything at 360 px, in Spanish, in dark.
- Colours come from `theme`, texts from `T`. In a `Label` that is not centred write `horizontalAlignment: Text.AlignLeft`: it is
  what sends it to the right in Arabic, whatever its letters are.
- A text field takes the focus only when the person asked to write: focus raises the keyboard of the phone.
- Do not name a component or a property as one of Qt (`Row`, `Page`, `spacing` of a Popup): some are final.
- Where Qt is built with journald, its warnings do not reach a redirected stderr: test with `QT_FORCE_STDERR_LOGGING=1`.

## Settings and texts

```qml
visible: dsp.bass_enable                       // audio.conf; bool, number or string, by the type of its default
onActivated: prefs.theme = "honey"             // app.conf; written at once, every binding follows
dsp[key] = dsp.fallback(key)                   // the default value
text: T.bass_enable                            // keys of data/lang/*.json; follows a change of language
text: app.tf(T.x_parameters, [count])          // give the text (T.key), not the key: that is what the binding follows
```

An unknown key is `undefined`: settings are declared in `src/app/Defaults.h` and `Core.cpp` (`appDefaults`).

## The bridges

| Object | Has |
|---|---|
| `app` | `version`, `rtl`, `visible`, `editing` (set by the script editor while open: no toasts of script errors), `tf()`, `number(v, digits)`, `fixed(v, digits)`, `typed(text)` → number or NaN, `stem(file)`, `revert()`, `restartAudio()`, `quit()`, `openLink()`, `openFolder()` |
| `theme` | `dark`, the 13 roles of `ui::Palette` by name (`primary`, `onPrimary`, `surfaceVariant`…), `card`, `raised` (dialogs), `fab`, `onFab`, `error`, `all` (for the picker: `[{id, title, primary}]`, title is a key of `T`) |
| `status` | `state` (`off connecting nooutput idle running failed`), `text`, `detail`, `server`, `output`, `outputId`, `outputIcon`, `rate`, `delay`, `outputs` (`[{name, id, text, icon, kind, rate, isDefault}]`), `level` (0–1) and `load`, which move only while playing and visible |
| `equalizers` | `presets`, `presetOf(text)`, `setGain()`, `setGains()`, and the texts of the graphic and parametric equalizers as lists and back |
| `cards` | `rateFiles`, `setRateFile(rate, file)`, `script` (`{name, found, parameters}`), `goodImpulseSettings(text)` |
| `ui`, `nav` | dialogs and screens, below |

### Adding a bridge

1. `Library.h`/`Library.cpp`: a `QObject` with `Q_PROPERTY`, `Q_INVOKABLE` and signals. `Q_SIGNALS`/`Q_EMIT`, not the lower case ones.
   Listen to the core with a `Watches` member: `watches_.topic(app::Topic::Files, …)`, `watches_.keys(app::core().dsp, {"ddc_file"}, …)`.
2. `meson.build`: the header in `qt_headers`, the source in `qt_sources`.
3. `Window::addBridges()`: one line, `add("library", new Library(ui, owner));`. That is its name in QML.

Expected names: `library`, `equalizers`, `liveprog`, `autoeq`, `settings`. An item painted in C++ is registered with
`qmlRegisterType` in the same function.

## Screens

`nav.open(name, params, done)` opens one, from QML or C++ (`Nav.h`). **There is no list of screens**: the name is the file.

| Name | File |
|---|---|
| `apps` | `pages/Apps.qml` |
| `library:DDC` | `pages/Library.qml`, with `argument: "DDC"` |
| `settings:audio` | `pages/SettingsAudio.qml` if it exists, else `pages/Settings.qml` with `argument: "audio"` |

Without a file, `Placeholder.qml` opens and shows what it was asked. `JAMESDSP_OPEN` takes these same names.

Adding one: write `qml/pages/Apps.qml` and list it in a `.qrc`. Give your area its own (`settings.qrc`, with
`<file>qml/pages/Apps.qml</file>`) and add it to `qt_resources` in `meson.build`, so that nobody shares `main.qrc`.

```qml
import QtQuick
import QtQuick.Controls.Material
import ".."                                    // the components

AppPage {
    property string current                    // every key of params must be a property
    title: T.action_blocked_apps
    actions: IconButton { name: "add"; text: T.x_more; onClicked: … }
    Section {
        title: T.x_audio
        SwitchRow { key: "profiles"; title: T.profiles_enable }
    }
}
```

The caller gets the answer of `finish(result)`; it is not called when the page is left with the arrow. The result is
plain data (text, number, list, object), not functions or items.

```qml
nav.open("library:DDC", { current: dsp.ddc_file, none: true }, file => dsp.ddc_file = file)
```

`nav.sheet(name, params, done)` does the same with a file whose root is a `Sheet`.

**`AppPage`**: `title`, `argument`, `actions` (header), children (a column that scrolls), or `body: ListView { anchors.fill: parent }`
for what scrolls by itself, `footer` (one item with a `height`), `gap`, `flickable`. `askLeave: leave => ui.confirm(…, leave)` asks before
leaving. `finish(result)`, `leave()`, `back()`, signal `closed()`.

**`Sheet`**: `title`, `argument`, children, `buttons` (foot), `gap`, `finish(result)`, `close()`, signal `closed()`.

## Dialogs, sheets, menus, toasts

```qml
ui.toast(text)
ui.inform(title, text)
ui.confirm(title, text, () => …, { action: T.delete, destructive: true })      // the last is optional
ui.ask(title, text, [{ id: "a", label: "A", suggested: true }, …], id => …)    // "" when dismissed
ui.prompt(title, value, text => …, { hint: "…", multiline: false, check: text => "" /* or the complaint */ })
ui.choose(title, [{ value: "a", text: "A", detail: "second line" }], current, value => …)
ui.chooseMany(title, options, action, values => …)
ui.menu(button, [{ text: "…", icon: "delete", run: () => … }])
ui.openFiles(title, [".irs", ".wav"], several, paths => …)
ui.saveFile("name.txt", path => …)
```

Except in `ask`, the function is not called when the dialog is dismissed. They pile up. In C++ the same names take
`std::function` (`Ui.h`), and `saveFile` takes the bytes and writes them. Files are asked for through
xdg-desktop-portal (`Portal.cpp`); without one, the dialog of Qt opens, which is too wide for a phone.

`JAMESDSP_OPEN=gallery` has a button for each kind, and `gallery:prompt` opens that one.
`JAMESDSP_OPEN=every-file` puts every QML file through the compiler and prints what this Qt refuses, also in the
files that only a dialog or a menu loads; `tests/ui_smoke.sh qt` runs it.

## Components

A row fills the width of its parent. `store` is `dsp` unless said.

| Component | Properties → signals |
|---|---|
| `Card` | `title`, `name` (icon), `key` (its switch; none: always open), one child, made when the card is on, usually `Rows` |
| `Rows` | a column for a card |
| `Section` | `title`, children: rows on a card, for settings |
| `ActionRow` | `title`, `subtitle`, `name`, `arrow`, `activatable`, `why` (shown when disabled), `start`, children at its end → `activated()` |
| `SwitchRow` | `store` (`prefs`), `key`, `title`, `off`, `on` (subtitles) |
| `SliderRow` | `store`, `key`, `title`, `from`, `to`, `unit`, `digits` (2), `step`, `textFor: v => text` |
| `ListRow` | `store`, `key`, `title`, `names` and `values` (0, 1, 2… if missing), or `options: [{value, text, detail}]` |
| `FileRow` | `key`, `folder`, `title`: a file of the library |
| `Knob` | as `SliderRow`, `digits` 1 |
| `AppSlider` | `from`, `to`, `value`, `stride`, `label` → `moved(value)`: on its own, without a setting |
| `Modes` | `store`, `key`, `modes: [{text, about}]` |
| `Chip` | `text`, `name`, `chosen` → `clicked()` |
| `TextButton` | `text`, `suggested`, `destructive` → `clicked()` |
| `IconButton` | `name`, `text` (for screen readers), `size` → `clicked()` |
| `Icon` | `name`, `size`, `color` (that of the text around it) |
| `Note` | `text`, `name`, `active` → `activated()` |
| `SectionTitle`, `EmptyLabel` | `text` |
| `HintField` | `hint`, `name` (icon): a field of one line, 44 px high, for searching |
| `Toggle` | `checked`: only the drawing of a switch |
| `LinkRow` | `title`, `subtitle`, `address`: opens it in the browser |
| `AppIcon` | `name`: the icon of another program, from the theme of the system |
| `EqualizerPreview` | `title`, `key`, `route`: the curve in a card, which opens its editor |
| `Curve` | `kind` (the key of an equalizer), `text` (what to draw instead of the setting), `knobs`, `bold`. Painted by `CurveView.cpp`, only while it can be seen |
| `ChipRow` | chips in a line that moves sideways |
| `NumberField` | `label`, `unit`, `from`, `to`, `digits`, `error`, `step`: function(v, ±1), `value`, `show(v)`, `check()` → `edited(value)`, only with good ones |
| `Bar` | the scroll bar: `ScrollBar.vertical: Bar {}` |

```qml
SliderRow { key: "tube_drive"; title: T.tube_drive; from: -3; to: 12; unit: "dB" }
ListRow { store: prefs; key: "latency"; title: T.x_buffer; names: [T.x_buffer_short, T.x_buffer_balanced, T.x_buffer_long] }
```

Icons are the ones of `data/icons` without `jd-` and `-symbolic`: `Icon { name: "power_settings" }`. Behind it is
`image://icon/NAME/RRGGBB`.

A control that is dragged inside a page that scrolls uses a `MouseArea` whose `preventStealing` turns on once the move is
clearly its own (see `AppSlider`); before that, the page may take the finger.

## The screens of each area

Each area has its own bridge, its own pages and its own `.qrc`.

| Area | Opened as | What |
|---|---|---|
| Settings (`settings.qrc`, `SettingsBridge`, `Apps`, `AppIcons`) | `settings` and `settings:audio`, `appearance`, `profiles`, `backup`, `misc`, `troubleshooting`, `about` | one `pages/Settings….qml` each, on the bridge `settings` |
| | `apps` | `pages/Apps.qml`, on the bridge `apps`. The search shows from eight applications on |
| | `profiles` | `pages/Profiles.qml`: copy, delete and the outputs with settings of their own. The device card and the settings ask the same in a dialog, `settings.profileMenu()` |
| Library and Liveprog (`library.qrc`, `Library`, `Liveprog`) | `library:FOLDER` (`Presets`, `DDC`, `Convolver`, `Liveprog`) with `{current, none, title}`; answers `"Folder/name"`, or `""` for none | `pages/Library.qml`. `library` asks and does: `rename`, `duplicate`, `remove`, `saveCopy`, `importFiles`, `newPreset`, `loadPreset`… The list is a `FileList` (`import JamesDSP.Library`) |
| | `params` | `pages/Params.qml`, over the model `ScriptParams` (`import JamesDSP.Liveprog`) |
| | `editor:FILE` | `pages/Editor.qml`, with `ScriptEditor` (file, colours, find, output) and `LineNumbers` |
| Equalizers and AutoEQ (`equalizers.qrc`, `Equalizers`, `CurveView`, `AutoEqBridge`, `Catalogue`, `ResponseView`, `Download`) | `bands:compander_response`, `bands:eq_bands` | `pages/BandEditor.qml`, a sheet: a knob in each band, the value typed or a step at a time, presets. `EqualizerPreview` opens it with `nav.sheet("band:editor", { key })`; `Bands.qml` is only the way in by name |
| | `parametric`, `graphic` | `CurveEditor.qml` with what each one has of its own. An item is written to the setting when it is finished, not while it is typed |
| | `autoeq` | `pages/Autoeq.qml`, on the bridge `autoeq`. The fit runs in a thread, one at a time |
| | `headphones` with `{graphic}` | the search in AutoEq, on the bridge `catalogue`. Answers the text of the graphic equalizer, or keeps the measurement |
