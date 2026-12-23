// One of a list, with the current one marked.
import QtQuick
import QtQuick.Controls.Material

Sheet {
    id: root

    property var options: []        // [{value, text, detail}]
    property string current
    signal picked(string value)

    onAboutToShow: {
        const at = options.findIndex(o => String(o.value) === current);
        const item = at >= 0 ? list.itemAt(at) : null;
        if (item)
            flickable.contentY = Math.max(0, Math.min(flickable.contentHeight - flickable.height, item.y - flickable.height / 2 + item.height / 2));
    }

    Repeater {
        id: list
        model: root.options
        ActionRow {
            id: row
            required property var modelData
            readonly property bool chosen: String(modelData.value) === root.current
            title: modelData.text
            subtitle: modelData.detail ?? ""
            Accessible.role: Accessible.RadioButton
            Accessible.checked: chosen
            onActivated: {
                const value = String(modelData.value);
                root.close();
                root.picked(value);
            }
            start: Rectangle {
                width: 22
                height: 22
                radius: 11
                color: "transparent"
                border.width: 2
                border.color: row.chosen ? theme.primary : theme.outline
                Rectangle {
                    anchors.centerIn: parent
                    visible: row.chosen
                    width: 12
                    height: 12
                    radius: 6
                    color: theme.primary
                }
            }
        }
    }
}
