// A dialog in the middle of the window: title, content that scrolls when it
// is long, and its buttons, which go one under another when they do not fit.
import QtQuick
import QtQuick.Controls.Material

Popup {
    id: root

    property string title
    property string text
    default property alias content: column.data
    property var buttons: []        // [{id, label, suggested, destructive}]
    property bool ready: true       // if the suggested button can be used
    signal chosen(string id)

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width - 32 : 360, 420)
    padding: 0
    margins: 12
    modal: true
    // The style dims with a light veil in dark mode, which glares on a black page.
    Overlay.modal: Rectangle { color: "#73000000" }
    focus: true
    Material.foreground: theme.onSurface

    function accept() {
        const button = buttons.find(b => b.suggested);
        if (button && ready)
            chosen(button.id);
    }

    background: Rectangle {
        radius: 26
        color: theme.raised
    }
    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 130 }
        NumberAnimation { property: "scale"; from: 0.94; to: 1; duration: 130; easing.type: Easing.OutQuad }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: 100 } }

    contentItem: FocusScope {
        focus: true                 // or the keys below never arrive
        implicitHeight: heading.height + scroll.height + answers.height + 44
        LayoutMirroring.enabled: app.rtl
        LayoutMirroring.childrenInherit: true
        Accessible.role: Accessible.Dialog
        Accessible.name: root.title
        Keys.onReturnPressed: root.accept()
        Keys.onEnterPressed: root.accept()

        Label {
            id: heading
            x: 24
            y: 22
            width: parent.width - 48
            height: text ? implicitHeight : 0
            text: root.title
            font.pixelSize: 19
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.Wrap
        }
        Flickable {
            id: scroll
            anchors.top: heading.bottom
            anchors.topMargin: 6
            width: parent.width
            height: Math.min(contentHeight, (root.parent ? root.parent.height : 600) - heading.height - answers.height - 90)
            contentHeight: column.height + 14
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: Bar {}
            Column {
                id: column
                x: 24
                y: 6
                width: scroll.width - 48
                spacing: 8
                Label {
                    width: parent.width
                    visible: text
                    text: root.text
                    font.pixelSize: 15
                    opacity: 0.85
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                }
            }
        }
        Grid {
            id: answers

            readonly property real room: root.width - 40
            readonly property real wanted: {
                let sum = 0;
                for (let i = 0; i < children.length; i++)
                    sum += children[i].natural ? children[i].natural + 8 : 0;
                return sum;
            }
            readonly property bool stacked: wanted > room + 8

            anchors.top: scroll.bottom
            anchors.topMargin: 4
            anchors.right: parent.right
            anchors.rightMargin: 20
            columns: stacked ? 1 : 10
            spacing: 8
            Repeater {
                model: root.buttons
                TextButton {
                    required property var modelData
                    readonly property real natural: implicitWidth
                    width: answers.stacked ? answers.room : implicitWidth
                    text: modelData.label
                    suggested: !!modelData.suggested
                    destructive: !!modelData.destructive
                    enabled: !suggested || root.ready
                    onClicked: root.chosen(modelData.id)
                }
            }
        }
    }
}
