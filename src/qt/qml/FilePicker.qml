// The file dialog of Qt, for where there is no portal (see Portal.h). It is
// too wide for a phone. In a file of its own: the program works without its
// module until it is used.
import QtQuick
import QtQuick.Dialogs

FileDialog {
    id: root

    property bool save: false
    property bool several: false
    property string name
    property var extensions: []
    signal picked(var paths)
    signal done()

    fileMode: save ? FileDialog.SaveFile : several ? FileDialog.OpenFiles : FileDialog.OpenFile
    nameFilters: extensions.length ? [extensions.map(e => "*" + e).join(" ")] : []

    function toPath(url) { return decodeURIComponent(String(url).replace(/^file:\/\//, "")); }

    Component.onCompleted: {
        if (save)
            selectedFile = currentFolder + "/" + encodeURIComponent(name);
        open();
    }
    onAccepted: {
        picked((several ? selectedFiles : [selectedFile]).map(toPath));
        done();
    }
    onRejected: done()
}
