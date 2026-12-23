// A setting that is on or off. The second line may differ in each state.
import QtQuick
import QtQuick.Controls.Material

ActionRow {
    id: root

    property var store: prefs
    property string key
    property string off
    property string on
    readonly property bool checked: store[key]

    subtitle: checked && on ? on : off
    Accessible.role: Accessible.CheckBox
    Accessible.checked: checked
    onActivated: store[key] = !store[key]
    Toggle {
        checked: root.checked
        enabled: root.enabled
    }
}
