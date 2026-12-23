// Theme, dark mode, icons and language. Everything applies at once.
import QtQuick
import ".."

AppPage {
    title: T.appearance_section_header

    Section {
        title: T.appearance_title
        ListRow {
            store: prefs
            key: "theme_mode"
            title: T.appearance_theme_mode
            values: ["system", "light", "dark"]
            names: [T.appearance_theme_mode_default, T.appearance_theme_mode_light, T.appearance_theme_mode_dark]
        }
        SwitchRow { key: "pure_black"; title: T.appearance_pure_black_mode }
    }
    Column {
        width: parent.width
        spacing: 6
        SectionTitle { text: T.appearance_app_theme }
        ThemePicker {}
    }
    Section {
        SwitchRow { key: "show_icons"; title: T.appearance_show_icons }
        ListRow {
            store: prefs
            key: "language"
            title: T.x_language
            name: "translate"
            arrow: true
            options: [{ value: "system", text: T.x_language_system }].concat(settings.languages)
        }
    }
}
