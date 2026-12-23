// The parametric equalizer: a list of filters and the gain before them.
import QtQuick
import QtQuick.Controls.Material
import ".."

CurveEditor {
    id: root

    readonly property var kinds: [T.peq_filter_type_peaking, T.peq_filter_type_low_shelf, T.peq_filter_type_high_shelf]

    title: T.title_activity_peq
    key: "peq_bands"
    parse: text => equalizers.parseParametric(text)
    format: bands => equalizers.formatParametric(bands)
    // Three numbers fill a phone from side to side: the type goes under them.
    columns: band => [app.number(band.freq, 2) + "Hz", app.fixed(band.gain, 2) + "dB", "Q " + app.number(band.q, 3)]
    detail: band => kinds[band.type]
    previewTitle: T.peq_preview
    listTitle: T.peq_band_list
    editorTitle: T.peq_band_editor
    emptyText: T.peq_no_bands_defined
    removeText: T.peq_delete_band
    cancelText: T.peq_cancel
    doneText: T.peq_done
    leaveTitle: T.peq_discard_changes_title
    leaveText: T.peq_discard_changes

    function take(read) {
        replace(read.bands);
        dsp.peq_preamp = read.preamp;
        preamp.show(read.preamp); // also when only what was typed was wrong
    }
    function readFrom(path) {
        const read = equalizers.readApo(path);
        if (read.error) {
            ui.inform(T.peq_import, read.error);
            return;
        }
        take(read);
        const message = app.tf(T.peq_import_success, [read.bands.length]);
        if (read.skipped)
            ui.inform(message, app.tf(T.x_filters_skipped, [read.skipped]));
        else
            ui.toast(message);
    }

    chips: [
        Chip { name: "add"; text: T.peq_add_band; onClicked: root.add({ freq: 1000, gain: 0, q: 1.41, type: 0 }) },
        Chip { name: "download"; text: T.peq_import; onClicked: ui.openFiles(T.peq_import, [".txt"], false, paths => root.readFrom(paths[0])) },
        Chip { name: "launch"; text: T.peq_export; onClicked: equalizers.exportApo(root.items, dsp.peq_preamp) },
        Chip {
            name: "edit"
            text: T.peq_edit_as_string
            onClicked: ui.prompt(T.peq_edit_as_string, equalizers.toApo(root.items, dsp.peq_preamp), typed => root.take(equalizers.fromApo(typed)),
                                 { hint: T.peq_edit_hint, multiline: true,
                                   check: typed => equalizers.fromApo(typed).good ? "" : T.peq_import_error })
        },
        Chip {
            name: "history"
            text: T.peq_reset
            onClicked: ui.confirm(T.peq_reset_confirm_title, T.peq_reset_confirm, () => root.take({ bands: [], preamp: 0 }),
                                  { action: T.peq_reset, destructive: true })
        }
    ]
    extra: NumberField {
        id: preamp
        readonly property real stored: dsp.peq_preamp
        label: T.peq_preamp
        unit: "dB"
        from: -30
        to: 0
        digits: 3
        error: T.peq_preamp_range
        step: (v, d) => v + d * 0.5
        onStoredChanged: show(stored)
        onEdited: v => dsp.peq_preamp = v
    }
    fields: Column {
        NumberField {
            label: T.peq_frequency
            unit: "Hz"
            from: 20
            to: 20000
            error: T.peq_frequency_range
            step: (v, d) => Math.round(v * (d > 0 ? 1.03 : 1 / 1.03) + (v < 40 ? d : 0))
            Component.onCompleted: show(root.now().freq)
            onEdited: v => root.change("freq", v)
        }
        NumberField {
            label: T.peq_gain
            unit: "dB"
            from: -30
            to: 30
            digits: 3
            error: T.peq_gain_range
            step: (v, d) => v + d * 0.5
            Component.onCompleted: show(root.now().gain)
            onEdited: v => root.change("gain", v)
        }
        NumberField {
            label: T.peq_q_factor
            from: 0.1
            to: 30
            digits: 4
            error: T.peq_q_range
            step: (v, d) => v + d * 0.1
            Component.onCompleted: show(root.now().q)
            onEdited: v => root.change("q", v)
        }
        Label {
            width: parent.width
            topPadding: 6
            text: T.peq_filter_type
            color: theme.onSurface
            opacity: 0.7
            font.pixelSize: 13
            horizontalAlignment: Text.AlignLeft
        }
        // The names are long in some languages: they take another line then.
        Flow {
            width: parent.width
            topPadding: 4
            bottomPadding: 6
            spacing: 6
            Repeater {
                model: root.kinds
                Chip {
                    required property string modelData
                    required property int index
                    text: modelData
                    chosen: root.current !== null && root.current.type === index
                    onClicked: root.change("type", index)
                }
            }
        }
    }
}
