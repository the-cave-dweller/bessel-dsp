// Everything in one file, and back.
import QtQuick
import ".."

AppPage {
    title: T.backup_settings

    Section {
        title: T.backup_manual_backup
        ActionRow { title: T.backup_create; subtitle: T.x_backup_text; name: "save"; onActivated: settings.backup() }
        ActionRow { title: T.backup_restore; subtitle: T.backup_restore_summary; name: "settings_backup_restore"; onActivated: settings.restore() }
    }
    Note { text: T.x_backup_compatible }
    // Only where JamesDSP for Linux has left something.
    Section {
        visible: settings.desktopFound
        title: T.x_desktop_title
        ActionRow { title: T.x_desktop_bring; subtitle: T.x_desktop_text; name: "download"; onActivated: settings.bringDesktop() }
    }
    Note { text: T.x_desktop_note }
}
