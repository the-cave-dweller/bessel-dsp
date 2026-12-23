// A paragraph on a coloured background, with an icon. With `active` it can
// be touched and says activated().
import QtQuick
import QtQuick.Controls.Material

AbstractButton {
    id: root

    property string name: "info"
    property bool active: false
    signal activated()

    width: parent ? parent.width : implicitWidth
    implicitWidth: 320
    implicitHeight: Math.max(44, label.implicitHeight + 28)
    focusPolicy: active ? Qt.TabFocus : Qt.NoFocus
    Accessible.role: active ? Accessible.Button : Accessible.StaticText
    onClicked: if (active) activated()
    contentItem: Item {
        Icon {
            id: icon
            anchors.left: parent.left
            anchors.leftMargin: 16
            y: 14
            name: root.name
            color: theme.onSecondaryContainer
        }
        Label {
            id: label
            anchors.left: icon.right
            anchors.leftMargin: 14
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            color: theme.onSecondaryContainer
            font.pixelSize: 14
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.Wrap
        }
    }
    background: Rectangle {
        radius: 16
        color: theme.secondaryContainer
        border.width: root.visualFocus ? 2 : 0
        border.color: theme.primary
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: theme.onSecondaryContainer
            opacity: root.active && root.down ? 0.12 : 0
        }
    }
}
