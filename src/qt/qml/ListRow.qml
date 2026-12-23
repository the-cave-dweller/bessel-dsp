// A setting that is one of several values, chosen in a sheet.
import QtQuick
import QtQuick.Controls.Material

ActionRow {
    id: root

    property var store: dsp
    property string key
    // The texts of the values. Without `values` they are 0, 1, 2…
    property var names: []
    property var values: []
    // Or both at once, with a second line if wanted: [{value, text, detail}]
    property var options: names.map((text, i) => ({ value: String(values.length ? values[i] : i), text: text }))

    subtitle: {
        const now = String(store[key]);
        const found = options.find(o => String(o.value) === now);
        return found ? found.text : now;
    }
    onActivated: ui.choose(title, options, String(store[key]), value => store[key] = value)
}
