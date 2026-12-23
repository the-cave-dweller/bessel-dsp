// The modes of an effect as a row of chips, and a line that says what the
// chosen one does. The setting holds the index.
import QtQuick
import QtQuick.Controls.Material

Item {
    id: root

    property var store: dsp
    property string key
    property var modes: []          // [{text, about}]
    readonly property int chosen: Math.max(0, Math.min(modes.length - 1, store[key]))

    width: parent ? parent.width : implicitWidth
    implicitWidth: 320
    implicitHeight: line.height + about.height + 18

    Row {
        id: line
        x: 14
        y: 8
        width: root.width - 28
        spacing: 6
        Repeater {
            model: root.modes
            Chip {
                required property var modelData
                required property int index
                width: (line.width - line.spacing * (root.modes.length - 1)) / root.modes.length
                text: modelData.text
                chosen: index === root.chosen
                onClicked: root.store[root.key] = index
            }
        }
    }
    Label {
        id: about
        anchors.top: line.bottom
        anchors.topMargin: 5
        x: 16
        width: root.width - 32
        text: root.modes.length ? root.modes[root.chosen].about : ""
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap
        font.pixelSize: 13
        opacity: 0.7
    }
}
