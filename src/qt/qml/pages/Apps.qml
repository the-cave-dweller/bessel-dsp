// Which applications go through the effects: every one except those turned
// off here, or only those turned on.
import QtQuick
import QtQuick.Controls.Material
import ".."

AppPage {
    id: root

    title: T.action_blocked_apps
    Component.onCompleted: apps.search = ""

    function details(a) {
        const parts = [a.playing ? T.x_app_playing : T.x_app_paused];
        if (a.rate)
            parts.push(app.number(a.rate / 1000, 1) + " kHz");
        if (a.format)
            parts.push(a.format);
        if (a.channels)
            parts.push(a.channels + " ch");
        if (a.streams > 1)
            parts.push(app.tf(T.x_app_streams, [a.streams]));
        return parts.join(" · ");
    }

    Note { text: prefs.only_listed ? T.x_apps_note_allow : T.x_apps_note_block }
    Section {
        ActionRow {
            title: T.x_apps_mode
            subtitle: prefs.only_listed ? T.x_apps_mode_on : T.x_apps_mode_off
            Accessible.role: Accessible.CheckBox
            Accessible.checked: prefs.only_listed
            // The list is lost: it asks before, if there is something in it.
            onActivated: {
                if (apps.listed === 0)
                    apps.changeMode();
                else
                    ui.confirm(T.x_apps_mode_title, T.x_apps_mode_text, () => apps.changeMode(), { action: T.continue_action });
            }
            Toggle { checked: prefs.only_listed }
        }
        SwitchRow { key: "process_events"; title: T.x_events; off: T.x_events_off; on: T.x_events_on }
    }
    TextField {
        id: field
        width: parent.width
        height: 48
        visible: apps.total + apps.listed >= 8 || apps.search
        leftPadding: 48
        rightPadding: 48
        verticalAlignment: TextInput.AlignVCenter
        font.pixelSize: 15
        color: theme.onSurface
        inputMethodHints: Qt.ImhNoPredictiveText
        Accessible.name: T.app_list_search
        // What is still being composed counts too.
        onDisplayTextChanged: apps.search = displayText
        // The keyboard of the phone goes, to leave room for what was found.
        onAccepted: focus = false
        Connections {
            target: root.flickable
            function onMovementStarted() { field.focus = false; }
        }
        background: Rectangle {
            radius: 24
            color: theme.card
            border.width: field.activeFocus ? 2 : 1
            border.color: field.activeFocus ? theme.primary : Qt.alpha(theme.outline, 0.5)
            Icon {
                anchors.left: parent.left
                anchors.leftMargin: 14
                anchors.verticalCenter: parent.verticalCenter
                name: "search"
                size: 22
                color: theme.onSurfaceVariant
            }
            // Not the placeholder of Material, which moves over the edge.
            Label {
                anchors.left: parent.left
                anchors.leftMargin: 48
                anchors.verticalCenter: parent.verticalCenter
                visible: !field.displayText
                text: T.app_list_search
                font.pixelSize: 15
                opacity: 0.6
            }
        }
        IconButton {
            anchors.right: parent.right
            anchors.rightMargin: 1
            anchors.verticalCenter: parent.verticalCenter
            visible: field.displayText
            name: "close"
            size: 20
            text: T.close
            onClicked: field.clear()
        }
    }
    Column {
        width: parent.width
        spacing: 6
        Section {
            title: T.x_apps_playing
            visible: apps.sounding.length > 0
            Repeater {
                model: apps.sounding
                ActionRow {
                    id: row
                    required property string modelData
                    // It may go before its row does.
                    readonly property var about: apps.about[modelData] ?? ({ name: "", icon: "", on: false })
                    title: about.name
                    subtitle: root.details(about)
                    start: AppIcon { name: row.about.icon }
                    Accessible.role: Accessible.CheckBox
                    Accessible.checked: about.on
                    onActivated: apps.setProcessed(modelData, !about.on)
                    Toggle { checked: row.about.on }
                }
            }
        }
        SectionTitle {
            visible: apps.sounding.length === 0
            text: T.x_apps_playing
        }
        EmptyLabel {
            visible: apps.sounding.length === 0
            text: apps.total === 0 ? T.x_apps_empty : T.autoeq_no_results
        }
    }
    Section {
        title: T.x_apps_listed
        visible: apps.silent.length > 0
        Repeater {
            model: apps.silent
            ActionRow {
                id: listed
                required property string modelData
                title: modelData
                activatable: false
                start: AppIcon { name: listed.modelData }
                IconButton {
                    name: "close"
                    text: T.x_app_remove + ": " + listed.modelData
                    onClicked: apps.forget(listed.modelData)
                }
            }
        }
    }
    Section {
        ActionRow {
            title: T.x_apps_clear
            subtitle: app.tf(T.x_apps_count, [apps.listed])
            name: "delete"
            enabled: apps.listed > 0
            onActivated: ui.confirm(T.x_apps_clear, T.x_apps_mode_text, () => apps.empty(), { action: T.x_apps_clear, destructive: true })
        }
    }
}
