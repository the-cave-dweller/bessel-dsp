// Short messages at the bottom, one after another. A touch dismisses them.
import QtQuick
import QtQuick.Controls.Material

Popup {
    id: root

    property var waiting: []
    property string message

    function add(text) {
        if (visible && text === message)
            return;
        waiting.push(text);
        if (!visible)
            next();
    }
    function next() {
        if (waiting.length === 0)
            return;
        message = waiting.shift();
        open();
        timer.restart();
    }
    onClosed: next()

    parent: Overlay.overlay
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? parent.height - height - 92 : 0
    z: 1000 // over the dialogs too
    width: Math.min(label.implicitWidth + 40, parent ? parent.width - 32 : 360, 480)
    padding: 0
    margins: 8
    closePolicy: Popup.NoAutoClose
    background: Rectangle {
        radius: Math.min(22, height / 2)
        color: theme.onBackground
    }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 150 } }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: 150 } }

    contentItem: Item {
        implicitHeight: label.implicitHeight + 24
        Label {
            id: label
            anchors.centerIn: parent
            width: root.width - 40
            text: root.message
            color: theme.background
            font.pixelSize: 14
            wrapMode: Text.Wrap
            maximumLineCount: 8
            elide: Text.ElideRight
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        TapHandler { onTapped: root.close() }
    }
    Timer {
        id: timer
        // Long ones take longer to read.
        interval: 3000 + Math.min(4000, root.message.length * 20)
        onTriggered: root.close()
    }
}
