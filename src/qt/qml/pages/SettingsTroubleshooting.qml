// The state of the processing, to read or to send to somebody.
import QtQuick
import QtQuick.Controls.Material
import ".."

AppPage {
    id: root

    title: T.troubleshooting
    actions: IconButton { name: "refresh"; text: T.x_report; onClicked: root.refresh() }

    // Some of it changes without a signal: the load, the lost blocks.
    function refresh() { report.text = Qt.binding(() => settings.report); }

    Timer { id: soon; interval: 800; onTriggered: root.refresh() }

    Section {
        title: T.troubleshooting_actions
        ActionRow {
            title: T.x_restart_audio
            subtitle: T.x_restart_audio_text
            name: "refresh"
            onActivated: {
                app.restartAudio();
                ui.toast(T.x_restarted);
                soon.restart();
            }
        }
    }
    Column {
        width: parent.width
        spacing: 6
        SectionTitle { text: T.x_report }
        Rectangle {
            width: parent.width
            height: report.implicitHeight + 24
            radius: 18
            color: theme.card
            TextEdit {
                id: report
                x: 14
                y: 12
                width: parent.width - 28
                text: settings.report
                // Names of devices and folders, always from left to right.
                horizontalAlignment: Text.AlignLeft
                LayoutMirroring.enabled: false
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                textFormat: TextEdit.PlainText
                font.family: "monospace"
                font.pixelSize: 13
                color: theme.onSurface
                selectionColor: theme.primary
                selectedTextColor: theme.onPrimary
                Accessible.name: T.x_report
            }
        }
    }
    Section {
        ActionRow { title: T.copy; name: "content_copy"; onActivated: settings.copyReport() }
        ActionRow { title: T.x_report_save; name: "save"; onActivated: settings.saveReport() }
    }
}
