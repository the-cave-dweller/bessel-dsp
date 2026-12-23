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
}
