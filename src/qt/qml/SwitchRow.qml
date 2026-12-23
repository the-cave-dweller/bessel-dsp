// A setting that is on or off. The second line may differ in each state.
import QtQuick
import QtQuick.Controls.Material

ActionRow {
    id: root

    property var store: prefs
    property string key
    property string off
    property string on
    readonly property bool set: store[key] // `checked` is final in newer versions of Qt

    subtitle: set && on ? on : off
    Accessible.role: Accessible.CheckBox
    Accessible.checked: set
    onActivated: store[key] = !store[key]
    Toggle {
        checked: root.set
        enabled: root.enabled
    }
}
