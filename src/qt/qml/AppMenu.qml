// A menu next to the button that opened it, above it when it is low.
import QtQuick
import QtQuick.Controls.Material

Popup {
    id: root

    property var items: []          // [{text, icon}]
    property bool above: false
    readonly property real widest: {
        let most = 160;
        for (let i = 0; i < column.children.length; i++)
            most = Math.max(most, column.children[i].implicitWidth);
        return most;
    }
    signal picked(int index)

    onAboutToShow: above = parent.mapToItem(null, 0, 0).y > parent.Window.height / 2

    x: app.rtl ? 0 : (parent ? parent.width - width : 0)
    y: above ? -height - 4 : (parent ? parent.height + 4 : 0)
    width: Math.min(widest, parent ? parent.Window.width - 16 : 300)
    padding: 0
    topPadding: 6
    bottomPadding: 6
    margins: 8
    modal: true
    dim: false
    focus: true
    Material.foreground: theme.onSurface
    background: Rectangle {
        radius: 16
        color: theme.raised
        border.width: 1
        border.color: Qt.alpha(theme.outline, 0.35)
    }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 100 } }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: 80 } }

    contentItem: Column {
        id: column
        LayoutMirroring.enabled: app.rtl
        LayoutMirroring.childrenInherit: true
        Repeater {
            model: root.items
            AbstractButton {
                id: item
                required property var modelData
                required property int index
                width: root.width
                implicitWidth: row.implicitWidth + 40
                implicitHeight: 48
                text: modelData.text
                focusPolicy: Qt.TabFocus
                Accessible.role: Accessible.MenuItem
                onClicked: {
                    root.close();
                    root.picked(index);
                }
                contentItem: Item {
                    Row {
                        id: row
                        anchors.left: parent.left
                        anchors.leftMargin: 18
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 14
                        Icon {
                            visible: name
                            anchors.verticalCenter: parent.verticalCenter
                            name: item.modelData.icon
                            size: 20
                        }
                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            text: item.text
                            font.pixelSize: 15
                        }
                    }
                }
                background: Rectangle {
                    color: Qt.alpha(theme.onSurface, item.down || item.visualFocus ? 0.1 : 0)
                }
            }
        }
    }
}
