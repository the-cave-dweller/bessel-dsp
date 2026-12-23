// Settings of its own for each output.
import QtQuick
import ".."

AppPage {
    title: T.profiles_section_header

    Note { text: T.x_profiles_text }
    Section {
        SwitchRow { key: "profiles"; title: T.profiles_enable; off: T.profiles_enable_summary_off; on: T.profiles_enable_summary_on }
        ActionRow {
            title: T.x_profiles_manage
            subtitle: T.x_profiles_manage_text
            arrow: true
            enabled: prefs.profiles
            onActivated: settings.profileMenu()
        }
    }
    Loader {
        width: parent.width
        active: prefs.profiles
        visible: active
        sourceComponent: ProfileList {}
    }
}
