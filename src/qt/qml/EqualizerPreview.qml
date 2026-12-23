// The curve of an equalizer in its card: a touch opens its editor.
import QtQuick
import QtQuick.Controls.Material

AbstractButton {
    id: root

    property string title
    property string key             // the setting that holds the curve
    property string route           // the screen that edits it

    width: parent ? parent.width : implicitWidth
    implicitWidth: 320
    implicitHeight: (key === "peq_bands" || key === "geq_nodes" ? 200 : 220) + 16
    text: title
    focusPolicy: Qt.TabFocus
    // The bands are edited in a sheet, over the card.
    onClicked: route.startsWith("bands:") ? nav.sheet("band:editor", { key: key }) : nav.open(route)

    contentItem: Item {
        Curve {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            anchors.topMargin: 2
            anchors.bottomMargin: 14
            kind: root.key
            bold: true
        }
    }
    background: Rectangle {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        anchors.bottomMargin: 8
        radius: 14
        color: Qt.alpha(theme.onSurface, root.down ? 0.1 : 0)
        border.width: root.visualFocus ? 2 : 0
        border.color: theme.primary
    }
}
