// Version, people and licence.
import QtQuick
import QtQuick.Controls.Material
import ".."

AppPage {
    title: T.about_settings

    Column {
        width: parent.width
        spacing: 6
        topPadding: 10
        bottomPadding: 6
        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            source: "../logo.png"
            width: 88
            height: 88
            sourceSize: Qt.size(88, 88)
            Accessible.ignored: true
        }
        Label {
            width: parent.width
            text: "JamesDSP"
            font.pixelSize: 24
            font.weight: Font.Bold
            horizontalAlignment: Text.AlignHCenter
        }
        Label {
            width: parent.width
            text: T.x_app_name
            font.pixelSize: 13
            opacity: 0.7
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
        }
    }
    Section {
        title: T.credits_build_info
        ActionRow { title: T.credits_version; subtitle: app.version; activatable: false }
    }
    Section {
        title: T.credits
        LinkRow { title: "James Fung (james34602)"; subtitle: T.credits_dsp; address: "https://github.com/james34602/JamesDSPManager" }
        LinkRow { title: "Tim Schneeberger (ThePBone)"; subtitle: T.x_credits_ui; address: "https://github.com/timschneeb/RootlessJamesDSP" }
        LinkRow { title: "Audio4Linux"; subtitle: T.x_credits_fork; address: "https://github.com/Audio4Linux/JDSP4Linux" }
        LinkRow { title: "Jaakko Pasanen"; subtitle: "AutoEq"; address: "https://github.com/jaakkopasanen/AutoEq" }
    }
    Section {
        title: T.x_licence
        LinkRow { title: T.x_licence_text; subtitle: "GPL-3.0"; address: "https://www.gnu.org/licenses/gpl-3.0.html" }
        LinkRow { title: T.x_source; subtitle: "github.com/the-cave-dweller/jamesdsp-linux-mobile"; address: "https://github.com/the-cave-dweller/jamesdsp-linux-mobile" }
    }
}
