// A round button with an icon. `text` is its name for screen readers.
import QtQuick
import QtQuick.Controls.Material

AbstractButton {
    id: root

    property string name
    property int size: 24

    implicitWidth: 46
    implicitHeight: 46
    focusPolicy: Qt.TabFocus
    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: root.name
            size: root.size
            opacity: root.enabled ? 1 : 0.4
        }
    }
    background: Rectangle {
        radius: height / 2
        color: Qt.alpha(root.Material.foreground, root.down ? 0.14 : 0)
        border.width: root.visualFocus ? 2 : 0
        border.color: theme.primary
    }
}
