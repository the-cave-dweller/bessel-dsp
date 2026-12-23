// The scroll bar of everything that scrolls: thin, and only there when there
// is somewhere to go. A mouse can drag it.
import QtQuick
import QtQuick.Controls.Material

ScrollBar {
    id: root

    width: 8
    padding: 2
    minimumSize: 0.08
    background: Item {}
    contentItem: Rectangle {
        implicitWidth: 4
        radius: 2
        color: Qt.alpha(theme.onBackground, root.pressed ? 0.6 : 0.3)
        visible: root.size < 1
    }
}
