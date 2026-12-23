// Several of a list, each with its switch.
import QtQuick
import QtQuick.Controls.Material

DialogBox {
    id: root

    property var options: []        // [{value, text, detail}]
    property string action
    property var values: []         // the ones turned on
    signal accepted(var values)

    buttons: [{ id: "cancel", label: T.x_cancel }, { id: "ok", label: action || T.x_ok, suggested: true }]
    onChosen: id => {
        const picked = values;
        close();
        if (id === "ok")
            accepted(picked);
    }

    Column {
        // The rows bring their own margins.
        x: -18
        width: parent.width + 36
        Repeater {
            model: root.options
            ActionRow {
                id: row
                required property var modelData
                readonly property string value: String(modelData.value)
                readonly property bool on: root.values.includes(value)
                title: modelData.text
                subtitle: modelData.detail ?? ""
                Accessible.role: Accessible.CheckBox
                Accessible.checked: on
                onActivated: root.values = on ? root.values.filter(v => v !== value) : root.values.concat([value])
                Toggle { checked: row.on }
            }
        }
    }
}
