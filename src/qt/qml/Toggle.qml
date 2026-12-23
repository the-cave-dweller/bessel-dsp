// How a switch looks. It takes no touches: the row or the header it sits in
// is the control.
import QtQuick
import QtQuick.Controls.Material

Rectangle {
    id: root

    property bool checked: false

    implicitWidth: 48
    implicitHeight: 28
    radius: height / 2
    color: checked ? theme.primary : theme.surfaceVariant
    border.width: checked ? 0 : 2
    border.color: theme.outline
    opacity: enabled ? 1 : 0.4
    Accessible.ignored: true

    Rectangle {
        readonly property real at: root.mirrored !== root.checked ? root.width - width - (root.height - height) / 2 : (root.height - height) / 2

        x: at
        anchors.verticalCenter: parent.verticalCenter
        width: root.checked ? 20 : 14
        height: width
        radius: width / 2
        color: root.checked ? theme.onPrimary : theme.outline
        Behavior on x { NumberAnimation { duration: 120 } }
        Behavior on width { NumberAnimation { duration: 120 } }
    }

    readonly property bool mirrored: app.rtl
}
