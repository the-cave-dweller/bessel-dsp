// The icon of another program, or one of ours when the system has none.
import QtQuick
import QtQuick.Controls.Material

Item {
    id: root

    property string name
    readonly property string found: apps.iconFor(name)

    implicitWidth: 32
    implicitHeight: 32
    Image {
        anchors.fill: parent
        visible: root.found
        source: root.found ? "image://application/" + encodeURIComponent(root.found) : ""
        sourceSize: Qt.size(32, 32)
        fillMode: Image.PreserveAspectFit
        Accessible.ignored: true
    }
    Icon {
        anchors.centerIn: parent
        visible: !root.found
        name: root.found ? "" : "waveform"
    }
}
