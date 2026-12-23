// The rows of the convolver: its impulse response, the ones for each sample
// rate, and how they are used.
import QtQuick
import QtQuick.Controls.Material

Rows {
    id: root

    function khz(rate) { return app.number(rate / 1000, 2); }

    function chooseRate() {
        const files = cards.rateFiles;
        const known = [44100, 48000, 88200, 96000, 176400, 192000].concat(Object.keys(files).map(Number), status.rate)
            .filter((rate, i, all) => rate > 0 && rate <= 192000 && all.indexOf(rate) === i).sort((a, b) => a - b);
        const options = known.map(rate => ({
            value: String(rate),
            text: app.tf(T.convolver_sample_rate_label, [khz(rate), files[rate] ? app.stem(files[rate]) : T.convolver_sample_rate_unassigned])
        }));
        ui.choose(T.convolver_sample_rate_files, options, String(status.rate), picked => {
            nav.open("library:Convolver", {
                current: cards.rateFiles[picked] ?? "",
                none: true,
                title: app.tf(T.convolver_sample_rate_select_file, [khz(Number(picked))])
            }, file => cards.setRateFile(Number(picked), file));
        });
    }

    FileRow { folder: "Convolver"; key: "convolver_file"; title: T.convolver_impulse }
    ActionRow {
        readonly property int count: Object.keys(cards.rateFiles).length
        title: T.convolver_sample_rate_files
        subtitle: count ? app.tf(T.convolver_sample_rate_files_count, [count]) : T.convolver_sample_rate_files_summary
        onActivated: root.chooseRate()
    }
    ActionRow {
        readonly property string file: cards.rateFiles[status.rate] ?? dsp.convolver_file
        title: T.convolver_processing_rate
        subtitle: status.state === "running" && status.rate
                  ? app.tf(T.convolver_processing_rate_status, [root.khz(status.rate), file ? app.stem(file) : T.convolver_sample_rate_no_file])
                  : T.convolver_sample_rate_processing_inactive
        activatable: false
    }
    ListRow {
        key: "convolver_mode"
        title: T.convolver_convolution_mode
        names: [T.convolver_convolution_mode_original, T.convolver_convolution_mode_shrink, T.convolver_convolution_mode_minimum_phase_shrink]
    }
    ActionRow {
        title: T.convolver_advanced_editing
        subtitle: dsp.convolver_adv_imp
        onActivated: ui.prompt(title, dsp.convolver_adv_imp, typed => dsp.convolver_adv_imp = typed, {
            hint: "-80;-100;0;0;0;0",
            check: typed => cards.goodImpulseSettings(typed) ? "" : T.message_convolver_advimp_invalid
        })
    }
}
