// "bands:eq_bands" and "bands:compander_response". Their editor is a sheet
// over the page that asked for it, so this page only gives way to it.
import QtQuick
import ".."

AppPage {
    id: root

    Component.onCompleted: Qt.callLater(() => {
        const key = argument;
        leave();
        nav.sheet("band:editor", { key: key });
    })
}
