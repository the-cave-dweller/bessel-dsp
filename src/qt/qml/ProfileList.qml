// The outputs that have settings of their own, with the one in use marked.
import QtQuick

Column {
    id: root

    readonly property var profiles: settings.profiles

    width: parent ? parent.width : implicitWidth
    Section {
        visible: root.profiles.length > 0
        title: T.profiles_section_header
        Repeater {
            model: root.profiles
            ActionRow {
                required property var modelData
                title: modelData.name
                subtitle: modelData.active ? T.x_profile_active : ""
                name: modelData.active ? "check" : ""
                activatable: false
            }
        }
    }
    EmptyLabel {
        visible: root.profiles.length === 0
        text: T.x_no_profiles
    }
}
