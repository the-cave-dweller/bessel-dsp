// The bar at the bottom of the main screen: settings, the power button,
// presets, the applications and the rest in a menu.
import QtQuick
import QtQuick.Controls.Material

Rectangle {
    id: root

    implicitHeight: 72
    height: implicitHeight
    color: theme.background

    Rectangle {
        width: parent.width
        height: 1
        color: Qt.alpha(theme.outline, 0.25)
    }
    IconButton {
        anchors.left: parent.left
        anchors.leftMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        name: "settings"
        text: T.action_settings
        onClicked: nav.open("settings")
    }
    AbstractButton {
        id: power
        anchors.centerIn: parent
        width: 58
        height: 58
        text: T.power_button_alt
        focusPolicy: Qt.TabFocus
        Accessible.role: Accessible.CheckBox
        Accessible.checked: dsp.powered_on
        onClicked: dsp.powered_on = !dsp.powered_on
        contentItem: Item {
            Icon {
                anchors.centerIn: parent
                name: "power_settings"
                size: 28
                color: dsp.powered_on ? theme.onFab : theme.onSurfaceVariant
            }
        }
        background: Rectangle {
            radius: 18
            color: dsp.powered_on ? theme.fab : theme.surfaceVariant
            border.width: power.visualFocus ? 2 : 0
            border.color: theme.onBackground
            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                color: dsp.powered_on ? theme.onFab : theme.onSurfaceVariant
                opacity: power.down ? 0.18 : 0
            }
        }
    }
    Row {
        anchors.right: parent.right
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        IconButton {
            name: "folder_special"
            text: T.action_presets
            onClicked: nav.open("library:Presets")
        }
        IconButton {
            name: "app_blocking"
            text: T.action_blocked_apps
            onClicked: nav.open("apps")
        }
        IconButton {
            id: more
            name: "more_vert"
            text: T.x_more
            onClicked: ui.menu(more, [
                { text: T.action_revert, icon: "history",
                  run: () => ui.confirm(T.revert_confirmation_title, T.revert_confirmation, () => app.revert()) },
                { text: T.profiles_section_header, icon: "headphones", run: () => nav.open("settings:profiles") },
                { text: T.x_quit, icon: "power_settings", run: () => app.quit() }
            ])
        }
    }
}
