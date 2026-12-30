// The main screen: the output in use, the cards of the effects and the bar
// with the power button.
import QtQuick
import QtQuick.Controls.Material

AppPage {
    id: screen
    side: width>=850 ? 376 : 0
    title: "BesselDSP"
    main: true

    // What stops the sound from being processed, and the way out of it.
    Note {
        readonly property bool failed: status.state === "failed"
        visible: failed || status.state === "nooutput"
        active: true
        name: "warning"
        text: (failed ? T.x_problem_failed : T.x_problem_no_output) + (status.detail ? "\n" + status.detail : "")
        onActivated: failed ? app.restartAudio() : nav.open("settings:audio")
    }
    DeviceCard {}
    EffectCards {}

    body: Loader {
        width: parent.width
        active: screen.side>0
        sourceComponent: StudioPanel { wide: true }
    }
    footer: Column {
        width: parent.width
        Loader { width: parent.width; active: !screen.side; sourceComponent: StudioPanel {} }
        BottomBar { width: parent.width }
    }
}
