// A chip: one of several choices, or an action when `chosen` is not used.
import QtQuick
import QtQuick.Controls.Material

AbstractButton {
    id: root

    property bool chosen: false
    property string name            // of its icon; empty: none
    readonly property color ink: chosen ? theme.onSecondaryContainer : theme.onSurface

    implicitWidth: row.implicitWidth + 28
    implicitHeight: 44
    focusPolicy: Qt.TabFocus
    Accessible.role: Accessible.RadioButton
    Accessible.checked: chosen
    contentItem: Item {
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 8
            Icon {
                visible: root.name
                anchors.verticalCenter: parent.verticalCenter
                name: root.name
                size: 18
                color: root.ink
            }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, root.width - 12 - (root.name ? 26 : 0))
                text: root.text
                color: root.ink
                font.pixelSize: 14
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 11
                elide: Text.ElideRight
            }
        }
    }
    background: Item {
        Rectangle {
            anchors.fill: parent
            anchors.topMargin: 3
            anchors.bottomMargin: 3
            radius: height / 2
            color: root.chosen ? theme.secondaryContainer : Qt.alpha(theme.onSurface, root.down ? 0.16 : 0.08)
            border.width: root.visualFocus ? 2 : 0
            border.color: theme.primary
        }
    }
}
