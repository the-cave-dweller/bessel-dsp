// A sheet: from the bottom of a phone, in the middle of a wide window. Its
// children go one under another and scroll when they are long; `buttons` are
// the ones of its foot. Opened with nav.sheet(name, params, done), it answers
// with finish(result).
import QtQuick
import QtQuick.Controls.Material

Popup {
    id: root

    property string title
    property string argument
    property int navId: 0           // set by nav
    default property alias content: column.data
    property alias buttons: foot.data
    property alias gap: column.spacing
    readonly property alias flickable: scroll
    readonly property bool low: parent ? parent.width < 600 : true
    property real shown: 0          // 0 under the window, 1 in place

    function finish(result) {
        const id = navId;
        close();
        nav.answer(id, result);
    }

    parent: Overlay.overlay
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? (low ? parent.height - height * shown : Math.round((parent.height - height) / 2) + 40 * (1 - shown)) : 0
    width: low ? (parent ? parent.width : 360) : 480
    padding: 0
    margins: -1
    modal: true
    // The style dims with a light veil in dark mode, which glares on a black page.
    Overlay.modal: Rectangle { color: "#73000000" }
    focus: true
    Material.foreground: theme.onSurface

    background: Rectangle {
        color: theme.raised
        topLeftRadius: 26
        topRightRadius: 26
        bottomLeftRadius: root.low ? 0 : 26
        bottomRightRadius: root.low ? 0 : 26
    }
    enter: Transition {
        NumberAnimation { property: "shown"; from: 0; to: 1; duration: 200; easing.type: Easing.OutCubic }
        NumberAnimation { property: "opacity"; from: root.low ? 1 : 0; to: 1; duration: 150 }
    }
    exit: Transition {
        NumberAnimation { property: "shown"; to: 0; duration: 150; easing.type: Easing.InCubic }
        NumberAnimation { property: "opacity"; to: root.low ? 1 : 0; duration: 150 }
    }

    contentItem: FocusScope {
        implicitHeight: heading.height + scroll.height + foot.height + (foot.height > 0 ? 24 : 8)
        LayoutMirroring.enabled: app.rtl
        LayoutMirroring.childrenInherit: true
        Accessible.role: Accessible.Dialog
        Accessible.name: root.title

        Item {
            id: heading
            width: parent.width
            height: Math.max(58, label.implicitHeight + 20)
            Label {
                id: label
                anchors.left: parent.left
                anchors.leftMargin: 22
                anchors.right: cross.left
                anchors.verticalCenter: parent.verticalCenter
                text: root.title
                font.pixelSize: 17
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignLeft
                wrapMode: Text.Wrap
            }
            IconButton {
                id: cross
                anchors.right: parent.right
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                name: "close"
                text: T.x_cancel
                onClicked: root.close()
            }
        }
        Flickable {
            id: scroll
            anchors.top: heading.bottom
            width: parent.width
            height: Math.min(contentHeight, (root.parent ? root.parent.height : 700) * 0.86 - heading.height - foot.height - 24)
            contentHeight: column.height
            interactive: contentHeight > height
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: Bar {}
            Column {
                id: column
                width: scroll.width
            }
        }
        Row {
            id: foot
            anchors.top: scroll.bottom
            anchors.topMargin: 10
            anchors.right: parent.right
            anchors.rightMargin: 16
            spacing: 8
        }
    }
}
