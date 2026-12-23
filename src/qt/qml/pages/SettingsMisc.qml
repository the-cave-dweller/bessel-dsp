// How the program starts and ends, and the files that come with it.
import QtQuick
import ".."

AppPage {
    title: T.misc_settings

    Section {
        title: T.app_behavior
        SwitchRow { key: "autostart"; title: T.x_autostart; off: T.x_autostart_off; on: T.x_autostart_on }
        SwitchRow { key: "background"; title: T.x_background; off: T.x_background_off; on: T.x_background_on }
    }
    Section {
        title: T.assets
        ActionRow { title: T.troubleshooting_repair_assets; subtitle: T.x_repair_text; name: "history"; onActivated: settings.repair() }
        ActionRow { title: T.x_open_library; subtitle: settings.library; name: "folder_special"; onActivated: app.openFolder(settings.library) }
    }
}
