// The file of an effect, chosen in the library.
import QtQuick
import QtQuick.Controls.Material

ActionRow {
    id: root

    property string key
    property string folder          // of the library: "DDC"

    subtitle: dsp[key] ? app.stem(dsp[key]) : T.filelibrary_no_file_selected
    onActivated: nav.open("library:" + folder, { current: dsp[key], none: true }, file => dsp[key] = file)
}
