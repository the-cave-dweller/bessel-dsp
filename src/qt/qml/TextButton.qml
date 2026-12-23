// A button with a label: plain, `suggested` (filled) or `destructive`.
import QtQuick
import QtQuick.Controls.Material

AbstractButton {
    id: root

    property bool suggested: false
    property bool destructive: false
    readonly property color ink: destructive ? theme.error : suggested ? theme.onPrimary : theme.primary

    implicitWidth: Math.max(64, label.implicitWidth + 32)
    implicitHeight: Math.max(44, label.implicitHeight + 16)
    focusPolicy: Qt.TabFocus
    opacity: enabled ? 1 : 0.4
    contentItem: Item {
        Label {
            id: label
            anchors.centerIn: parent
            width: Math.min(implicitWidth, root.width - 24)
            text: root.text
            color: root.ink
            font.pixelSize: 14
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
        }
    }
    background: Rectangle {
        radius: Math.min(22, height / 2)
        color: root.suggested && !root.destructive ? theme.primary : Qt.alpha(root.ink, root.down ? 0.16 : 0.08)
        border.width: root.visualFocus ? 2 : 0
        border.color: root.suggested ? theme.onBackground : root.ink

        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: root.ink
            opacity: root.down ? 0.16 : 0
        }
    }
}
