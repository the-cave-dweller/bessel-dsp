// The graphic equalizer: any number of points and the lines between them.
import QtQuick
import QtQuick.Controls.Material
import ".."

CurveEditor {
    id: root

    title: T.title_activity_geq
    key: "geq_nodes"
    parse: text => equalizers.parseGraphic(text)
    format: nodes => equalizers.formatGraphic(nodes)
    columns: node => [app.number(node.freq, 2) + "Hz", app.fixed(node.gain, 2) + "dB"]
    previewTitle: T.geq_preview
    listTitle: T.geq_node_list
    editorTitle: T.geq_node_editor
    emptyText: T.geq_no_nodes_defined
    removeText: T.geq_delete_node
    cancelText: T.geq_cancel
    doneText: T.geq_done
    leaveTitle: T.geq_discard_changes_title
    leaveText: T.geq_discard_changes

    chips: [
        Chip { name: "add"; text: T.gep_add_node; onClicked: root.add({ freq: 1000, gain: 0 }) },
        Chip {
            name: "history"
            text: T.geq_reset
            onClicked: ui.confirm(T.geq_reset_confirm_title, T.geq_reset_confirm, () => root.replace([]), { action: T.geq_reset, destructive: true })
        },
        Chip {
            name: "search"
            text: T.geq_autoeq
            onClicked: nav.open("headphones", { graphic: true }, text => root.replace(root.parse(text)))
        },
        Chip {
            name: "edit"
            text: T.geq_edit_as_string
            onClicked: ui.prompt(T.geq_edit_as_string, root.format(root.items), typed => root.replace(root.parse(typed)),
                                 { hint: T.geq_edit_hint, multiline: true })
        }
    ]
    fields: Column {
        NumberField {
            label: T.geq_frequency
            unit: "Hz"
            from: 1
            to: 24000
            error: T.geq_frequeny_range
            step: (v, d) => Math.round(v * (d > 0 ? 1.03 : 1 / 1.03) + (v < 40 ? d : 0))
            Component.onCompleted: show(root.now().freq)
            onEdited: v => root.change("freq", v)
        }
        NumberField {
            label: T.geq_gain
            unit: "dB"
            from: -32
            to: 32
            digits: 3
            error: T.geq_gain_range
            step: (v, d) => v + d * 0.5
            Component.onCompleted: show(root.now().gain)
            onEdited: v => root.change("gain", v)
        }
    }
}
