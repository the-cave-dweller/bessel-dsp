// Where the sound goes, how much of it waits in the buffer and when the
// processing sleeps.
import QtQuick
import QtQuick.Controls.Material
import ".."

AppPage {
    id: root

    title: T.x_audio

    component Hint: Label {
        width: parent.width
        leftPadding: 14
        rightPadding: 14
        font.pixelSize: 13
        opacity: 0.7
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap
    }

    function chooseOutput() {
        const chosen = prefs.output_device;
        const options = [{ value: "", text: T.x_output_auto, detail: T.x_output_auto_text }]
            .concat(settings.outputs.map(o => ({ value: o.name, text: o.text, detail: o.port })));
        if (!options.some(o => o.value === chosen))
            options.push({ value: chosen, text: chosen, detail: T.x_output_gone });
        ui.choose(T.x_output, options, chosen, name => prefs.output_device = name);
    }

    Section {
        title: T.x_output
        ActionRow {
            title: T.x_output
            subtitle: {
                if (!prefs.output_device)
                    return T.x_output_auto;
                const found = settings.outputs.find(o => o.name === prefs.output_device);
                return found ? found.text : T.x_output_gone;
            }
            name: "volume_up"
            arrow: true
            onActivated: root.chooseOutput()
        }
        ActionRow {
            readonly property var info: settings.codec
            visible: info.choices.length > 0 || info.preferred.length > 0
            title: T.x_codec
            subtitle: (info.failed ? T.x_codec_failed : T.x_codec_active) + info.active + "\n" + T.x_codec_note
            name: "bluetooth"
            arrow: true
            onActivated: {
                const device = info.device;
                const options = [{ value: "", text: T.x_codec_system }].concat(Array.from(info.choices));
                ui.choose(T.x_codec, options, info.preferred, value => settings.selectCodec(device, value));
            }
        }
        ActionRow { title: T.action_blocked_apps; name: "app_blocking"; arrow: true; onActivated: nav.open("apps") }
    }
    Section {
        title: T.x_buffer
        ListRow {
            store: prefs
            key: "latency"
            title: T.x_buffer
            options: [{ value: "0", text: T.x_buffer_short, detail: T.x_buffer_short_text },
                      { value: "1", text: T.x_buffer_balanced, detail: T.x_buffer_balanced_text },
                      { value: "2", text: T.x_buffer_long, detail: T.x_buffer_long_text }]
        }
    }
    Hint {
        visible: status.state === "running"
        text: app.tf(T.x_delay_now, [app.number(status.delay, 0)])
    }
    Section {
        title: T.powersave_suspend
        ListRow {
            store: prefs
            key: "idle_seconds"
            title: T.x_idle
            values: [0, 2, 5, 10, 30, 60]
            names: values.map(s => s === 0 ? T.x_idle_never : s === 60 ? T.x_idle_minute : app.tf(T.x_idle_seconds, [s]))
        }
    }
    Hint { text: T.x_idle_text }
    Section {
        SwitchRow { key: "keep_volume"; title: T.x_keep_volume; off: T.x_keep_volume_off; on: T.x_keep_volume_on }
        ActionRow { title: T.x_server; subtitle: status.server || "—"; activatable: false }
    }
    Note { text: T.x_audio_note }
}
