// Shown for the screens that do not have a file yet (see Nav.h).
import QtQuick
import QtQuick.Controls.Material
import ".."

AppPage {
    property string wanted
    property var params: ({})

    title: wanted
    EmptyLabel {
        text: "This screen is not built yet.\n\nnav.open(\"" + wanted + "\")\n" + JSON.stringify(params, null, 2)
    }
}
