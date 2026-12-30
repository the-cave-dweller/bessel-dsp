// The card of an effect: a header that is its switch, and the rows it has
// when it is on. Without `key` it is always open.
//
// The rows are not made until the effect is turned on, so the main screen
// opens at once: `body` is one object, usually a Rows.
import QtQuick
import QtQuick.Controls.Material

Rectangle {
    id: root

    property string title
    property string name            // of its icon
    property string key             // of its switch, in dsp
    default property Component body
    readonly property bool on: key === "" || dsp[key]

    // 0 closed, 1 open. Only a touch moves it: a page that opens is still.
    property string query: parent && parent.effectSearch !== undefined ? parent.effectSearch : ""
    visible: !query || title.toLocaleLowerCase().includes(query)
    property real opened: on && !prefs.studio_compact ? 1 : 0
    property bool animated: false
    Behavior on opened {
        enabled: root.animated
        NumberAnimation { duration: 180; easing.type: Easing.InOutQuad }
    }
    Component.onCompleted: animated = true

    width: parent ? parent.width : implicitWidth
    implicitWidth: 320
    height: head.height + holder.height
    radius: 18
    color: theme.card
    Material.foreground: theme.onSurface

    AbstractButton {
        id: head
        width: root.width
        height: Math.max(root.key ? 56 : 44, label.implicitHeight + 20)
        enabled: root.key !== ""
        focusPolicy: Qt.TabFocus
        text: root.title
        Accessible.role: root.key ? Accessible.CheckBox : Accessible.Heading
        Accessible.checked: root.on
        Material.foreground: root.key && root.on ? theme.onSecondaryContainer : theme.onSurface
        onClicked: dsp[root.key] = !dsp[root.key]
        background: Rectangle {
            radius: 18
            color: root.key && root.on ? theme.secondaryContainer : Qt.alpha(theme.onSurface, head.down ? 0.08 : 0)
            border.width: head.visualFocus ? 2 : 0
            border.color: theme.primary
            Behavior on color { enabled: root.animated; ColorAnimation { duration: 180 } }
        }
        contentItem: Item {
            Icon {
                id: icon
                visible: prefs.show_icons && root.name
                anchors.left: parent.left
                anchors.leftMargin: 18
                anchors.verticalCenter: parent.verticalCenter
                name: root.name
                opacity: root.key ? 0.85 : 0.6
            }
            Label {
                id: label
                anchors.left: icon.visible ? icon.right : parent.left
                anchors.leftMargin: icon.visible ? 14 : 18
                anchors.right: summary.visible ? summary.left : toggle.visible ? toggle.left : parent.right
                anchors.rightMargin: 14
                anchors.verticalCenter: parent.verticalCenter
                text: root.title
                // Not dimmed as a disabled one when there is no switch.
                color: head.Material.foreground
                opacity: root.key ? 1 : 0.6
                font.pixelSize: 15
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignLeft
                wrapMode: Text.Wrap
            }
            Label {
                id: summary
                visible: prefs.studio_compact && root.on
                anchors.right: toggle.visible ? toggle.left : parent.right
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth,root.width*0.29)
                elide: Text.ElideMiddle
                color: head.Material.foreground
                font.pixelSize: 12
                function update() { text = visible ? app.studioSummary(root.title===T.x_studio_speaker?"layout":root.key) : "" }
                onVisibleChanged: update()
                Component.onCompleted: update()
                Connections { target: app; function onStudioChanged() { if (summary.visible) summary.update() } }
            }
            Toggle {
                id: toggle
                visible: root.key
                anchors.right: parent.right
                anchors.rightMargin: 14
                anchors.verticalCenter: parent.verticalCenter
                checked: root.on
            }
        }
    }
    Item {
        id: holder
        anchors.top: head.bottom
        width: root.width
        height: loader.height * root.opened
        clip: root.opened < 1
        Loader {
            id: loader
            width: parent.width
            active: root.opened > 0
            sourceComponent: root.body
        }
    }
}
