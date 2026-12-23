// A row: icon, title, a second line, and what goes at its end (its children,
// a chevron). It says activated() when it is touched, unless `activatable`
// is false.
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material

AbstractButton {
    id: root

    property string title
    property string subtitle
    property string name            // of its icon
    property bool activatable: true
    property bool arrow: false
    property string why             // said in place of the subtitle while it is disabled
    default property alias end: end.data
    property alias start: start.data
    signal activated()

    width: parent ? parent.width : implicitWidth
    implicitWidth: 320
    implicitHeight: Math.max(48, layout.implicitHeight)
    text: title
    focusPolicy: activatable ? Qt.TabFocus : Qt.NoFocus
    Accessible.role: activatable ? Accessible.Button : Accessible.StaticText
    Accessible.description: second.text
    onClicked: if (activatable) activated()

    contentItem: RowLayout {
        id: layout
        spacing: 14
        opacity: root.enabled ? 1 : 0.45
        Row {
            id: start
            visible: children.length > 0
            Layout.leftMargin: 18
        }
        Icon {
            visible: root.name
            name: root.name
            Layout.leftMargin: start.visible ? 0 : 18
        }
        ColumnLayout {
            spacing: 1
            Layout.fillWidth: true
            Layout.leftMargin: start.visible || root.name ? 0 : 18
            Layout.topMargin: 8
            Layout.bottomMargin: 8
            Label {
                Layout.fillWidth: true
                text: root.title
                color: root.Material.foreground
                horizontalAlignment: Text.AlignLeft
                font.pixelSize: 15
                wrapMode: Text.Wrap
            }
            Label {
                id: second
                Layout.fillWidth: true
                visible: text
                text: !root.enabled && root.why ? root.why : root.subtitle
                color: root.Material.foreground
                opacity: 0.7
                horizontalAlignment: Text.AlignLeft
                font.pixelSize: 13
                wrapMode: Text.Wrap
            }
        }
        Row {
            id: end
            spacing: 4
            visible: children.length > 0
            Layout.rightMargin: root.arrow ? 0 : 14
        }
        Icon {
            visible: root.arrow
            name: "chevron_right"
            size: 20
            mirror: app.rtl
            opacity: 0.8
            Layout.rightMargin: 14
        }
        Item {
            visible: !end.visible && !root.arrow
            implicitWidth: 4
        }
    }
    background: Rectangle {
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        radius: 12
        color: Qt.alpha(root.Material.foreground, root.activatable && root.down ? 0.1 : 0)
        border.width: root.visualFocus ? 2 : 0
        border.color: theme.primary
    }
}
