// AutoEQ: from what was measured of a pair of headphones to a target curve,
// with a correction that the DDC effect plays.
import QtQuick
import QtQuick.Controls.Material
import BesselDSP
import ".."

AppPage {
    id: root

    title: "AutoEQ"
    Component.onCompleted: autoeq.open()
    onClosed: autoeq.close()

    Connections {
        target: autoeq
        function onTargetFailed(error) { ui.inform(T.x_autoeq_target, T.x_no_network + (error ? "\n" + error : "")); }
    }

    function chooseHeadphones() {
        ui.ask(T.x_autoeq_headphones, T.x_autoeq_headphones_text,
               [{ id: "", label: T.x_cancel }, { id: "file", label: T.x_autoeq_from_file }, { id: "search", label: T.autoeq_search, suggested: true }],
               answer => {
            if (answer === "search")
                nav.open("headphones", {}, () => autoeq.reload());
            else if (answer === "file")
                ui.openFiles(T.x_autoeq_headphones, [".csv", ".txt"], false, paths => {
                    if (!autoeq.measurementFrom(paths[0]))
                        ui.inform(T.x_autoeq_headphones, T.x_autoeq_bad_file);
                });
        });
    }
    function chooseTarget() {
        if (prefs.autoeq_relative) {
            ui.inform(T.x_autoeq_target, T.x_autoeq_only_own);
            return;
        }
        const options = autoeq.targets().map(name => ({ value: name, text: name }));
        if (autoeq.hasOwnTarget())
            options.unshift({ value: "", text: T.x_autoeq_target_own, detail: T.x_autoeq_target_own_text });
        options.push({ value: "file", text: T.x_autoeq_from_file, detail: prefs.autoeq_target === "file" ? prefs.autoeq_target_name : "" });
        ui.choose(T.x_autoeq_target, options, prefs.autoeq_target, chosen => {
            if (chosen !== "file") {
                autoeq.chooseTarget(chosen);
                return;
            }
            ui.openFiles(T.x_autoeq_target, [".csv", ".txt"], false, paths => {
                if (!autoeq.targetFrom(paths[0]))
                    ui.inform(T.x_autoeq_target, T.x_autoeq_bad_file);
            });
        });
    }
    function saveProfile() {
        ui.prompt(T.x_autoeq_save, autoeq.profileName(), typed => {
            const name = autoeq.safeName(typed);
            if (autoeq.profileExists(name))
                ui.confirm(T.filelibrary_file_exists, app.tf(T.x_autoeq_replace, [name]), () => autoeq.saveProfile(name), { action: T.x_replace });
            else
                autoeq.saveProfile(name);
        }, { hint: T.filelibrary_new_file_name, check: typed => autoeq.safeName(typed) ? "" : T.x_name_needed });
    }

    Section {
        ActionRow {
            title: T.x_autoeq_headphones
            subtitle: prefs.autoeq_name ? prefs.autoeq_name + (prefs.autoeq_by ? " · " + prefs.autoeq_by : "") : T.x_autoeq_choose
            name: "headphones"
            arrow: true
            onActivated: root.chooseHeadphones()
        }
        ActionRow {
            title: T.x_autoeq_target
            subtitle: prefs.autoeq_target === "" ? T.x_autoeq_target_own
                    : prefs.autoeq_target === "file" ? prefs.autoeq_target_name : prefs.autoeq_target
            name: "chart_timeline_variant"
            arrow: true
            onActivated: root.chooseTarget()
        }
    }
    Rectangle {
        width: parent.width
        height: preview.height + 24
        radius: 18
        color: theme.card
        Material.foreground: theme.onSurface

        component Legend: Row {
            id: legend
            property string text
            property color mark
            spacing: 6
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 18
                height: 3
                radius: 2
                color: legend.mark
            }
            Label {
                text: legend.text
                color: theme.onSurface
                opacity: 0.65
                font.pixelSize: 12
            }
        }
        Column {
            id: preview
            x: 14
            y: 12
            width: parent.width - 28
            spacing: 8
            ResponseView {
                width: parent.width
                height: 190
                source: autoeq
                accent: theme.primary
                ink: theme.onSurface
                Accessible.role: Accessible.Graphic
                Accessible.name: "AutoEQ"
                Accessible.description: summary.text
            }
            Flow {
                width: parent.width
                spacing: 14
                Legend { text: T.x_autoeq_measured; mark: Qt.alpha(theme.onSurface, 0.45) }
                Legend { text: T.x_autoeq_target_short; mark: Qt.alpha(theme.onSurface, 0.8) }
                Legend { text: T.x_autoeq_result; mark: theme.primary }
            }
            Label {
                id: summary
                width: parent.width
                text: {
                    switch (autoeq.state) {
                    case "empty": return T.x_autoeq_empty;
                    case "notarget": return T.x_autoeq_no_target;
                    case "working": return T.preparing;
                    case "nodata": return T.x_autoeq_no_data;
                    default: return app.tf(T.x_autoeq_fit, [app.number(autoeq.error, 1), String(autoeq.filters), app.number(autoeq.preamp, 1)]);
                    }
                }
                color: theme.onSurface
                opacity: 0.65
                font.pixelSize: 12
                horizontalAlignment: Text.AlignLeft
                wrapMode: Text.Wrap
            }
        }
    }
    TextButton {
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.max(200, implicitWidth)
        height: 48
        text: autoeq.applied ? T.x_autoeq_stop : T.x_autoeq_apply
        suggested: !autoeq.applied
        enabled: autoeq.applied || autoeq.ready
        onClicked: autoeq.toggle()
    }
    Row {
        id: keep
        width: parent.width
        spacing: 10
        TextButton {
            width: (keep.width - 10) / 2
            height: Math.max(implicitHeight, share.implicitHeight)
            text: T.x_autoeq_save
            enabled: autoeq.ready
            onClicked: root.saveProfile()
        }
        TextButton {
            id: share
            width: (keep.width - 10) / 2
            height: parent.height
            text: T.x_autoeq_export
            enabled: autoeq.ready
            onClicked: autoeq.exportProfile()
        }
    }
    Section {
        title: T.x_autoeq_tuning
        SliderRow { store: prefs; key: "autoeq_gain"; title: T.x_autoeq_max_gain; from: 0; to: 12; unit: "dB"; digits: 1; step: 0.5 }
        SliderRow { store: prefs; key: "autoeq_filters"; title: T.x_autoeq_filters; from: 3; to: 20; digits: 0; step: 1 }
    }
    Note { text: T.x_autoeq_note }
}
